// Explicit display test; no capture, input, permissions or preferences.
// clang -std=c23 -fobjc-arc -framework AppKit tests/virtual-lifecycle.m -o .build/lifecycle
// caffeinate -du .build/lifecycle
#import <AppKit/AppKit.h>
#include "../native/virtual.h"
int main(int argc,char **argv) { @autoreleasepool {
    if (argc==3) {
        CGDirectDisplayID list[32]; uint32_t count=0;
        assert(CGGetOnlineDisplayList(32,list,&count)==kCGErrorSuccess && count>0);
        for (int i=0;i<count;i++) if (list[i]==atoi(argv[2])) return 1;
        return 0;
    }
    if (argc==2) {
        assert(createVirtual(2560,1600,2));
        assert(setVirtualMode(2200,1400,2));
        assert(setVirtualMode(1600,1000,1));
        assert(setVirtualMode(1366,768,1));
        assert(setVirtualMode(2560,1600,2));
        printf("%u\n",captureID); fflush(stdout);
        if (!strcmp(argv[1],"abrupt")) raise(SIGKILL);
        return 0;
    }
    CGDirectDisplayID mainID=CGMainDisplayID(); CGRect bounds=CGDisplayBounds(mainID);
    for (NSString *mode in @[@"normal",@"abrupt"]) {
        NSTask *worker=[NSTask new]; worker.executableURL=[NSURL fileURLWithPath:@(argv[0])];
        worker.arguments=@[mode]; NSPipe *out=[NSPipe pipe]; worker.standardOutput=out;
        assert([worker launchAndReturnError:NULL]); [worker waitUntilExit];
        assert(worker.terminationStatus==([mode isEqual:@"normal"] ? 0 : SIGKILL));
        CGDirectDisplayID displayID=[[[NSString alloc] initWithData:out.fileHandleForReading.readDataToEndOfFile encoding:NSASCIIStringEncoding] intValue];
        assert(displayID && displayID!=mainID);
        BOOL gone=NO;
        for (int i=0;i<30 && !gone;i++) {
            usleep(100000);
            NSTask *check=[NSTask new]; check.executableURL=worker.executableURL;
            check.arguments=@[@"check",@(displayID).stringValue];
            assert([check launchAndReturnError:NULL]); [check waitUntilExit];
            gone=check.terminationStatus==0;
        }
        printf("%s: gone=%d sameMain=%d sameBounds=%d\n",mode.UTF8String,gone,CGMainDisplayID()==mainID,CGRectEqualToRect(bounds,CGDisplayBounds(mainID)));fflush(stdout);
        assert(gone && CGMainDisplayID()==mainID && CGRectEqualToRect(bounds,CGDisplayBounds(mainID)));
        printf("%s: virtual removed, main display unchanged\n",mode.UTF8String);
    }
} }
