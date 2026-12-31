#import <ApplicationServices/ApplicationServices.h>
#include <assert.h>
static int count, width=1286, height=722, maxWidth=1920, maxHeight=1080;
static CGEventType last;
static CGPoint location;
static CGEventFlags flags;
static void mockPost(CGEventTapLocation tap, CGEventRef event) {
    count++; last=CGEventGetType(event); location=CGEventGetLocation(event); flags=CGEventGetFlags(event);
}
#define CGEventPost mockPost
#import "../native/input.h"
int main(void) {
    gliffmac_input(2,30,1,0); assert(count==0);
    enabled=true;
    gliffmac_input(2,125,1,0); gliffmac_input(2,30,1,0);
    assert(last==kCGEventKeyDown && (flags & kCGEventFlagMaskCommand));
    gliffmac_input(3,0,960,540);
    CGRect r=CGDisplayBounds(CGMainDisplayID());
    assert(fabs(location.x-CGRectGetMidX(r))<1 && fabs(location.y-CGRectGetMidY(r))<1);
    gliffmac_input(4,272,1,0); gliffmac_input(3,0,100,100); assert(last==kCGEventLeftMouseDragged);
    int n=count; gliffmac_input(3,0,NAN,10); gliffmac_input(2,200,1,0); assert(count==n);
    releaseInput(); assert(count==n+3 && !enabled && !held[30] && !held[125] && !buttons[0]);
    puts("mock input: blocked by default, Command+A, scaling, drag, invalid events and release passed");
}
