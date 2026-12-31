// Test helper: the name must be a test UUID. Never use the general pasteboard.
#import <AppKit/AppKit.h>
int main(int argc,char **argv) { @autoreleasepool {
    if (argc!=2) return 2;
    NSUUID *nonce=[[NSUUID alloc] initWithUUIDString:NSProcessInfo.processInfo.environment[@"GLIFF_TEST_UUID"]];
    if (!nonce) return 2;
    NSPasteboard *p=[NSPasteboard pasteboardWithName:[@"org.gliffmac.host.test." stringByAppendingString:nonce.UUIDString]];
    if (!strcmp(argv[1],"clear")) { [p releaseGlobally]; return 0; }
    if (!strcmp(argv[1],"check")) return [[p stringForType:NSPasteboardTypeString] isEqualToString:@"Linux → Mac 🌺"] ? 0 : 1;
    [p clearContents];
    if (!strcmp(argv[1],"sensitive")) [p setString:@"yes" forType:@"org.nspasteboard.ConcealedType"];
    return [p setString:@"Mac → Linux 🌊" forType:NSPasteboardTypeString] ? 0 : 1;
} }
