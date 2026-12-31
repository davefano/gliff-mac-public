// clang -std=c23 -fobjc-arc -Wall -Werror tests/cursor.m -framework AppKit -framework CoreGraphics -o /tmp/gliff-cursor-test
#import <AppKit/AppKit.h>
#include <assert.h>
static CGDirectDisplayID captureID;
#import "../native/cursor.h"

// Synthetic premultiplied RGBA, top row first. No system cursor, capture or input.
static CGImageRef fixture(int w,int h, int block) CF_RETURNS_RETAINED {
    NSMutableData *data=[NSMutableData dataWithLength:w*h*4];
    uint8_t *p=data.mutableBytes;
    for (int i=0;i<w*h;i++) {
        if (i%w<block && i/w<block) memcpy(p+4*i,(uint8_t[]){128,64,0,128},4);
        if (i%w>=w-block && i/w>=h-block) memcpy(p+4*i,(uint8_t[]){0,0,255,255},4);
    }
    CGDataProviderRef provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    CGColorSpaceRef rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image=CGImageCreate(w,h,8,32,w*4,rgb,(CGBitmapInfo)kCGImageAlphaPremultipliedLast,provider,NULL,false,kCGRenderingIntentDefault);
    CGColorSpaceRelease(rgb); CGDataProviderRelease(provider);
    assert(image); return image;
}
int main(void) { @autoreleasepool {
    CGRect target=CGRectMake(-800,-100,800,600);
    assert(cursorOnDisplay(NSMakePoint(-800,1000),900,target));
    assert(!cursorOnDisplay(NSMakePoint(0,800),900,target));
    assert(!cursorOnDisplay(NSMakePoint(-1,400),900,target));
    uint8_t shape[cursorCapacity], dst[cursorCapacity];
    CGImageRef image=fixture(6,4,2);
    uint32_t n=cursorRaster(shape,image,CGSizeMake(3,2),CGPointMake(1,1));
    assert(n==28 && !memcmp(shape,(uint8_t[]){3,2,1,1,0,128,255,128},8));
    assert(!memcmp(shape+24,(uint8_t[]){255,0,0,255},4));
    assert(!memcmp(shape+8,(uint8_t[16]){0},16));
    memset(dst,42,sizeof(dst));
    assert(!cursorChanged(dst,n-1,shape,n) && dst[0]==42);
    assert(cursorChanged(dst,n,shape,n)==n && !memcmp(dst,shape,n));
    assert(!cursorChanged(dst,n,shape,n));
    shape[2]=2;
    assert(cursorChanged(dst,n,shape,n)==n);
    assert(!cursorRaster(shape,image,CGSizeMake(NAN,1),CGPointZero));
    CGImageRelease(image);
    image=fixture(160,150,1);
    n=cursorRaster(shape,image,CGSizeMake(160,150),CGPointMake(158,149));
    assert(n==cursorCapacity && !memcmp(shape,(uint8_t[]){128,128,126,127},4));
    assert(!memcmp(shape+n-4,(uint8_t[]){255,0,0,255},4));
    CGImageRelease(image);
    image=fixture(2,2,2);
    assert(!cursorRaster(shape,image,CGSizeMake(2,2),CGPointZero));
    CGImageRelease(image);
    assert(cursorChanged(dst,8,shape,0)==8 && !memcmp(dst,(uint8_t[8]){1,1},8));
    assert(!cursorChanged(dst,8,shape,0));
    puts("cursor: display bounds, Retina BGRA, cropping, hotspot, capacity, dedupe and clear passed");
} }
