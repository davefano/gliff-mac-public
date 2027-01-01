// Isolated socketpair host. No GUI, real host listeners or worker launch.
#include "../native/mac.m"
@interface ActiveFixture: NSTask @end
@implementation ActiveFixture
- (BOOL)isRunning { return YES; }
@end
@interface PairFixture: GliffHost
@property BOOL approve;
@end
@implementation PairFixture
- (void)refresh {}
- (BOOL)devicesPaused { return getenv("TEST_PAUSED")!=NULL; }
- (BOOL)requestsEnabled { return getenv("TEST_ENABLED")!=NULL; }
- (BOOL)confirmDevice:(NSDictionary *)proof fd:(int)fd until:(double)deadline {
    if (proof[@"code"]) fprintf(stderr,"%s\n",[proof[@"code"] UTF8String]);
    if (getenv("TEST_DISABLE")) unsetenv("TEST_ENABLED");
    assert([proof[@"fingerprint"] hasPrefix:@"SHA256:"]);
    if (getenv("TEST_EXPIRE")) self.pairUntil=0;
    if (getenv("TEST_CANCEL")) self.generation++;
    return self.approve;
}
- (BOOL)allowExtra:(NSString *)mode device:(NSString *)name fd:(int)fd {
    if (getenv("TEST_CHANGED")) self.generation++;
    return getenv("TEST_ALLOW_ONCE")!=NULL;
}
- (void)startAudio:(int)fd { dprintf(fd,"audio-approved\n"); close(fd); }
- (void)startClient:(int)fd mode:(NSString *)mode device:(NSString *)name {
    dprintf(fd,"%s\n",mode.UTF8String); close(fd);
}
@end
int main(int argc,char **argv) { @autoreleasepool {
    assert(argc==3); signal(SIGPIPE,SIG_IGN); alarm(15); umask(077);
    PairFixture *h=[PairFixture new]; h.dir=[NSString stringWithUTF8String:argv[1]];
    if (getenv("TEST_VIEWER")) {
        h.audioApproved=getenv("TEST_SOUND")!=NULL; h.worker=[ActiveFixture new]; h.sharing=YES; h.interactive=YES;
        h.activeDevice=@(getenv("TEST_VIEWER"));
    }
    if (getenv("TEST_LIMIT")) h.nextRequest=NSProcessInfo.processInfo.systemUptime+10;
    if (getenv("TEST_ARMED")) h.until=NSProcessInfo.processInfo.systemUptime+10;
    h.approve=getenv("TEST_REJECT")==NULL;
    if (!getenv("TEST_CLOSED")) h.pairUntil=NSProcessInfo.processInfo.systemUptime+10;
    [h handleDevice:0 mode:[NSString stringWithUTF8String:argv[2]]];
    if (!h.verifying) return 0;
    dispatch_main();
} }
