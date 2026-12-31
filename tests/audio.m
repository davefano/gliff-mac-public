// Synthetic CoreMedia samples only. Never start ScreenCaptureKit.
#import "../native/audio.h"
#include <assert.h>

static CMSampleBufferRef synthetic(bool planar, double rate) {
    AudioStreamBasicDescription f = {rate, kAudioFormatLinearPCM,
        kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | (planar ? kAudioFormatFlagIsNonInterleaved : 0),
        planar ? 4u : 8u, 1, planar ? 4u : 8u, 2, 32, 0};
    CMAudioFormatDescriptionRef desc;
    assert(!CMAudioFormatDescriptionCreate(NULL, &f, 0, NULL, 0, NULL, NULL, &desc));
    CMSampleBufferRef sample;
    CMSampleTimingInfo timing = {CMTimeMake(1, 48000), kCMTimeZero, kCMTimeInvalid};
    size_t size = f.mBytesPerFrame;
    float split[] = {-2, .5, NAN, 1, -.5, 0};
    float mixed[] = {-2, 1, .5, -.5, NAN, 0};
    CMBlockBufferRef block;
    assert(!CMBlockBufferCreateWithMemoryBlock(NULL, NULL, sizeof(split), NULL, NULL, 0, sizeof(split), 0, &block));
    assert(!CMBlockBufferReplaceDataBytes(planar ? split : mixed, block, 0, sizeof(split)));
    assert(!CMSampleBufferCreateReady(NULL, block, desc, 3, 1, &timing,
                                      planar ? 0 : 1, planar ? NULL : &size, &sample));
    CFRelease(block);
    CFRelease(desc);
    return sample;
}
int main(void) {
    @autoreleasepool {
        (void)&gliffAudio;
        GliffAudioSink *sink = [GliffAudioSink new];
        sink.ready = dispatch_semaphore_create(0);
        int16_t expected[] = {-32768,32767,16384,-16384,0,0};
        for (int i=0; i<2; ++i) {
            CMSampleBufferRef sample = synthetic(i, 48000);
            [sink stream:(SCStream *)(id)sink didOutputSampleBuffer:sample ofType:SCStreamOutputTypeScreen];
            assert(!sink.latest);
            for (int j=0; j<10; ++j)
                [sink stream:(SCStream *)(id)sink didOutputSampleBuffer:sample ofType:SCStreamOutputTypeAudio];
            assert(!sink.failed && sink.latest.length == sizeof(expected));
            assert(!memcmp(sink.latest.bytes, expected, sizeof(expected)));
            assert(!dispatch_semaphore_wait(sink.ready, DISPATCH_TIME_NOW));
            assert(dispatch_semaphore_wait(sink.ready, DISPATCH_TIME_NOW));
            sink.latest = nil;
            CFRelease(sample);
        }
        CMSampleBufferRef bad = synthetic(true, 44100);
        assert(!gliffAudioPCM(bad));
        CFRelease(bad);
        int control[2], output[2];
        assert(!pipe(control) && !pipe(output));
        assert(dup2(control[0], 0) == 0 && dup2(output[1], 1) == 1);
        assert(!fcntl(1, F_SETFL, O_NONBLOCK));
        char zeros[4096] = {0};
        while (write(1, zeros, sizeof(zeros)) > 0) {}
        assert(errno == EAGAIN);
        sink.latest = [NSMutableData dataWithLength:19200];
        dispatch_semaphore_signal(sink.ready);
        assert(gliffAudioPump(sink) == 1);
        close(control[1]);
        assert(gliffAudioPump(sink) == 0);
    }
}
