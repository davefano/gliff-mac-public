// clang -std=c23 -fobjc-arc tests/agents.m -framework AppKit -o .build/agents-test && .build/agents-test
#import <AppKit/AppKit.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
@interface GliffHost : NSObject @end
@implementation GliffHost
#include "../native/agents.h"
@end
int main(void) { @autoreleasepool {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSString *tmp=[@"/private/tmp" stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    assert([fm createDirectoryAtPath:tmp withIntermediateDirectories:NO attributes:nil error:nil]);
    NSString *resources=fm.currentDirectoryPath;
    assert(gliffAgents().count==5);
    for (NSArray *row in gliffAgents()) {
        NSString *target=row[2];
        assert([gliffSkillStatus(tmp,resources,target,NO) isEqual:@"Not installed"]);
        assert(![fm fileExistsAtPath:[tmp stringByAppendingPathComponent:target]]);
        assert([gliffSkillStatus(tmp,resources,target,YES) isEqual:@"Installed"]);
        assert([gliffSkillStatus(tmp,resources,target,NO) isEqual:@"Installed"]);
    }
    NSString *target=@".claude/skills";
    NSString *file=[tmp stringByAppendingPathComponent:@".claude/skills/gliff-mac/SKILL.md"];
    NSString *other=[tmp stringByAppendingPathComponent:@".claude/skills/gliff-mac-fleet/SKILL.md"];
    assert([fm removeItemAtPath:other error:nil]);
    assert([gliffSkillStatus(tmp,resources,target,NO) isEqual:@"Partial"]);
    assert([gliffSkillStatus(tmp,resources,target,YES) isEqual:@"Installed"]);
    assert([@"edited" writeToFile:file atomically:YES encoding:NSUTF8StringEncoding error:nil]);
    assert([gliffSkillStatus(tmp,resources,target,YES) isEqual:@"Review existing files"]);
    int dir=gliffSkillDir(tmp,@".claude/skills/gliff-mac",NO); assert(dir>=0);
    assert(!gliffSkillPublish(dir,[NSData dataWithContentsOfFile:other])); close(dir);
    assert([[NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:nil] isEqual:@"edited"]);
    assert([fm removeItemAtPath:file error:nil]);
    assert(!symlink(other.fileSystemRepresentation,file.fileSystemRepresentation));
    assert([gliffSkillStatus(tmp,resources,target,YES) isEqual:@"Review existing files"]);
    NSString *link=[tmp stringByAppendingPathComponent:@"link"];
    assert(!symlink(tmp.fileSystemRepresentation,link.fileSystemRepresentation));
    assert([gliffSkillStatus(tmp,resources,@"link/escape",YES) isEqual:@"Review existing files"]);
    assert(![fm fileExistsAtPath:[tmp stringByAppendingPathComponent:@"escape"]]);
    assert([gliffSkillStatus(tmp,link,@"missing",YES) isEqual:@"Bundle unavailable"]);
    NSDictionary *json=[NSJSONSerialization JSONObjectWithData:[gliffMCPJSON() dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    NSDictionary *server=json[@"mcpServers"][@"gliff-mac"];
    assert([server[@"command"] isEqual:NSBundle.mainBundle.executablePath]);
    assert([server[@"args"] isEqual:@[@"mcp"]]);
    assert([fm removeItemAtPath:tmp error:nil]);
    puts("Agent skills and MCP JSON passed");
} }
