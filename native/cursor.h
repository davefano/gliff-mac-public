#pragma once
#import <AppKit/AppKit.h>
#include <string.h>

enum { cursorLimit = 128, cursorCapacity = 4 + 4*cursorLimit*cursorLimit };

// AppKit uses bottom-left screen coordinates; Quartz uses top-left display bounds.
static bool cursorOnDisplay(NSPoint mouse, CGFloat primaryHeight, CGRect bounds) {
    return CGRectContainsPoint(bounds, CGPointMake(mouse.x, primaryHeight-mouse.y));
}

// The image may have a Retina backing. Draw one pixel per logical point and
// crop around the hotspot, keeping the top row first in the wire buffer.
static uint32_t cursorRaster(uint8_t *out, CGImageRef image, CGSize size, CGPoint hot) {
    if (!image || !(size.width>0 && size.width<=INT_MAX && size.height>0 && size.height<=INT_MAX) ||
        !isfinite(hot.x) || !isfinite(hot.y)) return 0;
    int width=ceil(size.width), height=ceil(size.height);
    int w=MIN(width,cursorLimit), h=MIN(height,cursorLimit);
    int x=fmin(width-1,fmax(0,round(hot.x))), y=fmin(height-1,fmax(0,round(hot.y)));
    int left=MIN(width-w,MAX(0,x-w/2)), top=MIN(height-h,MAX(0,y-h/2));
    uint8_t *pixels=out+4;
    CGColorSpaceRef rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!rgb) return 0;
    CGContextRef ctx=CGBitmapContextCreate(pixels,w,h,8,w*4,rgb,
        kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
    CGColorSpaceRelease(rgb);
    if (!ctx) return 0;
    CGContextSetBlendMode(ctx,kCGBlendModeCopy);
    CGContextDrawImage(ctx,CGRectMake(-left,h+top-height,width,height),image);
    CGContextRelease(ctx);
    bool uniform=true;
    for (int i=0;i<w*h;i++) {
        uint8_t *p=pixels+4*i;
        unsigned a=p[3];
        // Stock Gliff expects straight BGRA, not Quartz's premultiplied BGRA.
        for (int c=0;c<3;c++) p[c]=a ? MIN(255u,(255u*p[c]+a/2)/a) : 0;
        if (memcmp(p,pixels,4)) uniform=false;
    }
    if (uniform) return 0;
    out[0]=w; out[1]=h; out[2]=x-left; out[3]=y-top;
    return 4+4*w*h;
}

// One interactive session per worker. Never advance the cache on a short write.
static uint32_t cursorChanged(uint8_t *dst, size_t cap, const uint8_t *shape, uint32_t len) {
    static const uint8_t clear[8]={1,1};
    static uint8_t previous[cursorCapacity];
    static uint32_t last;
    if (!len) { shape=clear; len=sizeof(clear); }
    if (!dst || cap<len || (last==len && !memcmp(previous,shape,len))) return 0;
    memcpy(dst,shape,len);
    memcpy(previous,shape,len);
    last=len;
    return len;
}

uint32_t gliffmac_cursor(uint8_t *dst, size_t cap) {
    if (![NSThread isMainThread] || !dst || cap<8) return 0;
    static uint8_t shape[cursorCapacity];
    uint32_t len=0;
    @autoreleasepool {
        @try {
            if (captureID && CGDisplayIsActive(captureID) &&
                cursorOnDisplay(NSEvent.mouseLocation,CGDisplayBounds(CGMainDisplayID()).size.height,
                                CGDisplayBounds(captureID))) {
                NSCursor *cursor=NSCursor.currentSystemCursor;
                NSImage *image=cursor.image;
                if (image) len=cursorRaster(shape,[image CGImageForProposedRect:NULL context:nil hints:nil],
                                            image.size,cursor.hotSpot);
            }
        } @catch (NSException *exception) { len=0; }
    }
    return cursorChanged(dst,cap,shape,len);
}
