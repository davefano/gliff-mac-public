- (BOOL)pairing { return self.pairUntil>NSProcessInfo.processInfo.systemUptime; }
- (void)inviteDevice:(id)sender {
    if (self.worker || self.armed || self.verifying) return;
    if (!self.pairing) {
        if (!self.bridgeReady) { [self showSetup:nil]; return; }
        NSAlert *help=[NSAlert new]; help.messageText=@"Pair a Linux device";
        help.informativeText=@"Already installed? Click Start Pairing and run this on Linux within 90 seconds, replacing HOST with your SSH alias.\n\ngliff-mac pair HOST\n\nFirst connection? Copy Install & Pair starts the invitation and copies one command. Paste it in a Linux terminal, enter your SSH alias, then compare fingerprints.";
        [help addButtonWithTitle:@"Start Pairing"]; [help addButtonWithTitle:@"Cancel"]; [help addButtonWithTitle:@"Copy Install & Pair"];
        NSInteger choice=[help runModal];
        if (choice==NSAlertThirdButtonReturn) {
            NSString *cmd=@"(set -eu; printf 'Mac SSH alias: '; read -r host; case \"$host\" in ''|[!a-zA-Z0-9]*|*[!a-zA-Z0-9_.-]*) echo 'Use a simple SSH alias.'; exit 1;; esac; umask 077; mkdir -p ~/.local/bin; t=$(mktemp ~/.local/bin/.gliff.XXXXXXXX); trap 'rm -f -- \"$t\"' EXIT; ssh -o BatchMode=yes -o StrictHostKeyChecking=yes -- \"$host\" '~/.local/bin/gliff-mac --client' > \"$t\"; test -s \"$t\"; chmod 700 \"$t\"; ln -T \"$t\" ~/.local/bin/gliff-mac; ~/.local/bin/gliff-mac pair \"$host\")";
            [NSPasteboard.generalPasteboard clearContents];
            if (![NSPasteboard.generalPasteboard setString:cmd forType:NSPasteboardTypeString]) return;
            choice=NSAlertFirstButtonReturn;
        }
        if (choice!=NSAlertFirstButtonReturn || self.worker || self.armed || self.verifying) return;
    }
    self.generation++; self.note=nil;
    self.pairUntil=self.pairing?0:NSProcessInfo.processInfo.systemUptime+90;
    [self refresh];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,91*NSEC_PER_SEC),dispatch_get_main_queue(),^{ [self refresh]; });
}
- (NSString *)profileKey:(NSString *)name { return [@"DisplayMode." stringByAppendingString:name]; }
- (NSInteger)displayMode:(NSString *)name {
    if (!name || !deviceName(name)) return 0;
    NSInteger mode=[NSUserDefaults.standardUserDefaults integerForKey:[self profileKey:name]];
    return mode==1 || mode==2 ? mode : 0;
}
- (void)chooseDisplay:(NSMenuItem *)item {
    NSString *name=item.representedObject;
    if (!self.canChangeDisplay || !deviceName(name) || ![pairedNames(self.dir) containsObject:name]) return;
    if (item.tag==0) [NSUserDefaults.standardUserDefaults removeObjectForKey:[self profileKey:name]];
    else if (item.tag==1 || item.tag==2) [NSUserDefaults.standardUserDefaults setInteger:item.tag forKey:[self profileKey:name]];
    [self refresh];
}
- (void)forgetDevice:(NSMenuItem *)sender {
    NSString *name=sender.representedObject;
    if (!deviceName(name)) return;
    NSAlert *alert=[NSAlert new]; alert.messageText=[NSString stringWithFormat:@"Forget %@?",name];
    alert.informativeText=@"This ends its current session and removes future access.";
    [alert addButtonWithTitle:@"Cancel"]; [alert addButtonWithTitle:@"Forget Device"];
    if ([alert runModal]!=NSAlertSecondButtonReturn) return;
    self.generation++;
    if ([self.activeDevice isEqual:name]) [self halt:nil];
    NSError *err=nil;
    if (![NSFileManager.defaultManager removeItemAtPath:devicePath(self.dir,name) error:&err]) [[NSAlert alertWithError:err] runModal];
    else [NSUserDefaults.standardUserDefaults removeObjectForKey:[self profileKey:name]];
    [self refresh];
}
- (void)syncDevices {
    self.invite.title=self.pairing?@"Cancel Pairing":@"Pair New Device…";
    self.invite.enabled=!self.worker && !self.armed && !self.verifying;
    [self.devices removeAllItems];
    self.devicePause=[self row:self.devices title:self.devicesPaused?@"Resume Paired Devices":@"Pause Paired Devices" icon:nil action:@selector(toggleDevices:)];
    [self.devices addItem:NSMenuItem.separatorItem];
    for (NSString *name in pairedNames(self.dir)) {
        NSMenuItem *parent=[self row:self.devices title:name icon:@"desktopcomputer" action:NULL];
        NSMenu *device=[[NSMenu alloc] initWithTitle:name]; device.autoenablesItems=NO; parent.submenu=device;
        [device addItem:[NSMenuItem sectionHeaderWithTitle:@"Display for this device"]];
        NSArray *labels=@[@"Use Video menu default",@"Mirror main display",@"Virtual display · not private"];
        for (NSInteger i=0;i<3;i++) {
            NSMenuItem *choice=[self row:device title:labels[i] icon:nil action:@selector(chooseDisplay:)];
            choice.tag=i; choice.representedObject=name; choice.enabled=self.canChangeDisplay; choice.state=i==[self displayMode:name];
        }
        [device addItem:NSMenuItem.separatorItem];
        NSMenuItem *item=[self row:device title:[NSString stringWithFormat:@"Forget %@…",name] icon:nil action:@selector(forgetDevice:)];
        item.representedObject=name;
    }
    self.devicesRow.hidden=self.devices.numberOfItems<=2 && !self.devicesPaused;
    self.devicesRow.title=self.devicesPaused?@"Paired Devices · Paused":@"Paired Devices";
}
- (BOOL)devicesPaused { return [NSUserDefaults.standardUserDefaults boolForKey:@"PausePairedDevices"]; }
- (void)toggleDevices:(id)sender {
    self.generation++;
    [NSUserDefaults.standardUserDefaults setBool:!self.devicesPaused forKey:@"PausePairedDevices"];
    if (self.devicesPaused && self.activeDevice) [self halt:nil];
    [self refresh];
}
- (BOOL)requestsEnabled { return [NSUserDefaults.standardUserDefaults boolForKey:@"AllowPairRequests"]; }
- (BOOL)canPair:(BOOL)incoming {
    if (self.worker || self.armed || self.devicesPaused) return NO;
    return incoming ? self.requestsEnabled && !self.pairing : self.pairing;
}
- (BOOL)confirmDevice:(NSDictionary *)proof fd:(int)fd until:(double)deadline {
    NSAlert *alert=[NSAlert new]; alert.messageText=[NSString stringWithFormat:@"Trust %@?",proof[@"name"]];
    alert.informativeText=[NSString stringWithFormat:@"Compare this fingerprint with the one on your device. Only approve an exact match. This grants screen, keyboard, mouse and optional text clipboard access on future connections.\n\n%@",proof[@"fingerprint"]];
    BOOL incoming=proof[@"code"]!=nil;
    if (incoming) {
        alert.informativeText=@"Only trust a request you started. Match this code on Linux. This grants future screen, keyboard, mouse and optional text clipboard access.";
        NSTextField *code=[NSTextField labelWithString:proof[@"code"]];
        alert.window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        code.textColor=[NSColor colorWithSRGBRed:1 green:0.37 blue:0.42 alpha:1];
        code.font=[NSFont monospacedDigitSystemFontOfSize:36 weight:NSFontWeightBold];
        code.alignment=NSTextAlignmentCenter; code.frame=NSMakeRect(0,0,280,46); alert.accessoryView=code;
    }
    [alert addButtonWithTitle:@"Cancel"]; [alert addButtonWithTitle:@"Trust Device"];
    NSUInteger generation=self.generation;
    NSTimer *timer=[NSTimer timerWithTimeInterval:0.25 repeats:YES block:^(NSTimer *timer){
        if (NSApp.modalWindow==alert.window && (![self canPair:incoming] || generation!=self.generation ||
            NSProcessInfo.processInfo.systemUptime>=deadline || ![self requestConnected:fd])) [NSApp abortModal];
    }];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    [NSApp activate]; NSInteger result=[alert runModal]; [timer invalidate];
    return result==NSAlertSecondButtonReturn;
}
// New capabilities are never implied by an existing control or text grant.
- (BOOL)requestConnected:(int)fd {
    // EV_EOF sees peer shutdown even behind a buffered viewer hello.
    int queue=kqueue(); if (queue<0) return NO;
    struct kevent change,event; struct timespec now={0,0};
    EV_SET(&change,fd,EVFILT_READ,EV_ADD,0,0,NULL);
    int count=kevent(queue,&change,1,&event,1,&now); close(queue);
    return count==0 || (count==1 && !(event.flags & (EV_ERROR|EV_EOF)));
}
- (BOOL)allowExtra:(NSString *)mode device:(NSString *)name fd:(int)fd {
    NSString *detail=@{@"device-rich":@"Share copied text, formatting and images in both directions.",
                       @"device-files":@"Share copied files in both directions. A copied file can be downloaded immediately.",
                       @"device-sound":@"Allow this viewer to start one system audio stream during this session, including calls and notifications. No microphone."}[mode];
    if (!detail) return NO;
    NSAlert *alert=[NSAlert new];
    alert.messageText=[NSString stringWithFormat:@"Allow %@ for this session?",name];
    alert.informativeText=detail;
    [alert addButtonWithTitle:@"Cancel"]; [alert addButtonWithTitle:@"Allow Once"];
    NSTimeInterval until=NSProcessInfo.processInfo.systemUptime+45;
    NSUInteger generation=self.generation;
    NSTimer *timer=[NSTimer timerWithTimeInterval:0.25 repeats:YES block:^(NSTimer *t){
        if (NSApp.modalWindow==alert.window && (self.worker || self.generation!=generation ||
            NSProcessInfo.processInfo.systemUptime>=until || ![self requestConnected:fd])) [NSApp abortModal];
    }];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    [NSApp activate]; NSInteger response=[alert runModal]; [timer invalidate];
    return response==NSAlertSecondButtonReturn && NSProcessInfo.processInfo.systemUptime<until && [self requestConnected:fd];
}
- (void)stopAudio {
    self.audioApproved=NO;
    if (self.audioWorker.running) [self.audioWorker terminate];
    self.audioWorker=nil;
}
- (void)endAudio:(id)sender { [self stopAudio]; [self refresh]; }
- (BOOL)canStartAudio:(NSString *)name viewer:(NSTask *)viewer {
    return self.audioApproved && viewer && viewer==self.worker && viewer.running && self.sharing && self.interactive &&
        !self.audioWorker && [self.activeDevice isEqual:name] && !self.devicesPaused && !self.pairing;
}
- (void)startAudio:(int)fd {
    self.audioApproved=NO;
    int out=dup(fd);
    if (out<0) { close(fd); return; }
    NSTask *task=[NSTask new];
    task.executableURL=NSBundle.mainBundle.executableURL;
    task.arguments=@[@"--stdio",@"--audio"];
    task.environment=[self workerEnvironment:NSProcessInfo.processInfo.environment live:NO];
    NSFileHandle *input=[[NSFileHandle alloc] initWithFileDescriptor:fd closeOnDealloc:YES];
    NSFileHandle *output=[[NSFileHandle alloc] initWithFileDescriptor:out closeOnDealloc:YES];
    task.standardInput=input; task.standardOutput=output; task.standardError=NSFileHandle.fileHandleWithNullDevice;
    task.terminationHandler=^(NSTask *ended) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (self.audioWorker==ended) { self.audioWorker=nil; [self refresh]; }
        });
    };
    if ([task launchAndReturnError:NULL]) self.audioWorker=task;
    [input closeFile]; [output closeFile]; [self refresh];
}
- (void)handleDevice:(int)fd mode:(NSString *)mode {
    BOOL incoming=[mode isEqual:@"pair-request"];
    BOOL pair=incoming || [mode isEqual:@"pair"];
    if (incoming && NSProcessInfo.processInfo.systemUptime<self.nextRequest) { close(fd); return; }
    NSTask *viewer=[mode isEqual:@"device-audio"] ? self.worker : nil;
    if (self.verifying || (pair ? ![self canPair:incoming] : (self.devicesPaused || self.pairing))) { close(fd); return; }
    self.verifying=YES;
    NSUInteger generation=self.generation;
    NSString *dir=self.dir;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        NSDictionary *proof=deviceProof(fd,mode,dir);
        dispatch_async(dispatch_get_main_queue(), ^{
            NSString *name=proof[@"name"];
            if (proof && self.generation==generation && pair && [self canPair:incoming] && [self requestConnected:fd]) {
                double deadline=incoming ? NSProcessInfo.processInfo.systemUptime+120 : self.pairUntil;
                if (incoming) self.nextRequest=NSProcessInfo.processInfo.systemUptime+15;
                NSString *path=devicePath(dir,name);
                BOOL exists=[NSFileManager.defaultManager fileExistsAtPath:path];
                if (exists) dprintf(fd,"name-in-use\n");
                else if ([self confirmDevice:proof fd:fd until:deadline] && [self canPair:incoming] &&
                         self.generation==generation && NSProcessInfo.processInfo.systemUptime<deadline && [self requestConnected:fd]) {
                    char c;
                    if (recv(fd,&c,1,MSG_DONTWAIT|MSG_PEEK)<0 && errno==EAGAIN && [proof[@"record"] writeToFile:path options:NSDataWritingWithoutOverwriting error:NULL]) {
                        self.note=[NSString stringWithFormat:@"Paired · %@",name]; dprintf(fd,"paired\n");
                    }
                }
                if (!incoming) self.pairUntil=0;
                else self.nextRequest=NSProcessInfo.processInfo.systemUptime+10;
            } else if (proof && !pair && self.generation==generation && !self.devicesPaused && !self.pairing && [NSFileManager.defaultManager fileExistsAtPath:devicePath(dir,name)]) {
                if ([mode isEqual:@"device-check"]) dprintf(fd,"trust-ok\n");
                else if ([mode isEqual:@"device-audio"]) {
                    if ([self requestConnected:fd] &&
                        self.generation==generation && [self canStartAudio:name viewer:viewer] &&
                        [NSFileManager.defaultManager fileExistsAtPath:devicePath(dir,name)]) {
                        self.verifying=NO; [self startAudio:fd]; return;
                    }
                } else if (!self.worker && !self.armed &&
                    ([mode isEqual:@"device-control"] || [mode isEqual:@"device-text"] || [self allowExtra:mode device:name fd:fd]) &&
                    !self.worker && !self.armed && !self.pairing && self.generation==generation && !self.devicesPaused &&
                    [NSFileManager.defaultManager fileExistsAtPath:devicePath(dir,name)]) {
                    self.verifying=NO;
                    [self startClient:fd mode:mode device:name]; return;
                }
            }
            self.verifying=NO; close(fd); [self refresh];
        });
    });
}
