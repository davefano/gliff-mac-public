#pragma once
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <CoreGraphics/CoreGraphics.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>

// Dedicated, already authorized worker. Raw stereo signed 16-bit LE, 48 kHz.
enum { GliffAudioFrames = 4800 };
static int16_t gliffAudioSample(float x) {
    if (!isfinite(x)) return 0;
    return x >= 1 ? INT16_MAX : x <= -1 ? INT16_MIN : (int16_t)(x * 32768);
}
static NSData *gliffAudioPCM(CMSampleBufferRef sample) {
    CMItemCount n = CMSampleBufferGetNumSamples(sample);
    if (n < 1 || n > GliffAudioFrames) return nil;
    CMFormatDescriptionRef desc = CMSampleBufferGetFormatDescription(sample);
    if (!desc || CMFormatDescriptionGetMediaType(desc) != kCMMediaType_Audio) return nil;
    const AudioStreamBasicDescription *f = CMAudioFormatDescriptionGetStreamBasicDescription(desc);
    if (!f || f->mFormatID != kAudioFormatLinearPCM || f->mSampleRate != 48000 ||
        f->mChannelsPerFrame != 2 || f->mBitsPerChannel != 32 ||
        !(f->mFormatFlags & kAudioFormatFlagIsFloat) || (f->mFormatFlags & kAudioFormatFlagIsBigEndian)) return nil;
    bool planar = f->mFormatFlags & kAudioFormatFlagIsNonInterleaved;
    if (f->mBytesPerFrame != (planar ? 4 : 8)) return nil;
    float in[2 * GliffAudioFrames];
    struct { UInt32 count; AudioBuffer buffers[2]; } list = {
        planar ? 2u : 1u, {{planar ? 1u : 2u, (UInt32)n * f->mBytesPerFrame, in},
                          {1, (UInt32)n * 4, in + n}}
    };
    if (CMSampleBufferCopyPCMDataIntoAudioBufferList(sample, 0, (int32_t)n, (AudioBufferList *)&list)) return nil;
    NSMutableData *pcm = [NSMutableData dataWithLength:n * 4];
    int16_t *out = pcm.mutableBytes;
    for (int i = 0; i < n; ++i) {
        out[2*i] = gliffAudioSample(in[planar ? i : 2*i]);
        out[2*i+1] = gliffAudioSample(in[planar ? n+i : 2*i+1]);
    }
    return pcm;
}

@interface GliffAudioSink : NSObject <SCStreamOutput, SCStreamDelegate>
@property(nonatomic,strong) NSData *latest;
@property(atomic) BOOL failed;
@property(nonatomic,strong) dispatch_semaphore_t ready;
@end
@implementation GliffAudioSink
- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error { self.failed = YES; }
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type {
    if (type != SCStreamOutputTypeAudio || !CMSampleBufferDataIsReady(sample)) return;
    @autoreleasepool {
        NSData *data = gliffAudioPCM(sample);
        if (!data) { self.failed = YES; return; }
        @synchronized(self) {
            if (!self.latest) dispatch_semaphore_signal(self.ready);
            self.latest = data;
        }
    }
}
@end

static int gliffAudioPump(GliffAudioSink *sink) {
    int flags = fcntl(1, F_GETFL);
    if (flags < 0 || fcntl(1, F_SETFL, flags | O_NONBLOCK) < 0) return 1;
    uint64_t end = clock_gettime_nsec_np(CLOCK_MONOTONIC) + 3600ull * NSEC_PER_SEC;
    while (!sink.failed) {
        if (clock_gettime_nsec_np(CLOCK_MONOTONIC) >= end) return 0;
        struct pollfd peer[] = {{0, POLLIN, 0}, {1, 0, 0}};
        int rc = poll(peer, 2, 0);
        if (rc < 0 && errno == EINTR) continue;
        if (rc) return rc < 0 ? 1 : 0; // EOF, unexpected input or closed reader
        if (dispatch_semaphore_wait(sink.ready, dispatch_time(DISPATCH_TIME_NOW, 100*NSEC_PER_MSEC))) continue;
        @autoreleasepool {
            NSData *pcm;
            @synchronized(sink) { pcm = sink.latest; sink.latest = nil; }
            const uint8_t *p = pcm.bytes;
            size_t left = pcm.length;
            uint64_t until = clock_gettime_nsec_np(CLOCK_MONOTONIC) + 500*NSEC_PER_MSEC;
            while (left) {
                if (clock_gettime_nsec_np(CLOCK_MONOTONIC) >= until) return 1;
                ssize_t sent = write(1, p, left);
                if (sent > 0) { left -= sent; p += sent; continue; }
                if (sent < 0 && errno == EINTR) continue;
                if (sent < 0 && errno == EAGAIN) {
                    peer[1].events = POLLOUT;
                    if (poll(peer, 2, 50) >= 0 && !peer[0].revents) continue;
                }
                return 1;
            }
        }
    }
    return 1;
}

static int gliffAudio(void) {
    @autoreleasepool {
        if (!CGPreflightScreenCaptureAccess()) return 1;
        signal(SIGPIPE, SIG_IGN); // Dedicated process: unwind on EPIPE and stop capture.
        __block SCDisplay *target;
        dispatch_semaphore_t found = dispatch_semaphore_create(0);
        [SCShareableContent getShareableContentExcludingDesktopWindows:YES onScreenWindowsOnly:YES
            completionHandler:^(SCShareableContent *content, NSError *error) {
                if (!error) target = content.displays.firstObject;
                dispatch_semaphore_signal(found);
            }];
        if (dispatch_semaphore_wait(found, dispatch_time(DISPATCH_TIME_NOW, 5*NSEC_PER_SEC)) || !target) return 1;
        SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:target excludingWindows:@[]];
        SCStreamConfiguration *cfg = [SCStreamConfiguration new];
        cfg.capturesAudio = YES; cfg.excludesCurrentProcessAudio = YES;
        cfg.sampleRate = 48000; cfg.channelCount = 2;
        if (@available(macOS 15.0, *)) cfg.captureMicrophone = NO;
        GliffAudioSink *sink = [GliffAudioSink new];
        sink.ready = dispatch_semaphore_create(0);
        SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:cfg delegate:sink];
        dispatch_queue_t queue = dispatch_queue_create("org.gliffmac.audio", DISPATCH_QUEUE_SERIAL);
        if (![stream addStreamOutput:sink type:SCStreamOutputTypeAudio sampleHandlerQueue:queue error:nil]) return 1;
        dispatch_semaphore_t started = dispatch_semaphore_create(0);
        [stream startCaptureWithCompletionHandler:^(NSError *error) {
            if (error) sink.failed = YES;
            dispatch_semaphore_signal(started);
        }];
        int result = 1;
        if (!dispatch_semaphore_wait(started, dispatch_time(DISPATCH_TIME_NOW, 5*NSEC_PER_SEC)))
            result = gliffAudioPump(sink);
        dispatch_semaphore_t stopped = dispatch_semaphore_create(0);
        [stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(stopped); }];
        dispatch_semaphore_wait(stopped, dispatch_time(DISPATCH_TIME_NOW, 2*NSEC_PER_SEC));
        return result;
    }
}
