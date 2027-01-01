// Offscreen only. Never start listeners, the menu application or a worker.
#include "../native/mac.m"
@interface SetupFixture : GliffHost
@property(copy) NSString *destination;
@property BOOL fixtureVirtual;
@end
@implementation SetupFixture
- (NSString *)bridgePath { return self.destination; }
- (NSString *)bridgeSource { return @".build/Gliff Mac.app/Contents/Resources/gliff-mac"; }
- (BOOL)virtualRequested { return self.fixtureVirtual; }
- (void)setVirtualRequested:(BOOL)value { self.fixtureVirtual=value; }
- (NSInteger)displayMode:(NSString *)name { return [name isEqual:@"extend"] ? 2 : [name isEqual:@"mirror"] ? 1 : 0; }
- (void)refresh {} // No TCC checks in the offscreen fixture.
@end
int main(int argc,char **argv) { @autoreleasepool {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    SetupFixture *h=[SetupFixture new];
    NSString *folder=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    h.destination=[folder stringByAppendingPathComponent:@"bin/gliff-mac"];
    assert(!h.bridgeReady); [h installBridge:nil]; assert(h.bridgeReady);
    assert([@"local changes" writeToFile:h.destination atomically:YES encoding:NSUTF8StringEncoding error:NULL]);
    assert(!h.bridgeReady); assert(![NSFileManager.defaultManager copyItemAtPath:h.bridgeSource toPath:h.bridgePath error:NULL]);
    assert([[NSString stringWithContentsOfFile:h.destination encoding:NSUTF8StringEncoding error:NULL] isEqual:@"local changes"]);
    assert([NSFileManager.defaultManager removeItemAtPath:folder error:NULL]);
     h.dir=@"/nonexistent/gliff-test"; [h buildMenu]; [h buildSetup];
    for (NSInteger i=0;i<=InputMappingCount;i++) {
        NSMenuItem *option=[h.inputMenu itemAtIndex:i+1+(i==InputMappingCount)];
        assert(option.tag==i && option.target==h && option.action==@selector(changeInput:));
    }
    for (NSString *name in @[@"rich",@"files",@"audio",@"sound",@"text",@"control",@"check"]) {
        NSString *mode=[@"device-" stringByAppendingString:name];
        assert(![socketName(mode) isEqual:devicePath(h.dir,name).lastPathComponent]);
    }
    h.audioApproved=YES; [h stopAudio]; assert(!h.audioApproved);
    int pair[2]; assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    assert(write(pair[1],"hello",5)==5 && [h requestConnected:pair[0]]);
    close(pair[1]); assert(![h requestConnected:pair[0]]); close(pair[0]);
    for (int i=0;i<2;i++) {
        NSTask *child=[NSTask new]; child.executableURL=[NSURL fileURLWithPath:@"/bin/sleep"];
        child.arguments=@[@"5"]; assert([child launchAndReturnError:NULL]);
        h.audioWorker=child; h.audioApproved=YES;
        if (i) [h halt:nil]; else [h endAudio:nil];
        [child waitUntilExit]; assert(child.terminationReason==NSTaskTerminationReasonUncaughtSignal);
        assert(!h.audioApproved && !h.audioWorker);
    }
    assert(h.root && h.setup && h.arm.target==h && h.control.target==h && h.stop.target==h);
    assert(h.next.itemArray.count==3 && h.devices != nil);
    assert(h.virtualDisplay.target==h && h.virtualDisplay.action==@selector(toggleVirtualDisplay:));
    assert([h.virtualDisplay.title isEqual:@"Virtual Display"] && !h.virtualRequested);
    NSDictionary *env=@{@"GLIFF_VIRTUAL_DISPLAY":@"inherited", @"OTHER":@"keep"};
    assert(![h workerEnvironment:env live:YES][@"GLIFF_VIRTUAL_DISPLAY"]);
    assert([[h workerEnvironment:env live:YES device:@"extend"][@"GLIFF_VIRTUAL_DISPLAY"] isEqual:@"1"]);
    assert(![h workerEnvironment:env live:NO device:@"extend"][@"GLIFF_VIRTUAL_DISPLAY"]);
    assert(![h workerEnvironment:env live:YES device:@"other"][@"GLIFF_VIRTUAL_DISPLAY"]);
    [h toggleVirtualDisplay:nil]; assert(h.virtualRequested);
    assert(![h workerEnvironment:env live:YES device:@"mirror"][@"GLIFF_VIRTUAL_DISPLAY"]);
    assert([[h workerEnvironment:env live:YES][@"GLIFF_VIRTUAL_DISPLAY"] isEqual:@"1"]);
    assert(![h workerEnvironment:env live:NO][@"GLIFF_VIRTUAL_DISPLAY"]);
    assert([[h workerEnvironment:env live:NO][@"OTHER"] isEqual:@"keep"]);
    h.worker=[NSTask new]; [h toggleVirtualDisplay:nil]; assert(h.virtualRequested); h.worker=nil;
    h.until=NSProcessInfo.processInfo.systemUptime+60; [h toggleVirtualDisplay:nil]; assert(h.virtualRequested); h.until=0;
    h.pairUntil=NSProcessInfo.processInfo.systemUptime+60; [h toggleVirtualDisplay:nil]; assert(h.virtualRequested); h.pairUntil=0;
    h.verifying=YES; [h toggleVirtualDisplay:nil]; assert(h.virtualRequested); h.verifying=NO;
    [h toggleVirtualDisplay:nil]; assert(!h.virtualRequested);
    NSView *v=h.setup.contentView;
    for (NSView *child in v.subviews) if ([child isKindOfClass:NSImageView.class] && child.frame.size.width>60) [(NSImageView *)child setImage:[[NSImage alloc] initWithContentsOfFile:@"assets/GliffMac.png"]];
    h.hint.stringValue=@"Allow Screen Recording in System Settings. If macOS asks, quit and reopen Gliff Mac."; h.bridgeButton.title=@"Install";
    h.setup.appearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];
    v.wantsLayer=YES; v.layer.backgroundColor=NSColor.windowBackgroundColor.CGColor;
    [v layoutSubtreeIfNeeded]; [v displayIfNeeded];
    NSBitmapImageRep *rep=[v bitmapImageRepForCachingDisplayInRect:v.bounds]; [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
    assert([[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@".build/setup.png" atomically:YES]);
    puts("Offscreen menu and setup passed");
} }
