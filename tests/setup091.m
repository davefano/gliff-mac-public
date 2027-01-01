// Offline fixture: no host launch, TCC checks, login changes or persistent defaults.
#import <AppKit/AppKit.h>
#import <ServiceManagement/ServiceManagement.h>
#include <assert.h>
@interface SetupMemory : NSObject
@property BOOL enabled;
@property NSInteger writes;
@end
@implementation SetupMemory
- (BOOL)boolForKey:(NSString *)key { assert([key isEqual:@"AllowPairRequests"]); return self.enabled; }
- (void)setBool:(BOOL)value forKey:(NSString *)key {
    assert([key isEqual:@"AllowPairRequests"]); self.enabled=value; self.writes++;
}
@end
@interface SetupHost : NSObject
@property(strong) NSWindow *setup;
@property(strong) NSTextField *hint;
@property(strong) NSButton *screenButton, *inputButton, *bridgeButton;
@end
@implementation SetupHost
- (void)refresh {}
- (void)permit:(id)sender { abort(); }
- (void)access:(id)sender { abort(); }
- (void)toggleLogin:(id)sender { abort(); }
#include "../native/setup.h"
@end
@interface OfflineSetup : SetupHost
@property(strong) SetupMemory *memory;
@property(copy) NSString *folder;
@end
@implementation OfflineSetup
- (NSUserDefaults *)setupDefaults { return (id)self.memory; }
- (NSString *)bridgePath { return [self.folder stringByAppendingPathComponent:@"bin/gliff-mac"]; }
- (NSString *)bridgeSource { return [self.folder stringByAppendingPathComponent:@"helper"]; }
- (void)syncSetup { abort(); }
- (void)refresh { [self renderSetupScreen:YES input:NO login:SMAppServiceStatusNotRegistered]; }
@end
int main(void) { @autoreleasepool {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    OfflineSetup *host=[OfflineSetup new]; host.memory=[SetupMemory new];
    host.folder=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSFileManager *fm=NSFileManager.defaultManager;
    assert([fm createDirectoryAtPath:host.folder withIntermediateDirectories:NO attributes:nil error:NULL]);
    assert([fm createFileAtPath:host.bridgeSource contents:[@"fixture" dataUsingEncoding:NSUTF8StringEncoding] attributes:@{NSFilePosixPermissions:@0700}]);
    [host buildSetup]; [host renderSetupScreen:NO input:YES login:SMAppServiceStatusEnabled];
    NSButton *remote=[host.setup.contentView viewWithTag:902], *login=[host.setup.contentView viewWithTag:901];
    assert(remote && !remote.state && !host.memory.writes && [login.title isEqual:@"Turn Off"]);
    assert(host.screenButton.enabled && !host.inputButton.enabled && host.bridgeButton.enabled);
    [host installBridge:nil]; assert(host.bridgeReady && !host.bridgeButton.enabled);
    assert(!host.screenButton.enabled && host.inputButton.enabled && [login.title isEqual:@"Turn On"]);
    [remote performClick:nil]; assert(host.memory.enabled && host.memory.writes==1);
    remote.state=NSControlStateValueOff; [host refresh]; assert(remote.state==NSControlStateValueOn);
    [remote performClick:nil]; assert(!host.memory.enabled && host.memory.writes==2);
    [host renderSetupScreen:YES input:YES login:SMAppServiceStatusRequiresApproval];
    assert(!login.enabled && [host.hint.stringValue containsString:@"Login Items"]);
    for (NSView *child in host.setup.contentView.subviews) {
        assert(NSContainsRect(host.setup.contentView.bounds,child.frame));
        if ([child isKindOfClass:NSTextField.class]) {
            NSTextField *field=(id)child;
            assert([field.cell cellSizeForBounds:NSMakeRect(0,0,field.frame.size.width,1000)].height<=field.frame.size.height);
        }
    }
    assert([@"keep" writeToFile:host.bridgePath atomically:YES encoding:NSUTF8StringEncoding error:NULL]);
    [host installBridge:nil]; assert(!host.bridgeReady && !host.bridgeButton.enabled);
    assert([[NSString stringWithContentsOfFile:host.bridgePath encoding:NSUTF8StringEncoding error:NULL] isEqual:@"keep"]);
    assert([fm removeItemAtPath:host.bridgePath error:NULL]);
    assert([fm createSymbolicLinkAtPath:host.bridgePath withDestinationPath:@"missing" error:NULL]);
    [host installBridge:nil]; assert(!host.bridgeButton.enabled && !host.bridgeReady);
    assert([[fm destinationOfSymbolicLinkAtPath:host.bridgePath error:NULL] isEqual:@"missing"]);
    assert([fm removeItemAtPath:host.folder error:NULL]);
    puts("Offline setup passed");
} }
