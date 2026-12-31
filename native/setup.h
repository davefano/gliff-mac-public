// Included inside GliffHost. Setup does not arm a viewer or enable Remote Login.
- (NSString *)bridgePath { return [NSHomeDirectory() stringByAppendingPathComponent:@".local/bin/gliff-mac"]; }
- (NSString *)bridgeSource { return [NSBundle.mainBundle pathForResource:@"gliff-mac" ofType:nil]; }
- (BOOL)bridgeReady {
    NSFileManager *fm=NSFileManager.defaultManager;
    return self.bridgeSource && [fm isExecutableFileAtPath:self.bridgePath] && [fm contentsEqualAtPath:self.bridgeSource andPath:self.bridgePath];
}
- (void)installBridge:(id)sender {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSString *folder=self.bridgePath.stringByDeletingLastPathComponent;
    NSError *error=nil;
    // copyItem refuses an existing destination, including a broken symlink.
    if (![fm createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions:@0700} error:&error] ||
        ![fm copyItemAtPath:self.bridgeSource toPath:self.bridgePath error:&error]) {
        if (error) [[NSAlert alertWithError:error] runModal];
    }
    [self refresh];
}
- (void)syncSetup {
    if (!self.setup) return;
    BOOL screen=CGPreflightScreenCaptureAccess(), input=AXIsProcessTrusted(), bridge=self.bridgeReady;
    BOOL conflict=!bridge && [NSFileManager.defaultManager fileExistsAtPath:self.bridgePath];
    self.screenButton.enabled=!screen; self.screenButton.title=screen?@"Allowed":@"Allow…";
    self.inputButton.enabled=!input; self.inputButton.title=input?@"Allowed":@"Allow…";
    self.bridgeButton.enabled=!bridge && !conflict; self.bridgeButton.title=bridge?@"Installed":conflict?@"Check file":@"Install";
    self.hint.stringValue=conflict ? @"A different ~/.local/bin/gliff-mac exists. Review it before installing. Your file was not changed." :
        !screen ? @"Allow Screen Recording in System Settings. If macOS asks, quit and reopen Gliff Mac." :
        !bridge ? @"Install the helper for your account. Your existing SSH settings stay unchanged." :
        @"Choose Pair New Device in the menu bar for trusted access, or Allow Next Viewer for a one-time connection.";
}
- (NSButton *)setupRow:(CGFloat)y symbol:(NSString *)symbol title:(NSString *)title detail:(NSString *)detail action:(SEL)action {
    NSView *view=self.setup.contentView;
    NSImageView *glyph=[NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:nil]];
    glyph.frame=NSMakeRect(28,y+10,26,26); glyph.contentTintColor=NSColor.controlAccentColor; glyph.imageScaling=NSImageScaleProportionallyUpOrDown; [view addSubview:glyph];
    NSTextField *label=[NSTextField labelWithString:title]; label.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold]; label.frame=NSMakeRect(68,y+24,280,20); [view addSubview:label];
    NSTextField *sub=[NSTextField labelWithString:detail]; sub.textColor=NSColor.secondaryLabelColor; sub.font=[NSFont systemFontOfSize:12]; sub.frame=NSMakeRect(68,y+4,282,18); [view addSubview:sub];
    NSButton *button=[NSButton buttonWithTitle:@"Allow…" target:self action:action]; button.frame=NSMakeRect(350,y+6,106,32); [view addSubview:button];
    return button;
}
- (void)buildSetup {
    self.setup=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,480,408) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    self.setup.releasedWhenClosed=NO; self.setup.title=@"Gliff Mac"; self.setup.titleVisibility=NSWindowTitleHidden; self.setup.titlebarAppearsTransparent=YES;
    NSView *view=self.setup.contentView;
    NSImageView *logo=[NSImageView imageViewWithImage:NSApp.applicationIconImage]; logo.frame=NSMakeRect(18,318,86,86); [view addSubview:logo];
    NSTextField *title=[NSTextField labelWithString:@"Gliff Mac"]; title.font=[NSFont systemFontOfSize:26 weight:NSFontWeightBold]; title.frame=NSMakeRect(110,359,330,34); [view addSubview:title];
    NSTextField *subtitle=[NSTextField labelWithString:@"Share this Mac over your existing SSH connection."]; subtitle.textColor=NSColor.secondaryLabelColor; subtitle.frame=NSMakeRect(110,336,356,21); [view addSubview:subtitle];
    for (int y=118;y<=310;y+=64) { NSBox *line=[NSBox new]; line.boxType=NSBoxSeparator; line.frame=NSMakeRect(28,y,424,1); [view addSubview:line]; }
    self.screenButton=[self setupRow:254 symbol:@"display" title:@"Screen Recording" detail:@"Show your main display to a viewer." action:@selector(permit:)];
    self.inputButton=[self setupRow:190 symbol:@"cursorarrow.click" title:@"Accessibility" detail:@"Optional for view only. Enables remote input." action:@selector(access:)];
    self.bridgeButton=[self setupRow:126 symbol:@"terminal" title:@"SSH Helper" detail:@"Connect Gliff to this account on your Mac." action:@selector(installBridge:)];
    self.bridgeButton.toolTip=self.bridgePath;
    self.hint=[NSTextField wrappingLabelWithString:@""]; self.hint.frame=NSMakeRect(28,54,424,48); self.hint.textColor=NSColor.secondaryLabelColor; [view addSubview:self.hint];
    NSButton *done=[NSButton buttonWithTitle:@"Done" target:self.setup action:@selector(performClose:)]; done.frame=NSMakeRect(356,14,100,32); done.keyEquivalent=@"\r"; [view addSubview:done];
    [self.setup center];
}
- (void)showSetup:(id)sender {
    if (!self.setup) [self buildSetup];
    [self syncSetup]; [NSApp activate]; [self.setup makeKeyAndOrderFront:nil];
}
- (void)applicationDidBecomeActive:(NSNotification *)note { [self syncSetup]; }
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible { [self showSetup:nil]; return NO; }
