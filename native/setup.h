// Included inside GliffHost. Setup does not arm a viewer or enable Remote Login.
- (NSString *)bridgePath { return [NSHomeDirectory() stringByAppendingPathComponent:@".local/bin/gliff-mac"]; }
- (NSString *)bridgeSource { return [NSBundle.mainBundle pathForResource:@"gliff-mac" ofType:nil]; }
- (BOOL)setupBridgeOccupied {
    // Unlike fileExistsAtPath:, this also sees a dangling symbolic link.
    return [NSFileManager.defaultManager attributesOfItemAtPath:self.bridgePath error:NULL] != nil;
}
- (BOOL)bridgeReady {
    NSFileManager *fm=NSFileManager.defaultManager;
    return self.bridgeSource && [[fm attributesOfItemAtPath:self.bridgePath error:NULL].fileType isEqual:NSFileTypeRegular] && [fm isExecutableFileAtPath:self.bridgePath] && [fm contentsEqualAtPath:self.bridgeSource andPath:self.bridgePath];
}
- (void)installBridge:(id)sender {
    NSFileManager *fm=NSFileManager.defaultManager;
    if (self.setupBridgeOccupied || !self.bridgeSource) { [self refresh]; return; }
    NSString *folder=self.bridgePath.stringByDeletingLastPathComponent;
    NSError *error=nil;
    // copyItem refuses an existing destination, including a broken symlink.
    if (![fm createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions:@0700} error:&error] ||
        ![fm copyItemAtPath:self.bridgeSource toPath:self.bridgePath error:&error]) {
        if (error) [[NSAlert alertWithError:error] runModal];
    }
    [self refresh];
}
// No registration or write on first run: a missing bool defaults to NO.
- (NSUserDefaults *)setupDefaults { return NSUserDefaults.standardUserDefaults; }
- (void)changeSetupRemoteAccess:(NSButton *)sender {
    [self.setupDefaults setBool:sender.state==NSControlStateValueOn forKey:@"AllowPairRequests"];
    [self refresh];
}
- (void)renderSetupScreen:(BOOL)screen input:(BOOL)input login:(SMAppServiceStatus)login {
    BOOL bridge=self.bridgeReady, conflict=!bridge && self.setupBridgeOccupied;
    self.screenButton.enabled=!screen; self.screenButton.title=screen?@"Allowed":@"Allow…";
    self.inputButton.enabled=!input; self.inputButton.title=input?@"Allowed":@"Allow…";
    self.bridgeButton.enabled=!bridge && !conflict && self.bridgeSource!=nil;
    self.bridgeButton.title=bridge?@"Installed":conflict?@"Check file":self.bridgeSource?@"Install":@"Missing";
    NSButton *startup=[self.setup.contentView viewWithTag:901];
    BOOL pending=login==SMAppServiceStatusRequiresApproval;
    startup.enabled=!pending;
    startup.title=pending?@"Pending":login==SMAppServiceStatusEnabled?@"Turn Off":@"Turn On";
    NSButton *remote=[self.setup.contentView viewWithTag:902];
    NSButton *installer=[self.setup.contentView viewWithTag:903]; installer.enabled=bridge;
    remote.state=[self.setupDefaults boolForKey:@"AllowPairRequests"] ? NSControlStateValueOn : NSControlStateValueOff;
    self.hint.stringValue=conflict ? @"Review and move the existing ~/.local/bin/gliff-mac before installing. Gliff won’t overwrite it." :
        !self.bridgeSource ? @"The SSH helper is missing from this app. Reinstall Gliff Mac from a trusted copy." :
        !screen ? @"In System Settings → Privacy & Security, allow Gliff Mac to record the screen. Quit and reopen Gliff Mac if asked." :
        !bridge ? @"Install the SSH helper for this account. Gliff won’t change SSH keys or enable Remote Login." :
        pending ? @"To finish Open at Login, approve Gliff Mac in System Settings → General → Login Items & Extensions." :
        remote.state==NSControlStateValueOn ? @"After checking SSH, request pairing from the viewer. Keep Gliff Mac running to see the request." :
        @"After checking SSH, choose Pair New Device in the menu bar to start a one-time invitation.";
}
- (void)syncSetup {
    if (!self.setup) return;
    [self renderSetupScreen:CGPreflightScreenCaptureAccess() input:AXIsProcessTrusted() login:SMAppService.mainAppService.status];
}
- (NSButton *)setupRow:(CGFloat)y symbol:(NSString *)symbol title:(NSString *)title detail:(NSString *)detail action:(SEL)action {
    NSView *view=self.setup.contentView;
    NSImageView *glyph=[NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:nil]];
    glyph.frame=NSMakeRect(28,y+10,26,26); glyph.contentTintColor=NSColor.controlAccentColor; glyph.imageScaling=NSImageScaleProportionallyUpOrDown; [view addSubview:glyph];
    NSTextField *label=[NSTextField labelWithString:title]; label.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold]; label.frame=NSMakeRect(68,y+24,370,20); [view addSubview:label];
    NSTextField *sub=[NSTextField labelWithString:detail]; sub.textColor=NSColor.secondaryLabelColor; sub.font=[NSFont systemFontOfSize:12]; sub.frame=NSMakeRect(68,y+4,380,18); [view addSubview:sub];
    NSButton *button=[NSButton buttonWithTitle:@"Allow…" target:self action:action]; button.frame=NSMakeRect(452,y+6,116,32); [view addSubview:button];
    return button;
}
- (void)copyLinuxInstaller:(NSButton *)sender {
    NSURL *url=[NSBundle.mainBundle URLForResource:@"install-manager" withExtension:@"sh"];
    NSString *script=url ? [NSString stringWithContentsOfURL:url encoding:NSUTF8StringEncoding error:NULL] : nil;
    if (!script.length || !self.bridgeReady) { self.hint.stringValue=@"Install the matching SSH helper and try again."; return; }
    [NSPasteboard.generalPasteboard clearContents];
    if ([NSPasteboard.generalPasteboard setString:script forType:NSPasteboardTypeString])
        self.hint.stringValue=@"Copied. Review and paste in a Linux Bash terminal, then enter the Mac SSH alias.";
}
- (void)buildSetup {
    self.setup=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,592,606) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    self.setup.releasedWhenClosed=NO; self.setup.title=@"Gliff Mac"; self.setup.titleVisibility=NSWindowTitleHidden; self.setup.titlebarAppearsTransparent=YES;
    NSView *view=self.setup.contentView;
    NSImageView *logo=[NSImageView imageViewWithImage:NSApp.applicationIconImage]; logo.frame=NSMakeRect(18,520,82,82); [view addSubview:logo];
    NSTextField *title=[NSTextField labelWithString:@"Set up Gliff Mac"]; title.font=[NSFont systemFontOfSize:26 weight:NSFontWeightBold]; title.frame=NSMakeRect(110,559,430,34); [view addSubview:title];
    NSTextField *subtitle=[NSTextField labelWithString:@"Gliff won’t change your Mac’s settings automatically."]; subtitle.textColor=NSColor.secondaryLabelColor; subtitle.frame=NSMakeRect(110,536,460,21); [view addSubview:subtitle];
    for (NSNumber *y in @[@520,@460,@400,@340,@280,@174,@80]) {
        NSBox *line=[NSBox new]; line.boxType=NSBoxSeparator; line.frame=NSMakeRect(28,y.doubleValue,536,1); [view addSubview:line];
    }
    self.screenButton=[self setupRow:468 symbol:@"display" title:@"1. Screen Recording" detail:@"Required to show your screen to a viewer." action:@selector(permit:)];
    self.inputButton=[self setupRow:408 symbol:@"cursorarrow.click" title:@"2. Accessibility · Optional" detail:@"Allow mouse and keyboard control. Skip for view only." action:@selector(access:)];
    self.bridgeButton=[self setupRow:348 symbol:@"terminal" title:@"3. SSH Helper" detail:@"Install ~/.local/bin/gliff-mac without replacing files." action:@selector(installBridge:)];
    self.bridgeButton.toolTip=self.bridgePath; self.bridgeButton.title=@"Install";
    NSButton *startup=[self setupRow:288 symbol:@"power" title:@"4. Open at Login · Optional" detail:@"Start Gliff Mac in the menu bar when you sign in." action:@selector(toggleLogin:)];
    startup.tag=901; startup.title=@"Turn On";
    NSTextField *network=[NSTextField labelWithString:@"5. Tailscale & SSH · Check manually"];
    network.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold]; network.frame=NSMakeRect(28,249,536,20); [view addSubview:network];
    NSTextField *steps=[NSTextField wrappingLabelWithString:@"Connect both devices to the same tailnet. On this Mac, check System Settings → General → Sharing → Remote Login for this account only. From the viewer, verify the host key and test direct SSH with a key to this Mac’s Tailscale IPv4 address."];
    steps.frame=NSMakeRect(28,179,536,66); [view addSubview:steps];
    NSButton *remote=[NSButton checkboxWithTitle:@"Enable Remote Access" target:self action:@selector(changeSetupRemoteAccess:)];
    remote.tag=902; remote.frame=NSMakeRect(26,142,310,22); [view addSubview:remote];
    NSButton *copy=[NSButton buttonWithTitle:@"Copy Linux Installer" target:self action:@selector(copyLinuxInstaller:)];
    copy.frame=NSMakeRect(376,138,192,32); copy.tag=903; [view addSubview:copy];
    NSTextField *info=[NSTextField wrappingLabelWithString:@"Optional. Accept signed pairing requests over SSH. Approve on this Mac only if the codes match on both devices. Turn off to stop new requests; existing trusted devices keep their access."];
    info.frame=NSMakeRect(46,84,518,54); [view addSubview:info];
    self.hint=[NSTextField wrappingLabelWithString:@""]; self.hint.frame=NSMakeRect(28,10,418,58); self.hint.textColor=NSColor.secondaryLabelColor; [view addSubview:self.hint];
    NSButton *done=[NSButton buttonWithTitle:@"Done" target:self.setup action:@selector(performClose:)]; done.frame=NSMakeRect(464,24,100,32); done.keyEquivalent=@"\r"; [view addSubview:done];
    [self.setup center];
}
- (void)showSetup:(id)sender {
    if (!self.setup) [self buildSetup];
    [self syncSetup]; [NSApp activate]; [self.setup makeKeyAndOrderFront:nil];
}
- (void)applicationDidBecomeActive:(NSNotification *)note { [self syncSetup]; }
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible { [self showSetup:nil]; return NO; }
