#import <ApplicationServices/ApplicationServices.h>
#include <pthread.h>
#include "input-options.h"
static InputOptions inputOptions;
// Linux evdev physical codes -> macOS virtual keys. Unmapped keys are ignored.
static const int16_t keys[] = {
 -1,53,18,19,20,21,23,22,26,28,25,29,27,24,51,48,
 12,13,14,15,17,16,32,34,31,35,33,30,36,59,0,1,
 2,3,5,4,38,40,37,41,39,50,56,42,6,7,8,9,
 11,45,46,43,47,44,60,67,58,49,-1,122,120,99,118,96,
 97,98,100,101,109,71,-1,89,91,92,78,86,87,88,69,83,
 84,85,82,65,-1,-1,10,103,111,-1,-1,-1,-1,-1,-1,-1,
 76,62,75,-1,61,-1,115,126,116,123,124,119,125,121,114,117,
 -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,55,54
};
static bool held[128], buttons[3], enabled;
static CGPoint point;
static pthread_mutex_t eventLock = PTHREAD_MUTEX_INITIALIZER;
static CGEventFlags modifiers(void) {
    return ((held[42]||held[54])?kCGEventFlagMaskShift:0) |
           ((held[29]||held[97])?kCGEventFlagMaskControl:0) |
           ((held[56]||held[100])?kCGEventFlagMaskAlternate:0) |
           ((held[125]||held[126])?kCGEventFlagMaskCommand:0);
}
static void deliver(CGEventRef e) {
    if (!e) return;
    CGEventSetFlags(e,modifiers()); CGEventPost(kCGSessionEventTap,e); CFRelease(e);
}
static void keyEvent(int code,bool down) {
    if (code<0 || code>=sizeof(keys)/sizeof(*keys) || keys[code]<0 || (!down && !held[code])) return;
    bool repeat = held[code] && down;
    held[code]=down;
    CGEventRef e=CGEventCreateKeyboardEvent(NULL,keys[code],down);
    if (e && repeat) CGEventSetIntegerValueField(e,kCGKeyboardEventAutorepeat,1);
    deliver(e);
}
static void mouseEvent(int b, bool down) {
    if (b<0 || b>2 || buttons[b]==down) return;
    const CGEventType types[][2]={{kCGEventLeftMouseUp,kCGEventLeftMouseDown},{kCGEventRightMouseUp,kCGEventRightMouseDown},{kCGEventOtherMouseUp,kCGEventOtherMouseDown}};
    buttons[b]=down;
    CGEventRef event=CGEventCreateMouseEvent(NULL,types[b][down],point,b);
    if (event) CGEventSetIntegerValueField(event,kCGMouseEventClickState,1);
    deliver(event);
}
static void releaseInput(void) {
    pthread_mutex_lock(&eventLock);
    enabled=false;
    for (int b=0;b<3;b++) if (buttons[b]) mouseEvent(b,false);
    for (int k=0;k<128;k++) if (held[k]) keyEvent(k,false);
    pthread_mutex_unlock(&eventLock);
}
int32_t gliffmac_enable(void) {
    if (!AXIsProcessTrusted() || !CGPreflightPostEventAccess()) return 0;
    CGEventRef event=CGEventCreate(NULL); if (!event) return 0;
    point=CGEventGetLocation(event); CFRelease(event);
    if (virtualOutput) point=displayPoint(CGDisplayBounds(captureID),0.5,0.5,1,1);
    inputOptions=inputOptionsFromDefaults(NSUserDefaults.standardUserDefaults);
    enabled=true; atexit(releaseInput); return 1;
}
void gliffmac_input(uint32_t kind,uint32_t code,double x,double y) {
    if (!isfinite(x) || !isfinite(y)) return;
    pthread_mutex_lock(&eventLock);
    if (enabled && (!virtualOutput || virtualUsable())) {
        CGRect r=CGDisplayBounds(captureID);
        if (virtualOutput && !CGRectContainsPoint(r,point)) point=displayPoint(r,0.5,0.5,1,1);
        if (kind==2 && code<128) keyEvent(inputMappedCode(inputOptions.mapping,code),x!=0);
        if (kind==3 && width && height) {
            point=displayPoint(r,x,y,maxWidth,maxHeight);
            int b=buttons[0]?0:buttons[1]?1:buttons[2]?2:3;
            CGEventType types[]={kCGEventLeftMouseDragged,kCGEventRightMouseDragged,kCGEventOtherMouseDragged,kCGEventMouseMoved};
            deliver(CGEventCreateMouseEvent(NULL,types[b],point,b==3?0:b));
        }
        if (kind==4 && code>=272 && code<=274) mouseEvent(code-272,x!=0);
        if (kind==5 && code<=1) {
            int delta=inputScrollDelta(&inputOptions,code,x);
            if (delta) {
                CGEventRef scroll=CGEventCreateScrollWheelEvent(NULL,kCGScrollEventUnitPixel,2,code?0:delta,code?delta:0);
                if (scroll && inputOptions.smooth) CGEventSetIntegerValueField(scroll,kCGScrollWheelEventIsContinuous,1);
                if (scroll && virtualOutput) CGEventSetLocation(scroll,point);
                deliver(scroll);
            }
        }
    }
    pthread_mutex_unlock(&eventLock);
}
