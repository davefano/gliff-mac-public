// Exercise the real capture wait with a fake frame, not Screen Recording.
#import <Foundation/Foundation.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <assert.h>
#include <unistd.h>
#include <poll.h>
#include <time.h>
#include <sys/socket.h>
static int width=64,height=64;
static bool forceNext=false;
static uint64_t gliffmac_now(void) { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW)/1000; }
#include "../native/display.h"
static void publish(void) {
    CVPixelBufferRef pixel=NULL;
    assert(!CVPixelBufferCreate(NULL,width,height,kCVPixelFormatType_32BGRA,NULL,&pixel));
    @synchronized(display) {
        display.latest=(__bridge id)pixel;
        signalFrame();
    }
    CVPixelBufferRelease(pixel);
}
int main(void) { @autoreleasepool {
    int fds[2]; assert(!pipe(fds)); int writer=fds[1]; assert(dup2(fds[0],0)==0);
    display=[GliffDisplay new];
    display.stream=(SCStream *)[NSObject new]; // non-nil marker only
    assert(prepareWake());
    publish(); CVPixelBufferRef first=takeDisplay(); assert(first); CVPixelBufferRelease(first);
    uint64_t sum=0,maximum=0;
    int slow=0;
    for (int i=0;i<60;i++) {
        __block uint64_t sent=0;
        dispatch_semaphore_t done=dispatch_semaphore_create(0);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_MSEC),dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0),^{
            sent=gliffmac_now(); assert(write(writer,"x",1)==1); dispatch_semaphore_signal(done);
        });
        CVPixelBufferRef frame=takeDisplay(); if(frame) CVPixelBufferRelease(frame);
        char c; assert(read(0,&c,1)==1);
        uint64_t end=gliffmac_now(); dispatch_semaphore_wait(done,DISPATCH_TIME_FOREVER);
        uint64_t lag=end-sent; sum+=lag; if(lag>maximum) maximum=lag;
        if(lag>4000) slow++;
    }
    printf("60 synthetic input wakeups: mean %.3f ms, max %.3f ms, over 4ms: %d\n",sum/60000.,maximum/1000.,slow);
    assert(slow<6);
    // A simultaneous frame must survive an input wakeup.
    publish(); assert(write(writer,"y",1)==1); char c;
    assert(!takeDisplay()); assert(read(0,&c,1)==1);
    CVPixelBufferRef frame=takeDisplay(); assert(frame); CVPixelBufferRelease(frame);
    forceNext=true; frame=takeDisplay(); assert(frame); CVPixelBufferRelease(frame);
} return 0; }
