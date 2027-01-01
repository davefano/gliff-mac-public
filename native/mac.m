#include <sys/event.h>
#include <arpa/inet.h>
#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <unistd.h>
#include <poll.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#include <time.h>
#include "virtual.h"
static int width, height, maxWidth, maxHeight;
static bool syncFrame, forceNext = true, preferNative, baselineProfile;
static int rate = 12000000, frameCap = 60;
uint64_t gliffmac_now(void) { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 1000; }
int32_t gliffmac_poll(int32_t ms) {
    struct pollfd f = {0, POLLIN, 0};
    int result;
    do { result = poll(&f,1,ms); } while (result < 0 && errno == EINTR);
    return result;
}
uint32_t gliffmac_scale(void) { return virtualOutput ? virtualScale(width,height) : 0; }
uint32_t gliffmac_fit(uint32_t w, uint32_t h, int32_t live) {
    double x = 1920, y = 1080;
    preferNative = live ? [NSUserDefaults.standardUserDefaults boolForKey:@"PreferNative"] : getenv("GLIFF_TEST_NATIVE") != NULL;
    baselineProfile = live ? [NSUserDefaults.standardUserDefaults boolForKey:@"BaselineProfile"] : getenv("GLIFF_TEST_BASELINE") != NULL;
    if (live) {
        // After authorization and Hello only. The per-session worker owns both
        // assertions; macOS releases them on exit, including abnormal exits.
        IOPMAssertionID wake = kIOPMNullAssertionID, hold = kIOPMNullAssertionID;
        IOPMAssertionDeclareUserActivity(CFSTR("Gliff viewer connected"), kIOPMUserActiveRemote, &wake);
        IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleDisplaySleep,
            kIOPMAssertionLevelOn, CFSTR("Gliff live display"), &hold);
        for (int i=0; i<25 && CGDisplayIsAsleep(CGMainDisplayID()); i++) usleep(100000);
        captureID=CGMainDisplayID();
        const char *requested=getenv("GLIFF_VIRTUAL_DISPLAY");
        if (requested && !strcmp(requested,"1")) {
            limitW=MIN(w,2560u); limitH=MIN(h,1600u);
            uint32_t size=virtualSize(limitW,limitH);
            unsigned a=size>>16,b=size&65535;
            if (!size || !createVirtual(a,b,virtualScale(a,b))) return UINT32_MAX;
            width=a; height=b; maxWidth=a/virtualScale(a,b); maxHeight=b/virtualScale(a,b);
            return size;
        }
        CGDisplayModeRef mode = CGDisplayCopyDisplayMode(captureID);
        if (!mode) return 0;
        x = CGDisplayModeGetPixelWidth(mode); y = CGDisplayModeGetPixelHeight(mode);
        CGDisplayModeRelease(mode);
    }
    if (!x || !y) return 0;
    double scale = fmin(1.0, fmin(fmin(w,2560)/x, fmin(h,1600)/y));
    width = ((int)(x*scale)) & ~1; height = ((int)(y*scale)) & ~1;
    if (width < 64 || height < 64) return 0;
    maxWidth=width; maxHeight=height;
    return (width<<16) | height;
}
#include "display.h"
// One numeric report per second to the local parent, never the Gliff wire.
void gliffmac_sample(uint32_t bytes, uint64_t delay, uint64_t outstanding) {
    static uint64_t start, frames, payload;
    uint64_t now=gliffmac_now();
    if (!start) { start=now; return; }
    frames++; payload+=bytes;
    uint64_t elapsed=now-start;
    if (elapsed < 1000000) return;
    uint64_t overwritten=0;
    if (display) { @synchronized(display) { overwritten=display.overwritten; } }
    dprintf(2,"GLIFF_STATS fps=%.1f video_kbps=%.0f ack_ms=%.1f inflight=%llu overwritten=%llu width=%d height=%d target_kbps=%d cap_fps=%d\n",
        frames*1e6/elapsed,payload*8000.0/elapsed,delay/1000.0,outstanding,overwritten,width,height,rate/1000,frameCap);
    frames=payload=0; start=now;
}
// One outstanding compression request, completed before returning to Blood.
static VTCompressionSessionRef encoder;
static NSMutableData *packet;
static VTPixelTransferSessionRef scaler;
uint32_t gliffmac_resize(uint32_t w,uint32_t h) {
    // Virtual output changes the actual macOS mode. Never fall back to the main display.
    if (virtualOutput) {
        uint32_t size=virtualSize(w,h);
        unsigned a=size>>16,b=size&65535;
        if (preferNative || !size || (a==width && b==height)) return 0;
        if (!stopVirtualStream() || !setVirtualMode(a,b,virtualScale(a,b))) return UINT32_MAX;
        if (encoder) { VTCompressionSessionInvalidate(encoder); CFRelease(encoder); encoder=NULL; }
        width=a; height=b; maxWidth=a/virtualScale(a,b); maxHeight=b/virtualScale(a,b); forceNext=true;
        if (!startStream(captureControl)) return UINT32_MAX;
        return size;
    }
    // Mirror mode keeps its original logical canvas.
    if (preferNative) return 0;
    double ratio = fmin((double)w/maxWidth,(double)h/maxHeight);
    // Avoid a second resampling pass on medium windows. Keep the small-window
    // tier; the client can scale directly from the original canvas above it.
    int x=maxWidth, y=maxHeight;
    if (ratio <= 2.0/3.0) {
        x=(maxWidth*2/3)&~1; y=(maxHeight*2/3)&~1;
    }
    if ((x==width && y==height) || x<960 || y<540) return 0;
    if (!scaler && VTPixelTransferSessionCreate(NULL,&scaler)) return 0;
    if (encoder) { VTCompressionSessionInvalidate(encoder); CFRelease(encoder); encoder=NULL; }
    width=x; height=y; forceNext=true;
    return (width<<16)|height;
}
int32_t gliffmac_keyframe(void) { return syncFrame; }
void gliffmac_force(void) { forceNext = true; }
int32_t gliffmac_pace(uint32_t fps) {
    if (fps!=60 && fps!=30 && fps!=15) return 0;
    @autoreleasepool {
        if (encoder && VTSessionSetProperty(encoder,kVTCompressionPropertyKey_ExpectedFrameRate,(__bridge CFNumberRef)@(fps))) return 0;
    }
    frameCap=fps;
    return 1;
}
void gliffmac_rate(uint32_t bps) {
    if (encoder) {
        CFNumberRef num = CFNumberCreate(NULL,kCFNumberIntType,&bps);
        OSStatus rc=VTSessionSetProperty(encoder,kVTCompressionPropertyKey_AverageBitRate,num);
        CFRelease(num);
        if (rc) return;
    }
    rate=bps;
}
static void encoded(void *ctx, void *ref, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sample) {
    if (status || !sample || !CMSampleBufferDataIsReady(sample)) return;
    @autoreleasepool {
        CMFormatDescriptionRef fmt = CMSampleBufferGetFormatDescription(sample);
        const unsigned char start[] = {0,0,0,1};
        NSMutableData *out = [NSMutableData data];
        size_t count = 0; int size = 0;
        if (CMVideoFormatDescriptionGetH264ParameterSetAtIndex(fmt,0,NULL,NULL,&count,&size) || size != 4) return;
        NSArray *info = (__bridge NSArray *)CMSampleBufferGetSampleAttachmentsArray(sample,false);
        syncFrame = ![info.firstObject[(__bridge NSString *)kCMSampleAttachmentKey_NotSync] boolValue];
        if (syncFrame) for (size_t i=0; i<count; i++) {
            const uint8_t *p; size_t n;
            if (CMVideoFormatDescriptionGetH264ParameterSetAtIndex(fmt,i,&p,&n,NULL,NULL)) return;
            [out appendBytes:start length:4]; [out appendBytes:p length:n];
        }
        CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sample);
        if (!block) return;
        size_t total = CMBlockBufferGetDataLength(block), offset = 0;
        while (offset < total) {
            uint32_t n;
            if (CMBlockBufferCopyDataBytes(block,offset,4,&n)) return;
            offset += 4; n = ntohl(n);
            if (!n || n > total-offset) return;
            [out appendBytes:start length:4]; size_t at = out.length;
            out.length += n;
            if (CMBlockBufferCopyDataBytes(block,offset,n,(char *)out.mutableBytes+at)) return;
            offset += n;
        }
        packet = out;
    }
}
uint32_t gliffmac_frame(uint64_t id, uint8_t *dst, size_t cap) {
    @autoreleasepool {
        if (virtualOutput && !virtualUsable()) return 0;
        if (!encoder) {
            NSDictionary *spec = @{(__bridge NSString *)kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder:@YES};
            if (VTCompressionSessionCreate(NULL,width,height,kCMVideoCodecType_H264,(__bridge CFDictionaryRef)spec,NULL,NULL,encoded,NULL,&encoder)) return 0;
            if (baselineProfile && VTSessionSetProperty(encoder,kVTCompressionPropertyKey_ProfileLevel,kVTProfileLevel_H264_Baseline_AutoLevel)) return 0;
            VTSessionSetProperty(encoder,kVTCompressionPropertyKey_RealTime,kCFBooleanTrue);
            if (!gliffmac_pace(frameCap)) return 0;
            VTSessionSetProperty(encoder,kVTCompressionPropertyKey_MaxKeyFrameInterval,(__bridge CFNumberRef)@120);
            gliffmac_rate(rate);
            VTSessionSetProperty(encoder,kVTCompressionPropertyKey_AllowFrameReordering,kCFBooleanFalse);
        }
        CVPixelBufferRef pix = NULL;
        if (display) {
            pix = takeDisplay();
            if (!pix) return id == 1 || (virtualOutput && !previous) ? 0 : UINT32_MAX;
        } else {

            if (CVPixelBufferCreate(NULL,maxWidth,maxHeight,kCVPixelFormatType_32BGRA,(__bridge CFDictionaryRef)@{(__bridge NSString *)kCVPixelBufferIOSurfacePropertiesKey:@{}},&pix)) return 0;
            if (CVPixelBufferLockBaseAddress(pix,0)) { CVPixelBufferRelease(pix); return 0; }
            uint8_t *base = CVPixelBufferGetBaseAddress(pix);
            static int detail = -1;
            if (detail < 0) detail = getenv("GLIFF_TEST_DETAIL") && !strcmp(getenv("GLIFF_TEST_DETAIL"),"1");
            for (int y=0;y<maxHeight;y++) {
                uint32_t *row = (uint32_t *)(base+y*CVPixelBufferGetBytesPerRow(pix));
                for (int x=0;x<maxWidth;x++) row[x] = (x+id*12)%maxWidth<40 ? 0xffffffff : 0xff102030 + (x*8/maxWidth)*0x0011180a;
                if (detail && y>=64 && y<320) {
                    for (int x=64;x<576 && x<maxWidth;x++) {
                        if ((x+id*12)%maxWidth>=40) row[x]=((x/2+y/8+id/10)%2) ? 0xffe6e6e6 : 0xff181818;
                    }
                }
            }
            CVPixelBufferUnlockBaseAddress(pix,0);
        }
        if (CVPixelBufferGetWidth(pix)!=width || CVPixelBufferGetHeight(pix)!=height) {
            CVPixelBufferRef scaled = NULL;
            if (!scaler || CVPixelBufferCreate(NULL,width,height,kCVPixelFormatType_32BGRA,(__bridge CFDictionaryRef)@{(__bridge NSString *)kCVPixelBufferIOSurfacePropertiesKey:@{}},&scaled)) { CVPixelBufferRelease(pix); return 0; }
            OSStatus result = VTPixelTransferSessionTransferImage(scaler,pix,scaled);
            CVPixelBufferRelease(pix);
            if (result) { CVPixelBufferRelease(scaled); return 0; }
            pix=scaled;
        }
        packet = nil;
        NSDictionary *force = @{(__bridge NSString *)kVTEncodeFrameOptionKey_ForceKeyFrame:@YES};
        OSStatus err = VTCompressionSessionEncodeFrame(encoder,pix,CMTimeMake(gliffmac_now(),1000000),CMTimeMake(1,frameCap),forceNext ? (__bridge CFDictionaryRef)force : NULL,NULL,NULL);
        forceNext = false;
        CVPixelBufferRelease(pix);
        if (err || VTCompressionSessionCompleteFrames(encoder,kCMTimeInvalid) || !packet.length || packet.length>cap) return 0;
        memcpy(dst,packet.bytes,packet.length); return (uint32_t)packet.length;
    }
}
int32_t gliffmac_read(uint8_t *dst, size_t n) {
    while (n) {
        ssize_t got = read(0,dst,n);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return 0;
        dst += got; n -= got;
    }
    return 1;
}

#include "cursor.h"
#include "audio.h"
int32_t gliffmac_audio(void) { return gliffAudio(); }
#include "input.h"
#include "clipboard.h"
#include "menu.h"
