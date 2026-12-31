// clang -std=c23 -fobjc-arc -framework AppKit tests/clip-file.m -o /tmp/clip-file-test
#import <AppKit/AppKit.h>
static NSString *testRoot;
#define CLIP_FILE_TEST_ROOT testRoot
#import "../native/clip-file.h"
#include <assert.h>

// Simulate loss of ownership during staging, or a rejected write.
@interface FailedBoard : NSObject
@property NSInteger checks;
@property BOOL stale;
@end
@implementation FailedBoard
- (NSInteger)changeCount { return self.stale ? self.checks++ : 0; }
- (NSInteger)clearContents { assert(!self.stale); return 0; }
- (BOOL)writeObjects:(NSArray *)items { return NO; }
@end

static void offer(NSPasteboard *board,NSString *path) {
    [board clearContents];
    assert([board writeObjects:@[[NSURL fileURLWithPath:path isDirectory:NO]]]);
}
static NSUInteger slots(void) {
    NSArray *entries=[NSFileManager.defaultManager contentsOfDirectoryAtPath:testRoot error:nil];
    assert(entries);
    return entries.count;
}
int main(void) { @autoreleasepool {
    NSPasteboard *board=[NSPasteboard pasteboardWithName:NSUUID.UUID.UUIDString];
    NSFileManager *fm=NSFileManager.defaultManager;
    char resolved[PATH_MAX];
    assert(realpath(NSTemporaryDirectory().fileSystemRepresentation,resolved));
    NSString *base=[@(resolved) stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    assert(!mkdir(base.fileSystemRepresentation,0700));
    testRoot=[base stringByAppendingPathComponent:@"stage"];
    NSString *name=@"sample 🌊.txt", *path=[base stringByAppendingPathComponent:name], *received=nil;
    NSData *data=[@"generated" dataUsingEncoding:NSUTF8StringEncoding];
    assert([data writeToFile:path atomically:NO]);
    offer(board,path);
    NSData *snapshot=clipFileSnapshot(board,&received);
    assert([snapshot isEqual:data] && [received isEqual:name] && ![snapshot isKindOfClass:NSMutableData.class]);
    struct stat original,changed;
    assert(!lstat(path.fileSystemRepresentation,&original));
    changed=original;
    changed.st_mtimespec.tv_nsec^=1;
    assert(!clipFileSame(original,changed));
    changed=original;
    changed.st_ino++;
    assert(!clipFileSame(original,changed));
    NSString *link=[base stringByAppendingPathComponent:@"link.txt"];
    assert(!symlink(path.fileSystemRepresentation,link.fileSystemRepresentation));
    offer(board,link);
    assert(!clipFileSnapshot(board,&received) && !received);
    assert(!unlink(link.fileSystemRepresentation));
    assert(!linkat(AT_FDCWD,path.fileSystemRepresentation,AT_FDCWD,link.fileSystemRepresentation,0));
    assert(!clipFileSnapshot(board,NULL));
    assert(!unlink(link.fileSystemRepresentation));
    assert(!mkdir(link.fileSystemRepresentation,0700));
    assert(!clipFileSnapshot(board,NULL));
    offer(board,path);
    assert(!chmod(path.fileSystemRepresentation,0700) && !clipFileSnapshot(board,NULL));
    assert(!chmod(path.fileSystemRepresentation,0600));
    assert(!chflags(path.fileSystemRepresentation,UF_HIDDEN) && !clipFileSnapshot(board,NULL));
    assert(!chflags(path.fileSystemRepresentation,0));
    assert(!truncate(path.fileSystemRepresentation,0) && !clipFileSnapshot(board,NULL));
    assert([snapshot isEqual:data]);
    assert(!truncate(path.fileSystemRepresentation,clipFileLimit+1) && !clipFileSnapshot(board,NULL));
    assert(!truncate(path.fileSystemRepresentation,clipFileLimit) && clipFileSnapshot(board,NULL).length==clipFileLimit);
    [board clearContents];
    assert(([board writeObjects:@[[NSURL fileURLWithPath:path],[NSURL fileURLWithPath:link]]]));
    assert(!clipFileSnapshot(board,NULL));
    [board clearContents];
    assert([board setString:@"file://example.invalid/sample.txt" forType:NSPasteboardTypeFileURL]);
    assert(!clipFileSnapshot(board,NULL));
    NSInteger generation=board.changeCount;
    for (NSString *bad in @[@"",@".",@"..",@".hidden.txt",@"../a.txt",@"a\\b.txt",@"a:b.txt",@"a\nb.txt",@"x\u202E.txt",@"a.APP",@"a.command",@"a.dmg",@"a.sh",@"a.webloc"])
        assert(!clipFilePublish(board,generation,bad,data));
    assert(!clipFilePublish(board,generation,name,NSData.data));
    assert(!clipFilePublish(board,generation,name,[NSMutableData dataWithLength:clipFileLimit+1]));
    assert(!clipFilePublish(board,generation-1,name,data) && board.changeCount==generation);
    FailedBoard *failed=[FailedBoard new];
    failed.stale=YES;
    assert(!clipFilePublish((id)failed,0,name,data) && slots()==0 && failed.checks==2);
    failed.stale=NO;
    assert(!clipFilePublish((id)failed,0,name,data) && slots()==0);
    assert(clipFilePublish(board,generation,name,data));
    NSURL *url=[NSURL URLWithString:[board stringForType:NSPasteboardTypeFileURL]];
    assert([clipFileSnapshot(board,&received) isEqual:data] && [received isEqual:name]);
    struct stat s;
    assert(!lstat(url.fileSystemRepresentation,&s) && (s.st_mode&07777)==0600 && S_ISREG(s.st_mode));
    assert(!lstat(url.URLByDeletingLastPathComponent.fileSystemRepresentation,&s) && (s.st_mode&07777)==0700);
    char quarantine[256];
    assert(getxattr(url.fileSystemRepresentation,"com.apple.quarantine",quarantine,sizeof(quarantine),0,0)>5);
    assert(!memcmp(quarantine,"0083;",5));
    for (int i=1;i<clipFileSlots;i++) assert(clipFilePublish(board,board.changeCount,name,[NSData dataWithBytes:"X" length:1]));
    assert(slots()==clipFileSlots && [[NSData dataWithContentsOfURL:url] isEqual:data]);
    generation=board.changeCount;
    assert(!clipFilePublish(board,generation,name,data) && board.changeCount==generation);
    NSDate *old=[NSDate dateWithTimeIntervalSinceNow:-90000];
    for (NSURL *entry in @[url,url.URLByDeletingLastPathComponent])
        assert([fm setAttributes:@{NSFileModificationDate:old} ofItemAtPath:entry.path error:nil]);
    assert(clipFilePublish(board,generation,name,data) && slots()==clipFileSlots && ![fm fileExistsAtPath:url.path]);
    [board releaseGlobally];
    assert([fm removeItemAtPath:base error:nil]);
    puts("clip-file: PASS");
} }
