// All protocol strings are bounded ASCII. Only a verified public key survives
// the exchange, and only after an independent Mac-side confirmation.
static BOOL deviceName(NSString *s) {
    return s.length && s.length<=48 && [s rangeOfString:@"^[a-z0-9][a-z0-9-]{0,47}$" options:NSRegularExpressionSearch].length==s.length;
}
static NSString *devicePath(NSString *dir, NSString *name) {
    return [dir stringByAppendingPathComponent:[@"device-" stringByAppendingString:name]];
}
static NSString *deviceFingerprint(NSString *path) {
    NSTask *task=[NSTask new]; task.executableURL=[NSURL fileURLWithPath:@"/usr/bin/ssh-keygen"];
    task.arguments=@[@"-l",@"-E",@"sha256",@"-f",path];
    NSPipe *pipe=[NSPipe pipe]; task.standardOutput=pipe; task.standardError=NSFileHandle.fileHandleWithNullDevice;
    if (![task launchAndReturnError:NULL]) return nil;
    NSData *data=[pipe.fileHandleForReading readDataToEndOfFile]; [task waitUntilExit];
    NSString *line=[[NSString alloc] initWithData:data encoding:NSASCIIStringEncoding];
    NSArray *parts=[line componentsSeparatedByString:@" "];
    if (task.terminationStatus || parts.count<3 || ![parts[1] hasPrefix:@"SHA256:"] || ![line containsString:@"(ED25519)"]) return nil;
    return parts[1];
}
static NSDictionary *deviceProof(int fd, NSString *mode, NSString *dir) {
    BOOL requestPair=[mode isEqual:@"pair-request"];
    BOOL pair=requestPair || [mode isEqual:@"pair"];
    char line[160]; size_t len=0;
    double end=NSProcessInfo.processInfo.systemUptime+6;
    for (;;) {
        int ms=(int)((end-NSProcessInfo.processInfo.systemUptime)*1000);
        struct pollfd p={fd,POLLIN,0};
        if (len>=sizeof(line) || ms<=0 || poll(&p,1,ms)<=0 || read(fd,line+len,1)!=1) return nil;
        if (line[len]=='\n') break;
        if (line[len]<32 || line[len]>126) return nil;
        len++;
    }
    NSString *request=[[NSString alloc] initWithBytes:line length:len encoding:NSASCIIStringEncoding];
    NSArray *parts=[request componentsSeparatedByString:@" "];
    if (parts.count!=(pair?2:1) || !deviceName(parts[0])) return nil;
    NSString *name=parts[0], *path=devicePath(dir,name);
    if (!pair) {
        if (![NSFileManager.defaultManager fileExistsAtPath:path] || !verifyDevice(fd,mode,path,name,NULL)) return nil;
        return @{@"name":name};
    }
    NSString *key=parts[1];
    NSData *raw=[[NSData alloc] initWithBase64EncodedString:key options:0];
    if (raw.length!=51 || ![[raw base64EncodedStringWithOptions:0] isEqual:key]) return nil;
    NSString *tmp=[dir stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSData *pub=[[NSString stringWithFormat:@"ssh-ed25519 %@\n",key] dataUsingEncoding:NSASCIIStringEncoding];
    if (![pub writeToFile:tmp options:NSDataWritingWithoutOverwriting error:NULL]) return nil;
    NSString *fp=deviceFingerprint(tmp);
    [NSFileManager.defaultManager removeItemAtPath:tmp error:NULL];
    if (!fp) return nil;
    NSData *record=[[NSString stringWithFormat:@"%@ ssh-ed25519 %@\n",name,key] dataUsingEncoding:NSASCIIStringEncoding];
    if (![record writeToFile:tmp options:NSDataWritingWithoutOverwriting error:NULL]) return nil;
    NSData *challenge=nil;
    BOOL valid=verifyDevice(fd,mode,tmp,name,&challenge);
    [NSFileManager.defaultManager removeItemAtPath:tmp error:NULL];
    if (!valid) return nil;
    NSMutableDictionary *proof=[@{@"name":name,@"fingerprint":fp,@"record":record} mutableCopy];
    if (requestPair) {
        // Display only. Authentication always requires the full OpenSSH proof.
        NSMutableData *transcript=[challenge mutableCopy]; [transcript appendData:record];
        unsigned char digest[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(transcript.bytes,(CC_LONG)transcript.length,digest);
        uint32_t prefix; memcpy(&prefix,digest,sizeof(prefix));
        unsigned code=ntohl(prefix)%1000000;
        proof[@"code"]=[NSString stringWithFormat:@"%03u %03u",code/1000,code%1000];
    }
    return proof;
}
// Preserve existing signer records even when the device name equals a mode.
static NSString *socketName(NSString *mode) {
    return [mode hasPrefix:@"device-"] ? [@"socket-" stringByAppendingString:mode] : mode;
}
static NSArray<NSString *> *pairedNames(NSString *dir) {
    NSMutableArray *names=[NSMutableArray array];
    NSArray *files=[NSFileManager.defaultManager contentsOfDirectoryAtPath:dir error:NULL];
    for (NSString *file in files) {
        if (![file hasPrefix:@"device-"]) continue;
        NSString *name=[file substringFromIndex:7]; struct stat st;
        if (deviceName(name) && !lstat(devicePath(dir,name).fileSystemRepresentation,&st) && S_ISREG(st.st_mode) && st.st_uid==getuid()) [names addObject:name];
    }
    return [names sortedArrayUsingSelector:@selector(compare:)];
}
