// Only generated fixtures on a disposable test board.
#import <AppKit/AppKit.h>
int main(int argc,char **argv) { @autoreleasepool {
    if (argc!=4) return 2;
    NSUUID *nonce=[[NSUUID alloc] initWithUUIDString:@(argv[1])]; if (!nonce) return 3;
    NSPasteboard *p=[NSPasteboard pasteboardWithName:[@"org.gliffmac.host.test." stringByAppendingString:nonce.UUIDString]];
    NSString *op=@(argv[2]); NSString *path=@(argv[3]);
    if ([op isEqual:@"clear"]) { [p releaseGlobally]; return 0; }
    if ([op isEqual:@"file-read"]) {
        NSURL *url=[NSURL URLFromPasteboard:p];
        if (!url.isFileURL || ![url.lastPathComponent isEqual:@"sample.bin"] || ![[NSData dataWithContentsOfURL:url] isEqual:[NSData dataWithContentsOfFile:path]]) return 1;
        puts(url.fileSystemRepresentation); return 0;
    }
    if ([op isEqual:@"file"]) { [p clearContents]; return [p writeObjects:@[[NSURL fileURLWithPath:path]]] ? 0 : 1; }
    NSString *type=[op hasPrefix:@"png"]?NSPasteboardTypePNG:NSPasteboardTypeHTML;
    if ([op hasSuffix:@"-read"]) {
        NSData *bytes=[p dataForType:type]; if (!bytes.length) return 1;
        fwrite(bytes.bytes,1,bytes.length,stdout); return 0;
    }
    [p clearContents]; return [p setData:[NSData dataWithContentsOfFile:path] forType:type]?0:1;
} }
