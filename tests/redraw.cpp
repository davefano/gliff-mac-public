// c++ -O2 -std=c++17 tests/redraw.cpp -lopenh264 -o redraw
// ./redraw WIDTH HEIGHT FRAMES [detail] < length-prefixed.h264
#include <wels/codec_api.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using Clock = std::chrono::steady_clock;
struct Decoder {
    ISVCDecoder *p = nullptr;
    ~Decoder() { if (p) { p->Uninitialize(); WelsDestroyDecoder(p); } }
};

// Distance outside the envelope of BT.601/709, full and limited range.
struct Luma {
    int lo, hi;
    explicit Luma(unsigned rgb) {
        int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
        int a = (299*r + 587*g + 114*b + 500)/1000;
        int c = (2126*r + 7152*g + 722*b + 5000)/10000;
        int l = std::min(a,c), h = std::max(a,c);
        lo = std::min(l, 16 + (219*l + 127)/255);
        hi = std::max(h, 16 + (219*h + 127)/255);
    }
    int error(int y) const { return std::max({0, lo-y, y-hi}); }
};

static bool positive(const char *s, int &n) {
    auto end = s + std::strlen(s);
    auto result = std::from_chars(s, end, n);
    return result.ec == std::errc{} && result.ptr == end && n > 0;
}

int main(int argc, char **argv) {
    int w, h, expected;
    bool detail = argc == 5 && !std::strcmp(argv[4], "detail");
    if ((argc != 4 && !detail) || !positive(argv[1], w) || !positive(argv[2], h) ||
        !positive(argv[3], expected) || int64_t(w)*h > 64*1024*1024) {
        std::fprintf(stderr, "usage: %s WIDTH HEIGHT FRAMES [detail]\n", argv[0]);
        return 2;
    }
    Decoder decoder;
    SDecodingParam params{};
    params.eEcActiveIdc = ERROR_CON_DISABLE;
    params.sVideoProperty.eVideoBsType = VIDEO_BITSTREAM_AVC;
    if (WelsCreateDecoder(&decoder.p) || !decoder.p || decoder.p->Initialize(&params)) {
        std::fprintf(stderr, "OpenH264 initialization failed\n");
        return 2;
    }
    std::vector<Luma> bg;
    for (int k = 0; k < 8; ++k) bg.emplace_back(0xff102030u + k*0x0011180au);
    const Luma white(0xffffff), dark(0x181818), light(0xe6e6e6);
    std::vector<unsigned char> packet, previous(w*h);
    int calls = 0, frames = 0, bad = 0, frozen = 0, peak = 0;
    double totalMs = 0, maxMs = 0, worstMean = 0, worstBlock = 0, worstSevere = 0;
    bool failed = false;
#ifdef ACK_STREAM
    // Binary ready/ack channel; all human-readable results go to stderr.
    std::putchar('R'); std::fflush(stdout);
#endif
    bool drain = false;
    for (;;) {
        unsigned char len[4];
        size_t got = std::fread(len, 1, 4, stdin);
        if (!got && std::feof(stdin) && !std::ferror(stdin)) {
            if (!drain) {
                int eos = 1;
                decoder.p->SetOption(DECODER_OPTION_END_OF_STREAM, &eos);
                drain = true;
            }
            int queued = 0;
            decoder.p->GetOption(DECODER_OPTION_NUM_OF_FRAMES_REMAINING_IN_BUFFER, &queued);
            if (queued <= 0 || frames >= calls) break;
        }
        if (!drain) {
            if (got != 4) { std::fprintf(stderr, "invalid length header\n"); failed = true; break; }
            uint32_t n = len[0] | (len[1]<<8) | (len[2]<<16) | (uint32_t(len[3])<<24);
            if (!n || n > 64u*1024*1024) {
                std::fprintf(stderr, "invalid packet size %u\n", n); failed = true; break;
            }
            packet.resize(n);
            if (std::fread(packet.data(), 1, n, stdin) != n) {
                std::fprintf(stderr, "truncated packet\n"); failed = true; break;
            }
            ++calls;
        }
        unsigned char *planes[3]{};
        SBufferInfo info{};
        auto start = Clock::now();
        auto status = drain ? decoder.p->FlushFrame(planes, &info) : decoder.p->DecodeFrameNoDelay(packet.data(), int(packet.size()), planes, &info);
        double ms = std::chrono::duration<double, std::milli>(Clock::now()-start).count();
        totalMs += ms; maxMs = std::max(maxMs, ms);
        if (!drain && status == dsErrorFree && !info.iBufferStatus) continue;
        const auto &sys = info.UsrData.sSystemBuffer;
        if (status != dsErrorFree || info.iBufferStatus != 1 || !planes[0] ||
            sys.iWidth != w || sys.iHeight != h || sys.iStride[0] < w) {
            std::fprintf(stderr, "packet %d: status=0x%x output=%d size=%dx%d\n",
                         calls, unsigned(status), info.iBufferStatus, sys.iWidth, sys.iHeight);
            failed = true; break;
        }
#ifdef ACK_STREAM
        std::putchar('!'); std::fflush(stdout);
#endif
        if (!frames) std::fprintf(stderr, "first_output_packet=%d ", calls);
        int i = ++frames, shift = int((12LL*i)%w), severe = 0, bx = 0, by = 0;
#ifdef DECODE_ONLY
        continue; // Exclude per-pixel comparison overhead from path timing.
#endif
        bool same = i > 1;
        int64_t sum = 0;
        double block = 0;
        // Local means catch small stale regions even on a large, mostly static desktop.
        for (int ty = 0; ty < h; ty += 8) for (int tx = 0; tx < w; tx += 8) {
            int endX = std::min(tx+8,w), endY = std::min(ty+8,h), local = 0;
            for (int y = ty; y < endY; ++y) {
                auto row = planes[0] + size_t(y)*sys.iStride[0];
                for (int x = tx; x < endX; ++x) {
                    auto &last = previous[y*w+x];
                    same &= last == row[x];
                    last = row[x];
                    const Luma &ref = (x+shift)%w < 40 ? white :
                        detail && x >= 64 && x < 576 && y >= 64 && y < 320 ?
                        (((x/2 + y/8 + i/10)&1) ? light : dark) : bg[x*8/w];
                    int e = ref.error(last);
                    local += e; severe += e > 48; peak = std::max(peak,e);
                }
            }
            sum += local;
            double mean = double(local)/((endX-tx)*(endY-ty));
            if (mean > block) { block = mean; bx = tx; by = ty; }
        }
        double mean = double(sum)/(w*h), fraction = double(severe)/(w*h);
        worstMean = std::max(worstMean,mean); worstBlock = std::max(worstBlock,block);
        worstSevere = std::max(worstSevere,fraction);
        bool stuck = same && w > 40; // At <=40 pixels the entire image is white.
        frozen += stuck;
        if (stuck || mean > 8 || block > 24 || fraction > 0.001) {
            if (++bad <= 5) std::fprintf(stderr,
                "frame %d: frozen=%d mean=%.2f block=%.2f at %d,%d severe=%.4f%%\n",
                i, int(stuck), mean, block, bx, by, fraction*100);
        }
    }
    std::fprintf(stderr, "frames=%d/%d bad=%d frozen=%d decode_ms(total/avg/max)=%.3f/%.3f/%.3f "
                "worst_mean=%.2f worst_8x8=%.2f peak=%d worst_severe=%.4f%%\n",
                frames, expected, bad, frozen, totalMs, calls ? totalMs/calls : 0., maxMs,
                worstMean, worstBlock, peak, worstSevere*100);
    return failed || bad || calls != expected || frames != expected;
}
