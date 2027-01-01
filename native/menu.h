#import <AppKit/AppKit.h>
#import <ServiceManagement/ServiceManagement.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <libproc.h>
#include <fcntl.h>
#include "trust.h"
#include "pairing.h"
#include "diagnostics.h"

// The display worker must be launched by the app, not directly via SSH.
int32_t gliffmac_worker(void) {
    char parent[PROC_PIDPATHINFO_MAXSIZE], self[PROC_PIDPATHINFO_MAXSIZE];
    struct sockaddr_un sa = {0}; socklen_t n = sizeof(sa);
    pid_t owner = getppid();
    int valid = proc_pidpath(owner,parent,sizeof(parent)) > 0 &&
        proc_pidpath(getpid(),self,sizeof(self)) > 0 && !strcmp(parent,self) &&
        !getpeername(0,(struct sockaddr *)&sa,&n) && sa.sun_family == AF_UNIX;
    if (!valid) return 0;
    static dispatch_source_t watch;
    watch = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC,owner,DISPATCH_PROC_EXIT,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0));
    if (!watch) return 0;
    dispatch_source_set_event_handler(watch, ^{ releaseInput(); _exit(0); });
    dispatch_resume(watch);
    signal(SIGPIPE,SIG_IGN);
    signal(SIGTERM,SIG_IGN);
    static dispatch_source_t stop;
    stop = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL,SIGTERM,0,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0));
    if (!stop) return 0;
    dispatch_source_set_event_handler(stop, ^{ releaseInput(); _exit(0); });
    dispatch_resume(stop);
    struct timeval timeout = {20,0};
    setsockopt(0,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    setsockopt(1,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
    return getppid() == owner;
}
@interface GliffHost : NSObject <NSApplicationDelegate,NSMenuDelegate>
@property(strong) NSWindow *setup;
@property(strong) NSTextField *hint;
@property(strong) NSButton *screenButton, *inputButton, *bridgeButton;
@property(strong) NSMenu *root, *next, *inputMenu;
@property(strong) NSMenuItem *nextRow;
@property(strong) NSStatusItem *item;
@property(strong) NSMenuItem *summary, *arm, *control, *stop, *login, *performance, *nativeSize, *baseline, *virtualDisplay;
@property BOOL virtualRequested;
@property(copy) NSString *stats;
@property(strong) NSTask *worker, *audioWorker;
@property(strong) NSMutableArray *sources;
@property(copy) NSString *dir, *note;
@property double until, pairUntil, nextRequest;
@property(copy) NSString *activeDevice, *shareLabel;
@property(strong) NSMenuItem *invite, *devicesRow, *devicePause, *endAudioItem;
@property(strong) NSMenu *devices;
@property BOOL audioApproved, sharing, interactive, textSharing, fileSharing, verifying;
@property NSUInteger generation;
@property(copy) NSString *lastExit, *lastDecision;
@end
@implementation GliffHost
#include "setup.h"
#include "agents.h"
#include "status-menu.h"
#include "devices.h"
- (BOOL)armed { return self.until > NSProcessInfo.processInfo.systemUptime; }
- (BOOL)virtualRequested { return [NSUserDefaults.standardUserDefaults boolForKey:@"VirtualDisplay"]; }
- (void)setVirtualRequested:(BOOL)requested {
    [NSUserDefaults.standardUserDefaults setBool:requested forKey:@"VirtualDisplay"];
}
- (BOOL)canChangeDisplay { return !self.worker && !self.armed && !self.pairing && !self.verifying; }
- (void)toggleVirtualDisplay:(id)sender {
    if (!self.canChangeDisplay) return;
    self.virtualRequested=!self.virtualRequested;
    [self refresh];
}
- (NSDictionary *)workerEnvironment:(NSDictionary *)inherited live:(BOOL)live {
    return [self workerEnvironment:inherited live:live device:nil];
}
- (NSDictionary *)workerEnvironment:(NSDictionary *)inherited live:(BOOL)live device:(NSString *)name {
    NSInteger mode=[self displayMode:name];
    NSMutableDictionary *env=[inherited mutableCopy];
    if (live && (mode==2 || (mode==0 && self.virtualRequested))) env[@"GLIFF_VIRTUAL_DISPLAY"]=@"1";
    else [env removeObjectForKey:@"GLIFF_VIRTUAL_DISPLAY"];
    return env;
}
- (void)toggleVideo:(NSMenuItem *)item {
    NSString *key=item==self.nativeSize ? @"PreferNative" : @"BaselineProfile";
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    [prefs setBool:![prefs boolForKey:key] forKey:key];
    [self refresh];
}
- (void)refresh {
    self.virtualDisplay.state=self.virtualRequested;
    self.virtualDisplay.enabled=self.canChangeDisplay;
    self.nativeSize.state=[NSUserDefaults.standardUserDefaults boolForKey:@"PreferNative"];
    self.baseline.state=[NSUserDefaults.standardUserDefaults boolForKey:@"BaselineProfile"];
    self.performance.hidden=!self.stats;
    if (!self.stats) self.performance.title=@"Waiting for metrics";
    BOOL allowed = CGPreflightScreenCaptureAccess();
    NSString *symbol=self.sharing?@"rectangle.inset.filled.and.person.filled":self.armed?@"timer":@"display";
    self.item.button.image=[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:@"Gliff Mac"] ?: [NSImage imageWithSystemSymbolName:@"display" accessibilityDescription:@"Gliff Mac"];
    self.item.button.imagePosition=NSImageLeft;
    self.item.button.title=self.sharing?(self.interactive?@" Control":@" Live"):self.armed?@" Ready":@"";
    self.summary.title=self.worker ? (self.sharing ? (self.interactive ? @"Remote control active" : @"Sharing · View only") : @"Streaming test pattern") : self.armed ? @"Waiting for a viewer · 60s" : self.note ?: (allowed ? @"Gliff Mac · Not sharing" : @"Gliff Mac · Setup needed");
    if (self.activeDevice) self.summary.title=[self.activeDevice stringByAppendingString:self.shareLabel ?: @" · Control"];
    if (self.pairing) { self.summary.title=@"Pairing · Run gliff-mac pair HOST"; self.item.button.title=@" Pairing"; }
    [self syncDevices];
    self.endAudioItem.hidden=!self.audioApproved && self.audioWorker==nil;
    self.endAudioItem.title=self.audioWorker?@"Stop Audio":@"Cancel Audio Permission";
    self.nextRow.hidden=self.worker || self.armed || self.pairing;
    self.stop.hidden=!self.worker && !self.armed;
    if (self.audioWorker) self.summary.title=[self.summary.title stringByAppendingString:@" + audio"];
    self.item.button.toolTip=self.summary.title;
    self.stop.title=self.armed?@"Cancel Invitation":self.activeDevice?@"Stop Sharing & Pause Access":@"Stop Sharing";
    [self syncSetup];
    self.arm.enabled = allowed && !self.worker && !self.armed;
    self.control.enabled = self.arm.enabled && AXIsProcessTrusted();
    self.stop.enabled = self.worker || self.armed;
    self.login.state = SMAppService.mainAppService.status == SMAppServiceStatusEnabled ? NSControlStateValueOn : NSControlStateValueOff;
}
- (void)menuWillOpen:(NSMenu *)menu { [self refresh]; }
- (void)permit:(id)sender {
    self.note = nil;
    if (!CGPreflightScreenCaptureAccess() && !CGRequestScreenCaptureAccess())
        [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"]];
    [self refresh];
}
- (void)access:(id)sender {
    NSDictionary *opts = @{(__bridge NSString *)kAXTrustedCheckOptionPrompt:@YES};
    if (!AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts))
        [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];
    [self refresh];
}
- (void)allow:(id)sender {
    if (!CGPreflightScreenCaptureAccess() || self.worker || self.pairing || self.verifying) return;
    self.interactive = sender == self.control;
    self.note = nil; self.until = NSProcessInfo.processInfo.systemUptime+60; [self refresh];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,61*NSEC_PER_SEC),dispatch_get_main_queue(),^{ [self refresh]; });
}
- (void)halt:(id)sender {
    if(sender && self.activeDevice) [NSUserDefaults.standardUserDefaults setBool:YES forKey:@"PausePairedDevices"];
    [self stopAudio];
    self.generation++; self.until = 0; self.note = nil; if (self.worker.running) [self.worker terminate]; [self refresh];
}
- (void)toggleLogin:(id)sender {
    SMAppService *app = SMAppService.mainAppService;
    NSError *err = nil;
    if (app.status == SMAppServiceStatusEnabled) [app unregisterAndReturnError:&err]; else [app registerAndReturnError:&err];
    if (err) [[NSAlert alertWithError:err] runModal];
    [self refresh];
}
- (void)acceptClient:(int)fd mode:(NSString *)mode {
    uid_t u; gid_t g;
    if (getpeereid(fd,&u,&g) || u != getuid()) { close(fd); return; }
    if ([mode isEqual:@"client"] || [mode isEqual:@"manager"]) {
        NSString *resource=[mode isEqual:@"client"] ? @"gliff-client" : @"gliff-manager";
        NSData *script=[NSData dataWithContentsOfFile:[NSBundle.mainBundle pathForResource:resource ofType:nil]];
        if (script.length && script.length<32768) send(fd,script.bytes,script.length,MSG_DONTWAIT);
        close(fd); return;
    }
    if ([mode isEqual:@"status"]) {
        dprintf(fd,"accessibility=%s screen=%s armed=%d session=%s mode=%s decision=%s last_live_exit=%s viewer=%s login=%ld text=%d files=%d version=%s pairing=%d devices_paused=%d virtual_requested=%d audio=%d pair_requests=%d %s\n",AXIsProcessTrusted()?"granted":"not-granted",CGPreflightScreenCaptureAccess()?"granted":"not-granted",self.armed,self.sharing?(self.interactive?"control":"live"):self.worker?"pattern":"idle",self.armed?(self.interactive?"control":"view"):"none",(self.lastDecision ?: @"none").UTF8String,(self.lastExit ?: @"none").UTF8String,self.activeDevice.UTF8String?:"none",(long)SMAppService.mainAppService.status,self.textSharing,self.fileSharing,[[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"] UTF8String],self.pairing,self.devicesPaused,self.virtualRequested,self.audioWorker!=nil,self.requestsEnabled,(self.stats ?: @"stats=none").UTF8String); close(fd); return;
    }
    if ([mode isEqual:@"pair"] || [mode isEqual:@"pair-request"] || [mode hasPrefix:@"device-"]) { [self handleDevice:fd mode:mode]; return; }
    if (self.pairing || self.verifying) { close(fd); return; }
    [self startClient:fd mode:mode device:nil];
}
- (void)startClient:(int)fd mode:(NSString *)mode device:(NSString *)name {
    BOOL trusted = name != nil;
    BOOL rich = trusted && [mode isEqual:@"device-rich"];
    BOOL files = trusted && [mode isEqual:@"device-files"];
    BOOL text = rich || (trusted && [mode isEqual:@"device-text"]);
    BOOL control = trusted || [mode isEqual:@"control"];
    BOOL live = control || [mode isEqual:@"screen"];
    NSString *why = nil;
    if (self.worker) why = @"busy";
    else if (live && !CGPreflightScreenCaptureAccess()) why = @"screen-permission";
    else if (control && !AXIsProcessTrusted()) why = @"accessibility";
    else if (!trusted && live && !self.armed) why = control ? @"approve-control" : @"approve-view";
    else if (!trusted && live && control != self.interactive) why = @"wrong-mode";
    else if (!live && self.armed) why = @"busy";
    if (live) self.lastDecision = why ?: @"accepted";
    if (why) {
        // Gliff v1 ServerMsg::Error, code 256 (setup). No worker or grant consumed.
        NSString *msg = @{@"busy":@"Gliff Mac is busy. Close the other session first.",
          @"screen-permission":@"Enable Screen Recording for Gliff Mac on the Mac.",
          @"accessibility":@"Enable Accessibility for Gliff Mac on the Mac.",
          @"approve-control":@"On the Mac: Gliff > Allow Next Viewer - Keyboard & Mouse.",
          @"approve-view":@"On the Mac: Gliff > Allow Next Viewer - View Only.",
          @"wrong-mode":@"Wrong approval mode. Cancel and approve the requested mode on the Mac."}[why];
        uint8_t buf[256] = {0,0,0,0,0,0,0,0,0x82,9,0x83,0x19,1,0,0x78,0};
        size_t len = strlen(msg.UTF8String);
        if (len >= 24 && len < 230) {
            buf[0]=9+len; buf[15]=len; memcpy(buf+16,msg.UTF8String,len); buf[16+len]=1;
            send(fd,buf,17+len,MSG_DONTWAIT);
        }
        shutdown(fd,SHUT_WR); close(fd); return;
    }
    if (live) self.until = 0;
    int out = dup(fd); if (out < 0) { close(fd); return; }
    NSTask *task = [NSTask new];
    task.executableURL = NSBundle.mainBundle.executableURL;
    task.environment = [self workerEnvironment:NSProcessInfo.processInfo.environment live:live device:name];
    task.arguments = files ? @[@"--stdio",@"--control-files"] : rich ? @[@"--stdio",@"--control-rich"] : text ? @[@"--stdio",@"--control-text"] : control ? @[@"--stdio",@"--control"] : live ? @[@"--stdio",@"--screen"] : @[@"--stdio"];
    NSFileHandle *input = [[NSFileHandle alloc] initWithFileDescriptor:fd closeOnDealloc:YES];
    NSFileHandle *output = [[NSFileHandle alloc] initWithFileDescriptor:out closeOnDealloc:YES];
    task.standardInput = input; task.standardOutput = output;
    NSPipe *reports = [NSPipe pipe];
    task.standardError = reports;
    task.terminationHandler = ^(NSTask *ended) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (self.worker != ended) return;
            if (live) self.lastExit = [NSString stringWithFormat:@"%@-%d",ended.terminationReason==NSTaskTerminationReasonExit?@"exit":@"signal",ended.terminationStatus];
            [self stopAudio];
            self.stats=nil; self.worker = nil; self.activeDevice=nil; self.sharing = NO; self.textSharing=NO; self.fileSharing=NO;
            self.note = ended.terminationStatus == 8 ? @"Virtual display unavailable — check Video settings" : ended.terminationStatus == 4 ? @"Capture blocked — check permission and reopen" : ended.terminationStatus == 3 ? @"Video unavailable — check display" : nil;
            [self refresh];
        });
    };
    NSError *err = nil;
    if ([task launchAndReturnError:&err]) {
        self.audioApproved=trusted && [mode isEqual:@"device-sound"];
        self.worker = task; self.sharing = live; self.activeDevice=name; self.shareLabel=files?@" · Control + files":rich?@" · Control + rich clipboard":text?@" · Control + text":nil; self.textSharing=text; self.fileSharing=files; self.interactive=control; self.note = nil;
        __weak NSTask *weakTask = task;
        // Drain stderr off the UI thread. Only numeric samples enter the menu;
        // no framework diagnostics, screen contents or input go to status.
        int reportFD=dup(reports.fileHandleForReading.fileDescriptor);
        [reports.fileHandleForReading closeFile];
        if (reportFD>=0) dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0), ^{
            FILE *stream=fdopen(reportFD,"r");
            if (!stream) { close(reportFD); return; }
            char line[512];
            while (fgets(line,sizeof(line),stream)) { @autoreleasepool {
                double fps,kbps,ack;
                unsigned long long pending,skipped;
                int w,h,target,cap;
                if (sscanf(line,"GLIFF_STATS fps=%lf video_kbps=%lf ack_ms=%lf inflight=%llu overwritten=%llu width=%d height=%d target_kbps=%d cap_fps=%d",
                    &fps,&kbps,&ack,&pending,&skipped,&w,&h,&target,&cap)!=9) continue;
                NSString *value=[NSString stringWithFormat:@"fps=%.1f video_kbps=%.0f ack_ms=%.1f inflight=%llu overwritten=%llu width=%d height=%d target_kbps=%d cap_fps=%d",
                    fps,kbps,ack,pending,skipped,w,h,target,cap];
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (self.worker && self.worker==weakTask) {
                        self.stats=value;
                        self.performance.hidden=NO;
                        NSString *quality=cap==15?@"Congested":cap==30?@"Adapting":@"Full rate";
                        self.performance.title=[NSString stringWithFormat:@"%@ · %d×%d · %.1f/%d fps · %.2f Mbps · %.0f ms ACK",quality,w,h,fps,cap,kbps/1000,ack];
                    }
                });
            }}
            fclose(stream);
        });
        if (!live) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,60LL*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            if (weakTask && self.worker == weakTask) [self halt:nil];
        });
    } else self.note = @"Could not start video worker";
    [input closeFile]; [output closeFile]; [self refresh];
}
- (void)listen:(NSString *)mode {
    NSString *path = [self.dir stringByAppendingPathComponent:socketName(mode)];
    struct sockaddr_un sa = {0}; sa.sun_family = AF_UNIX; sa.sun_len = sizeof(sa);
    if (strlcpy(sa.sun_path,path.fileSystemRepresentation,sizeof(sa.sun_path)) >= sizeof(sa.sun_path)) exit(78);
    struct stat st;
    if (!lstat(sa.sun_path,&st) && S_ISSOCK(st.st_mode) && st.st_uid == getuid()) unlink(sa.sun_path);
    int fd = socket(AF_UNIX,SOCK_STREAM,0);
    if (fd<0 || fcntl(fd,F_SETFD,FD_CLOEXEC)<0 || fcntl(fd,F_SETFL,O_NONBLOCK)<0 || bind(fd,(struct sockaddr *)&sa,sizeof(sa)) || chmod(sa.sun_path,0600) || listen(fd,4)) exit(71);
    dispatch_source_t src = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ,fd,0,dispatch_get_main_queue());
    dispatch_source_set_event_handler(src, ^{
        int client = accept(fd,NULL,NULL);
        if (client >= 0) { fcntl(client,F_SETFL,0); [self acceptClient:client mode:mode]; }
    });
    [self.sources addObject:src]; dispatch_resume(src);
}
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    if ([NSBundle.mainBundle.bundlePath hasPrefix:@"/Volumes/"] || [NSBundle.mainBundle.bundlePath containsString:@"/AppTranslocation/"]) {
        NSAlert *alert=[NSAlert new]; alert.messageText=@"Move Gliff Mac to Applications";
        alert.informativeText=@"Drag Gliff Mac to Applications, then open it there to set up screen sharing.";
        [alert addButtonWithTitle:@"Quit"]; [alert runModal]; [NSApp terminate:nil]; return;
    }
    umask(077); signal(SIGPIPE,SIG_IGN);
    self.dir = [NSHomeDirectory() stringByAppendingPathComponent:@".gliff-mac"];
    const char *dir = self.dir.fileSystemRepresentation;
    struct stat st;
    if (mkdir(dir,0700) && errno != EEXIST) exit(73);
    if (lstat(dir,&st) || !S_ISDIR(st.st_mode) || st.st_uid != getuid() || (st.st_mode&077)) exit(77);
    int lock = open([self.dir stringByAppendingPathComponent:@"lock"].fileSystemRepresentation,O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if (lock<0 || flock(lock,LOCK_EX|LOCK_NB)) exit(75);
    self.sources = [NSMutableArray array];
    for (NSString *name in @[@"status",@"client",@"manager",@"pattern",@"screen",@"control",@"pair",@"pair-request",@"device-control",@"device-text",@"device-rich",@"device-files",@"device-audio",@"device-sound",@"device-check"]) [self listen:name];
    self.item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    [self buildMenu];
    NSString *once=[self.dir stringByAppendingPathComponent:@"enable-login-once"];
    if ([NSFileManager.defaultManager removeItemAtPath:once error:NULL] && (SMAppService.mainAppService.status==SMAppServiceStatusNotRegistered || SMAppService.mainAppService.status==SMAppServiceStatusNotFound)) {
        NSError *err=nil;
        if(![SMAppService.mainAppService registerAndReturnError:&err]) self.note=@"Check Open at Login in System Settings";
    }
    self.item.menu=self.root; [self refresh];
    if (!CGPreflightScreenCaptureAccess() || !self.bridgeReady) [self showSetup:nil];
}
- (void)applicationWillTerminate:(NSNotification *)n { [self halt:nil]; }
@end
int32_t gliffmac_menu(void) {
    @autoreleasepool {
        [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) GliffHost *host = [GliffHost new];
        NSApp.delegate = host; [NSApp run]; return 0;
    }
}
