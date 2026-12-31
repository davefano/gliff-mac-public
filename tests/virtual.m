// Offscreen bounds, scale and origin tests. Does not create a display.
#import <AppKit/AppKit.h>
#include "../native/virtual.h"
int main(void) { @autoreleasepool {
    limitW=2560; limitH=1600;
    assert(virtualSize(65535,65535)==((2560u<<16)|1600));
    assert(virtualSize(1431,891)==((1430u<<16)|890));
    assert(!virtualSize(958,880) && !virtualSize(1100,500));
    limitW=1280; limitH=800; assert(virtualSize(2560,1600)==((1280u<<16)|800));
    assert(virtualScale(2560,1600)==2 && virtualScale(1920,1080)==1);
    CGRect r=CGRectMake(-1280,40,1280,800);
    assert(CGPointEqualToPoint(displayPoint(r,640,400,1280,800),CGPointMake(-640,440)));
    assert(CGPointEqualToPoint(displayPoint(r,9999,-1,1280,800),CGPointMake(-1,40)));
    assert(CGPointEqualToPoint(displayPoint(r,0,800,1280,800),CGPointMake(-1280,839)));
    assert(!virtualOutput && !virtualUsable());
    puts("Virtual geometry, bounds, scale, offset, clamping passed");
} }
