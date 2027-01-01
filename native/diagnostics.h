// Read only the host's fixed status socket. Never invoke AppKit, start a
// worker, prompt for TCC, or open a clipboard in an agent subprocess.
static NSDictionary *hostSnapshot(NSString *dir) {
    struct sockaddr_un addr={0}; addr.sun_family=AF_UNIX; addr.sun_len=sizeof(addr);
    NSString *path=[dir stringByAppendingPathComponent:@"status"];
    struct stat st;
    if (lstat(dir.fileSystemRepresentation,&st) || !S_ISDIR(st.st_mode) || st.st_uid!=getuid() || (st.st_mode&077) ||
        strlcpy(addr.sun_path,path.fileSystemRepresentation,sizeof(addr.sun_path))>=sizeof(addr.sun_path) ||
        lstat(addr.sun_path,&st) || !S_ISSOCK(st.st_mode) || st.st_uid!=getuid()) return nil;
    int fd=socket(AF_UNIX,SOCK_STREAM,0); if (fd<0) return nil;
    uid_t uid; gid_t gid;
    if (fcntl(fd,F_SETFL,O_NONBLOCK)<0 || connect(fd,(struct sockaddr *)&addr,sizeof(addr)) || getpeereid(fd,&uid,&gid) || uid!=getuid()) { close(fd); return nil; }
    char buf[2048]; size_t len=0;
    double end=NSProcessInfo.processInfo.systemUptime+2;
    while (len<sizeof(buf)) {
        struct pollfd p={fd,POLLIN,0}; int wait=(int)((end-NSProcessInfo.processInfo.systemUptime)*1000);
        if (wait<=0 || poll(&p,1,wait)<=0) break;
        ssize_t got=read(fd,buf+len,sizeof(buf)-len); if (got<=0) break;
        len+=got; if (buf[len-1]=='\n') break;
    }
    close(fd); if (!len || buf[len-1]!='\n') return nil;
    NSString *line=[[NSString alloc] initWithBytes:buf length:len-1 encoding:NSASCIIStringEncoding];
    NSMutableDictionary *fields=[NSMutableDictionary dictionary];
    for (NSString *part in [line componentsSeparatedByString:@" "]) {
        NSArray *kv=[part componentsSeparatedByString:@"="]; if (kv.count==2) fields[kv[0]]=kv[1];
    }
    return fields[@"session"] && fields[@"screen"] && fields[@"accessibility"] ? fields : nil;
}
static NSDictionary *diagnosticReport(uint32_t kind, NSString *home) {
    NSString *dir=[home stringByAppendingPathComponent:@".gliff-mac"];
    NSDictionary *s=hostSnapshot(dir);
    NSString *version=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"] ?: @"unknown";
    NSMutableDictionary *out=[@{@"version":version,@"running":(s ? @YES : @NO)} mutableCopy];
    if (!s) out[@"next_step"]=@"Open Gliff Mac in the logged-in Mac account, then retry.";
    if (kind==1 || kind==2 || kind==5) {
        out[@"screen"]=s[@"screen"] ?: @"unknown";
        out[@"accessibility"]=s[@"accessibility"] ?: @"unknown";
    }
    if (s && (kind==1 || kind==5)) {
        out[@"session"]=s[@"session"];
        out[@"armed"]=@([s[@"armed"] boolValue]);
        out[@"pairing"]=s[@"pairing"] ? @([s[@"pairing"] boolValue]) : NSNull.null;
        out[@"virtual_requested"]=s[@"virtual_requested"] ? @([s[@"virtual_requested"] boolValue]) : NSNull.null;
        out[@"clipboard_enabled"]=@([s[@"text"] boolValue] || [s[@"files"] boolValue]);
        out[@"audio_enabled"]=s[@"audio"] ? @([s[@"audio"] boolValue]) : NSNull.null;
        out[@"login_enabled"]=([s[@"login"] integerValue]==1 ? @YES : @NO);
        out[@"host_version"]=s[@"version"] ?: @"unknown";
    }
    if (kind==3) {
        NSMutableArray *devices=[NSMutableArray array];
        if (s) {
            for (NSString *name in pairedNames(dir)) [devices addObject:@{@"name":name,@"paused":s[@"devices_paused"]?@([s[@"devices_paused"] boolValue]):NSNull.null}];
        }
        out[@"devices"]=s ? devices : NSNull.null;
    }
    if (kind==4 || kind==1) {
        NSMutableDictionary *stats=[NSMutableDictionary dictionary];
        for (NSString *k in @[@"fps",@"video_kbps",@"ack_ms",@"inflight",@"overwritten",@"width",@"height",@"target_kbps",@"cap_fps"]) {
            if (s[k] && isfinite([s[k] doubleValue])) stats[k]=@([s[k] doubleValue]);
        }
        out[@"performance"]=stats.count?stats:NSNull.null;
    }
    if (kind==5) {
        NSString *file=[home stringByAppendingPathComponent:@".local/bin/gliff-mac"];
        NSString *source=[NSBundle.mainBundle pathForResource:@"gliff-mac" ofType:nil];
        NSFileManager *fm=NSFileManager.defaultManager;
        struct stat st;
        BOOL match=source && !lstat(file.fileSystemRepresentation,&st) && S_ISREG(st.st_mode) && st.st_uid==getuid() && [fm isExecutableFileAtPath:file] && [fm contentsEqualAtPath:file andPath:source];
        out[@"helper_current"]=@(match);
        NSMutableArray *steps=[NSMutableArray array];
        if (!s) [steps addObject:out[@"next_step"]];
        if (s && ![s[@"version"] isEqual:version]) [steps addObject:@"Check the running host version. Reopen the installed app when idle."];
        if (!match) [steps addObject:@"Check SSH Helper in Setup & Permissions. Preserve any custom helper."];
        if (s && ![s[@"screen"] isEqual:@"granted"]) [steps addObject:@"Grant Screen Recording in System Settings, then reopen if requested."];
        if (s && ![s[@"accessibility"] isEqual:@"granted"]) [steps addObject:@"Grant Accessibility for remote keyboard and mouse control."];
        out[@"steps"]=steps; out[@"ready_for_control"]=(steps.count==0 ? @YES : @NO);
        out[@"next_step"]=steps.firstObject ?: @"Check trust from the Linux client with gliff-mac check HOST.";
    }
    return out;
}
uint32_t gliffmac_report(uint32_t kind,uint8_t *buffer,size_t size) {
    @autoreleasepool {
        NSDictionary *result=diagnosticReport(kind,NSHomeDirectory());
        NSData *json=[NSJSONSerialization dataWithJSONObject:result options:NSJSONWritingSortedKeys error:NULL];
        if (!json.length || json.length>size) return 0;
        memcpy(buffer,json.bytes,json.length); return (uint32_t)json.length;
    }
}
