// Native menu items retain keyboard navigation, VoiceOver and system appearance.
- (NSMenuItem *)row:(NSMenu *)menu title:(NSString *)title icon:(NSString *)icon action:(SEL)action {
    NSMenuItem *item=[menu addItemWithTitle:title action:action keyEquivalent:@""];
    if (action) item.target=self;
    if (icon) item.image=[NSImage imageWithSystemSymbolName:icon accessibilityDescription:nil];
    return item;
}
- (NSMenu *)section:(NSString *)title icon:(NSString *)icon {
    NSMenuItem *parent=[self row:self.root title:title icon:icon action:NULL];
    NSMenu *sub=[[NSMenu alloc] initWithTitle:title]; sub.autoenablesItems=NO; parent.submenu=sub; return sub;
}
- (void)buildMenu {
    NSMenu *m=[[NSMenu alloc] initWithTitle:@"Gliff Mac"]; self.root=m; m.autoenablesItems=NO; m.delegate=self;
    self.summary=[self row:m title:@"Gliff Mac" icon:nil action:NULL]; self.summary.enabled=NO;
    self.stop=[self row:m title:@"Stop Sharing" icon:@"stop.circle.fill" action:@selector(halt:)];
    self.next=[self section:@"Allow Next Viewer" icon:@"person.badge.plus"];
    self.nextRow=m.itemArray.lastObject;
    [self.next addItem:[NSMenuItem sectionHeaderWithTitle:@"One connection · 60 seconds"]];
    self.arm=[self row:self.next title:@"View Only" icon:@"eye" action:@selector(allow:)];
    self.control=[self row:self.next title:@"Keyboard & Mouse" icon:@"keyboard" action:@selector(allow:)];
    self.invite=[self row:m title:@"Pair New Device…" icon:@"plus.circle" action:@selector(inviteDevice:)];
    self.devices=[self section:@"Paired Devices" icon:@"desktopcomputer"];
    self.devicesRow=m.itemArray.lastObject;
    [m addItem:NSMenuItem.separatorItem];
    NSMenu *video=[self section:@"Video" icon:@"slider.horizontal.3"];
    self.performance=[self row:video title:@"Waiting for metrics" icon:nil action:NULL]; self.performance.enabled=NO;
    [video addItem:[NSMenuItem sectionHeaderWithTitle:@"Next session"]];
    self.nativeSize=[self row:video title:@"Keep Initial Resolution" icon:nil action:@selector(toggleVideo:)];
    self.baseline=[self row:video title:@"Low Decode Delay" icon:nil action:@selector(toggleVideo:)];
    self.virtualDisplay=[self row:video title:@"Virtual Display" icon:nil action:@selector(toggleVirtualDisplay:)];
    [self row:video title:@"Extends this Mac’s desktop · Not private" icon:nil action:NULL].enabled=NO;
    self.login=[self row:m title:@"Open at Login" icon:nil action:@selector(toggleLogin:)];
    [self row:m title:@"Agent Integrations…" icon:@"puzzlepiece.extension" action:@selector(showAgents:)];
    [self row:m title:@"Setup & Permissions…" icon:@"gearshape" action:@selector(showSetup:)];
    [m addItem:NSMenuItem.separatorItem];
    [m addItemWithTitle:@"Quit Gliff Mac" action:@selector(terminate:) keyEquivalent:@"q"].target=NSApp;
}
