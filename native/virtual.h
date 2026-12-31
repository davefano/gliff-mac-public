// CGVirtualDisplay is not public SDK API. Resolve it only in a live, opted-in
// session. Missing classes, invalid modes or a mirrored output must fail closed.
// The display's entire lifetime is inside the per-session worker process.
@protocol GliffDescriptor
@property(copy) NSString *name;
@property uint32_t vendorID, productID, serialNum, maxPixelsWide, maxPixelsHigh;
@property CGSize sizeInMillimeters;
@property CGPoint redPrimary, greenPrimary, bluePrimary, whitePoint;
@property(strong) dispatch_queue_t queue;
@end
@protocol GliffSettings
@property uint32_t hiDPI;
@property(copy) NSArray *modes;
@end
@protocol GliffMode
- (instancetype)initWithWidth:(uint32_t)w height:(uint32_t)h refreshRate:(double)hz;
@end
@protocol GliffOutput <NSObject>
- (instancetype)initWithDescriptor:(id<GliffDescriptor>)descriptor;
- (BOOL)applySettings:(id<GliffSettings>)settings;
@property(readonly) CGDirectDisplayID displayID;
@end
static id<GliffOutput> virtualOutput;
static CGDirectDisplayID captureID;
static BOOL virtualUsable(void) {
    return captureID && CGDisplayIsOnline(captureID) && CGDisplayIsActive(captureID) &&
        !CGDisplayIsInMirrorSet(captureID) && !CGRectIsEmpty(CGDisplayBounds(captureID));
}
static BOOL setVirtualMode(unsigned w,unsigned h,unsigned scale) {
    @autoreleasepool { @try {
        id<GliffMode> mode=[(id<GliffMode>)[NSClassFromString(@"CGVirtualDisplayMode") alloc] initWithWidth:w/scale height:h/scale refreshRate:60.0];
        id<GliffSettings> settings=[NSClassFromString(@"CGVirtualDisplaySettings") new];
        if (!settings || !mode) return NO;
        settings.hiDPI=scale==2; settings.modes=@[mode];
        if (![virtualOutput applySettings:settings]) return NO;
        for (int i=0;i<80;i++) {
            CGDisplayModeRef m=CGDisplayCopyDisplayMode(captureID);
            if (m) {
                BOOL match=CGDisplayModeGetPixelWidth(m)==w && CGDisplayModeGetPixelHeight(m)==h &&
                    CGDisplayModeGetWidth(m)==w/scale && CGDisplayModeGetHeight(m)==h/scale;
                CGDisplayModeRelease(m);
                if (match && virtualUsable()) return YES;
            }
            usleep(20000);
        }
    } @catch (NSException *exception) { return NO; } }
    return NO;
}
static BOOL createVirtual(unsigned w,unsigned h,unsigned scale) {
    @autoreleasepool { @try {
        id<GliffDescriptor> d=[NSClassFromString(@"CGVirtualDisplayDescriptor") new];
        if (!d) return NO;
        d.name=@"Gliff Mac"; d.vendorID=0x474c; d.productID=0x4946; d.serialNum=1;
        d.maxPixelsWide=2560; d.maxPixelsHigh=1600;
        d.sizeInMillimeters=CGSizeMake(w*25.4/(110*scale),h*25.4/(110*scale));
        d.redPrimary=CGPointMake(.64,.33); d.greenPrimary=CGPointMake(.30,.60);
        d.bluePrimary=CGPointMake(.15,.06); d.whitePoint=CGPointMake(.3127,.3290);
        d.queue=dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0);
        virtualOutput=[(id<GliffOutput>)[NSClassFromString(@"CGVirtualDisplay") alloc] initWithDescriptor:d];
        captureID=virtualOutput.displayID;
        return captureID && [virtualOutput respondsToSelector:@selector(applySettings:)] && setVirtualMode(w,h,scale);
    } @catch (NSException *exception) { return NO; } }
}
// The decoder limits in Hello are ceilings, not the physical monitor's size.
// Keep the video even-sized and at most 2560x1600. Preserve a usable desktop
// for tiny windows rather than forcing macOS into an unusable display mode.
static unsigned limitW,limitH;
static unsigned virtualScale(unsigned w,unsigned h) { return w>=2048 && h>=1280 ? 2 : 1; }
static uint32_t virtualSize(unsigned w,unsigned h) {
    unsigned x=MIN(w,limitW)&~1u,y=MIN(h,limitH)&~1u;
    if (x<960 || y<540) return 0;
    return (x<<16)|y;
}
static CGPoint displayPoint(CGRect r,double x,double y,unsigned canvasWidth,unsigned canvasHeight) {
    return CGPointMake(r.origin.x+fmin(r.size.width-1,fmax(0,x*r.size.width/canvasWidth)),
                       r.origin.y+fmin(r.size.height-1,fmax(0,y*r.size.height/canvasHeight)));
}
