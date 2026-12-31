// Only entered by authorized live workers. Never request TCC access from an SSH process.
// The producer overwrites one slot. A stalled viewer cannot accumulate pixels.
@interface GliffDisplay : NSObject <SCStreamOutput>
@property(nonatomic,strong) SCStream *stream;
@property(nonatomic,strong) id latest;
@property(nonatomic) uint64_t overwritten;

@end
// One byte per empty-to-full transition, never per overwritten image. The
// capture callback must not block. Descriptors live only in this worker.
#include <fcntl.h>
static int wakeFD[2];
static bool prepareWake(void) {
    if (pipe(wakeFD)) return false;
    for (int i=0;i<2;i++) {
        if (fcntl(wakeFD[i],F_SETFD,FD_CLOEXEC)<0 || fcntl(wakeFD[i],F_SETFL,O_NONBLOCK)<0) {
            close(wakeFD[0]); close(wakeFD[1]); return false;
        }
    }
    return true;
}
static void signalFrame(void) {
    ssize_t n;
    do { n=write(wakeFD[1],"f",1); } while (n<0 && errno==EINTR);
}
@implementation GliffDisplay
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type {
    if (type != SCStreamOutputTypeScreen || !CMSampleBufferDataIsReady(sample)) return;
    NSArray *info = (__bridge NSArray *)CMSampleBufferGetSampleAttachmentsArray(sample,false);
    NSNumber *status = info.firstObject[SCStreamFrameInfoStatus];
    if (!status || status.integerValue != SCFrameStatusComplete) return;
    CVPixelBufferRef image = CMSampleBufferGetImageBuffer(sample);
    if (!image) return;
    @synchronized(self) {
        if (stream != self.stream) return;
        BOOL wake = !self.latest;
        if (!wake) self.overwritten++;
        self.latest = (__bridge id)image;
        if (wake) signalFrame();
    }
}
@end
static GliffDisplay *display;
static dispatch_time_t deadline(void) { return dispatch_time(DISPATCH_TIME_NOW,5*NSEC_PER_SEC); }
static CVPixelBufferRef previous;
static int32_t captureControl;
static BOOL stopVirtualStream(void) {
    SCStream *old=display.stream;
    dispatch_semaphore_t stopped=dispatch_semaphore_create(0);
    [old stopCaptureWithCompletionHandler:^(NSError *error){ dispatch_semaphore_signal(stopped); }];
    if (dispatch_semaphore_wait(stopped,deadline())) return NO;
    @synchronized(display) {
        display.stream=nil; display.latest=nil;
        char buf[32]; while (read(wakeFD[0],buf,sizeof(buf))>0) {}
    }
    if (previous) { CVPixelBufferRelease(previous); previous=NULL; }
    return YES;
}
static int32_t startStream(int32_t control) {
    @autoreleasepool {
        if (!CGPreflightScreenCaptureAccess()) return 0;
        if (virtualOutput && !virtualUsable()) return 0;
        dispatch_semaphore_t started = dispatch_semaphore_create(0);
        __block BOOL ok = NO;
        [SCShareableContent getShareableContentExcludingDesktopWindows:NO onScreenWindowsOnly:YES completionHandler:^(SCShareableContent *content,NSError *error) {
            for (SCDisplay *d in content.displays) {
                if (d.displayID != captureID) continue;
                SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:d excludingWindows:@[]];
                SCStreamConfiguration *config = [SCStreamConfiguration new];
                config.width=width; config.height=height; config.minimumFrameInterval=CMTimeMake(1,60);
                config.showsCursor=!control; config.pixelFormat=kCVPixelFormatType_32BGRA;
                config.queueDepth=3;
                display.stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
                if (![display.stream addStreamOutput:display type:SCStreamOutputTypeScreen sampleHandlerQueue:dispatch_queue_create("gliffmac.frames",DISPATCH_QUEUE_SERIAL) error:NULL]) break;
                [display.stream startCaptureWithCompletionHandler:^(NSError *err) {
                    ok = err == nil; dispatch_semaphore_signal(started);
                }];
                return;
            }
            dispatch_semaphore_signal(started);
        }];
        return !dispatch_semaphore_wait(started,deadline()) && ok;
    }
}
int32_t gliffmac_screen(int32_t control) {
    display=[GliffDisplay new]; captureControl=control;
    return prepareWake() && startStream(control);
}
static CVPixelBufferRef takeDisplay(void) {
    // Repeat the last picture on a static display rather than dropping the session.

    static uint64_t repeat;
    static bool yielded;
    struct pollfd fds[2]={{wakeFD[0],POLLIN,0},{STDIN_FILENO,POLLIN,0}};
    // Before first capture, a NULL return means startup failure. Afterwards,
    // wake on either input or capture; never starve video under input floods.
    int ms=previous ? (forceNext ? 0 : 16) : 5000;
    int ready;
    do { ready=poll(fds,previous ? 2 : 1,ms); } while (ready<0 && errno==EINTR);
    if (ready<0) return NULL;
    if (previous && fds[1].revents && !yielded && !forceNext) {
        yielded=true;
        return NULL;
    }
    yielded=false;
    if (!(fds[0].revents & POLLIN)) {
        if (!display.stream || !previous) return NULL;
        if (gliffmac_now() - repeat < 500000 && !forceNext) return NULL;
        repeat=gliffmac_now();
        return CVPixelBufferRetain(previous);
    }
    @synchronized(display) {
        char token;
        ssize_t n;
        do { n=read(wakeFD[0],&token,1); } while (n<0 && errno==EINTR);
        if (n!=1 || !display.latest) return NULL;
        CVPixelBufferRef image = CVPixelBufferRetain((__bridge CVPixelBufferRef)display.latest);
        if (previous) CVPixelBufferRelease(previous);
        previous = CVPixelBufferRetain(image);
        display.latest = nil;
        return image;
    }
}
