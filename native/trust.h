// A same-UID Unix connection alone never confers control. Verify an OpenSSH
// signature on a fresh, mode-specific challenge using the enrolled public key.
#include <poll.h>
#include <CommonCrypto/CommonDigest.h>
static BOOL readExact(int fd, void *buf, size_t n) {
    double deadline=NSProcessInfo.processInfo.systemUptime+6;
    while(n) {
        struct pollfd p={fd,POLLIN,0};
        int ms=(int)((deadline-NSProcessInfo.processInfo.systemUptime)*1000);
        if (ms<=0 || poll(&p,1,ms)<=0) return NO;
        ssize_t got=read(fd,buf,n);
        if(got<0 && errno==EINTR) continue;
        if(got<=0) return NO;
        buf=(char *)buf+got; n-=got;
    }
    return YES;
}
static BOOL verifyDevice(int fd, NSString *mode, NSString *signers, NSString *principal, NSData * __strong *verifiedChallenge) {
    @autoreleasepool {
        struct timeval timeout={6,0};
        if(setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))) return NO;
        unsigned char random[32]; arc4random_buf(random,sizeof(random));
        NSMutableString *line=[NSMutableString stringWithFormat:@"GliffMac-v1 %@ ",mode];
        for(int i=0;i<32;i++) [line appendFormat:@"%02x",random[i]];
        [line appendString:@"\n"];
        NSData *challenge=[line dataUsingEncoding:NSUTF8StringEncoding];
        if(send(fd,challenge.bytes,challenge.length,0)!=(ssize_t)challenge.length) return NO;
        uint32_t length;
        if(!readExact(fd,&length,sizeof(length))) return NO;
        length=ntohl(length);
        if(!length || length>2048) return NO;
        NSMutableData *sig=[NSMutableData dataWithLength:length];
        if(!readExact(fd,sig.mutableBytes,length)) return NO;
        NSURL *tmp=[NSURL fileURLWithPath:[[signers stringByDeletingLastPathComponent] stringByAppendingPathComponent:NSUUID.UUID.UUIDString]];
        if(![sig writeToURL:tmp options:NSDataWritingWithoutOverwriting error:NULL]) return NO;
        NSTask *verify=[NSTask new];
        verify.executableURL=[NSURL fileURLWithPath:@"/usr/bin/ssh-keygen"];
        verify.arguments=@[@"-Y",@"verify",@"-q",@"-f",signers,@"-I",principal,@"-n",@"gliff-mac-v1",@"-s",tmp.path];
        NSPipe *pipe=[NSPipe pipe]; verify.standardInput=pipe;
        verify.standardOutput=NSFileHandle.fileHandleWithNullDevice;
        verify.standardError=NSFileHandle.fileHandleWithNullDevice;
        BOOL ok=[verify launchAndReturnError:NULL];
        if(ok) {
            ok=[pipe.fileHandleForWriting writeData:challenge error:NULL];
            [pipe.fileHandleForWriting closeFile]; [verify waitUntilExit];
            ok=ok && verify.terminationStatus==0;
        }
        [[NSFileManager defaultManager] removeItemAtURL:tmp error:NULL];
        if (ok && verifiedChallenge) *verifiedChallenge=challenge;
        return ok;
    }
}
