// Included inside GliffHost. Detection is a directory hint, not a CLI probe.
static NSArray *gliffAgents(void) {
    // Codex discovers user skills in the shared Agent Skills directory.
    return @[@[@"Claude Code", @".claude", @".claude/skills"],
             @[@"Codex", @".codex", @".agents/skills"],
             @[@"OpenCode", @".config/opencode", @".config/opencode/skills"],
             @[@"Pi", @".pi/agent", @".pi/agent/skills"],
             @[@"OpenClaw", @".openclaw", @".openclaw/skills"]];
}

// All relative paths are constants above or bundled skill names. Pin each
// directory before creating children, including when another installer races us.
static int gliffSkillDir(NSString *root, NSString *relative, BOOL create) {
    const int flags=O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW_ANY;
    int dir=open(root.fileSystemRepresentation,flags);
    if (dir<0) return -1;
    for (NSString *part in relative.pathComponents) {
        const char *name=part.fileSystemRepresentation;
        int child=openat(dir,name,flags);
        if (child<0 && errno==ENOENT && create && (mkdirat(dir,name,0700)==0 || errno==EEXIST))
            child=openat(dir,name,flags);
        int err=errno; close(dir); errno=err;
        if (child<0) return -1;
        dir=child;
    }
    return dir;
}

static NSData *gliffSkillRead(int dir) {
    int fd=openat(dir,"SKILL.md",O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return nil;
    struct stat st;
    NSMutableData *data=nil;
    if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>0 && st.st_size<=256*1024) {
        data=[NSMutableData dataWithLength:st.st_size];
        if (read(fd,data.mutableBytes,data.length)!=st.st_size) data=nil;
    }
    close(fd); errno=EINVAL; // Empty, unreadable or special files are never missing.
    return data;
}

static BOOL gliffSkillPublish(int dir, NSData *data) {
    NSString *stage=[@".gliff-" stringByAppendingString:NSUUID.UUID.UUIDString];
    const char *name=stage.fileSystemRepresentation;
    int fd=openat(dir,name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if (fd<0) return NO;
    BOOL ok=write(fd,data.bytes,data.length)==(ssize_t)data.length;
    if (close(fd)!=0) ok=NO;
    if (ok && !renameatx_np(dir,name,dir,"SKILL.md",RENAME_EXCL)) return YES;
    unlinkat(dir,name,0);
    return NO;
}

static NSString *gliffSkillStatus(NSString *home, NSString *resources, NSString *target, BOOL install) {
    NSMutableDictionary *missing=[NSMutableDictionary dictionary];
    for (NSString *name in @[@"gliff-mac",@"gliff-mac-troubleshoot",@"gliff-mac-fleet"]) {
        int source=gliffSkillDir(resources,[@"skills" stringByAppendingPathComponent:name],NO);
        if (source<0) return @"Bundle unavailable";
        NSData *data=gliffSkillRead(source); close(source);
        if (!data) return @"Bundle unavailable";
        NSString *path=[target stringByAppendingPathComponent:name];
        int dir=gliffSkillDir(home,path,NO);
        NSData *old=dir<0 ? nil : gliffSkillRead(dir);
        int err=errno;
        if (dir>=0) close(dir);
        if (old && [old isEqual:data]) continue;
        if (old || err!=ENOENT) return @"Review existing files";
        missing[path]=data;
    }
    if (!install && missing.count) return missing.count==3 ? @"Not installed" : @"Partial";
    for (NSString *path in missing) {
        int dir=gliffSkillDir(home,path,YES);
        if (dir<0) return @"Install failed";
        BOOL ok=gliffSkillPublish(dir,missing[path]); close(dir);
        if (!ok) return @"Install failed";
    }
    return @"Installed";
}

static NSString *gliffMCPJSON(void) {
    NSString *exe=NSBundle.mainBundle.executablePath;
    if (!exe.isAbsolutePath) return nil;
    NSDictionary *config=@{@"mcpServers":@{@"gliff-mac":@{@"command":exe,@"args":@[@"mcp"]}}};
    NSData *data=[NSJSONSerialization dataWithJSONObject:config options:NSJSONWritingPrettyPrinted|NSJSONWritingWithoutEscapingSlashes error:nil];
    return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
}
- (void)copyGliffMCP:(NSButton *)button {
    NSString *json=gliffMCPJSON();
    if (!json) { NSBeep(); return; }
    NSPasteboard *board=NSPasteboard.generalPasteboard;
    [board clearContents];
    button.title=[board setString:json forType:NSPasteboardTypeString] ? @"Copied" : @"Copy failed";
}
- (void)installGliffSkills:(NSButton *)button {
    NSString *path=gliffAgents()[button.tag][2];
    NSString *result=gliffSkillStatus(NSHomeDirectory(),NSBundle.mainBundle.resourcePath,path,YES);
    NSWindow *window=button.window;
    [self showAgents:nil];
    if (![result isEqual:@"Installed"]) {
        NSAlert *alert=[NSAlert new]; alert.messageText=result;
        alert.informativeText=[NSString stringWithFormat:@"Check permissions, links and local edits in ~/%@. Existing files were not replaced.",path];
        [alert beginSheetModalForWindow:window completionHandler:nil];
    }
}
- (void)showAgents:(id)sender {
    static NSWindow *window;
    if (!window) {
        window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,620,464) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        window.releasedWhenClosed=NO; window.title=@"Agent Integrations"; [window center];
    }
    NSView *view=[[NSView alloc] initWithFrame:window.contentView.bounds]; window.contentView=view;
    void (^label)(NSString *,CGFloat,CGFloat,CGFloat,BOOL)=^(NSString *text,CGFloat x,CGFloat y,CGFloat w,BOOL bold){
        NSTextField *field=[NSTextField labelWithString:text]; field.frame=NSMakeRect(x,y,w,19);
        if (bold) field.font=[NSFont boldSystemFontOfSize:13];
        else { field.textColor=NSColor.secondaryLabelColor; field.font=[NSFont systemFontOfSize:12]; }
        [view addSubview:field];
    };
    label(@"Gliff Mac skills · Setup, troubleshooting and fleet checks",24,428,572,YES);
    label(@"Install adds only missing guides. Detection uses default profile folders, not running processes.",24,405,580,NO);
    label(@"Codex uses a shared skills folder. Other agents may discover these guides too.",24,387,572,NO);
    NSInteger index=0;
    for (NSArray *agent in gliffAgents()) {
        CGFloat y=330-56*index;
        NSBox *line=[NSBox new]; line.boxType=NSBoxSeparator; line.frame=NSMakeRect(24,y+48,572,1); [view addSubview:line];
        int profile=gliffSkillDir(NSHomeDirectory(),agent[1],NO);
        label(agent[0],24,y+21,120,YES);
        label(profile>=0 ? @"Profile found" : @"Not detected",150,y+21,140,NO);
        if (profile>=0) close(profile);
        label([@"~/" stringByAppendingString:agent[2]],24,y+1,282,NO);
        NSString *status=gliffSkillStatus(NSHomeDirectory(),NSBundle.mainBundle.resourcePath,agent[2],NO);
        label(status,306,y+11,166,NO);
        NSButton *button=[NSButton buttonWithTitle:@"Install Skills" target:self action:@selector(installGliffSkills:)];
        button.tag=index++; button.frame=NSMakeRect(472,y+6,128,32);
        button.enabled=[status isEqual:@"Not installed"] || [status isEqual:@"Partial"];
        button.toolTip=[NSString stringWithFormat:@"Install three guides for %@ without replacing files or following links.",agent[0]];
        [view addSubview:button];
    }
    label(@"Local MCP server",24,65,380,YES);
    label(@"Copy a stdio example for manual review. No agent settings are changed.",24,43,425,NO);
    label(@"Restart your agent after installing skills. Mac approvals still apply.",24,23,425,NO);
    NSButton *copy=[NSButton buttonWithTitle:@"Copy MCP JSON" target:self action:@selector(copyGliffMCP:)];
    copy.frame=NSMakeRect(450,33,150,32); [view addSubview:copy];
    [NSApp activate]; [window makeKeyAndOrderFront:nil];
}
