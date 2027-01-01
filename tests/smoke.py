import os, cbor2, select, struct, subprocess as sp, signal
signal.alarm(20)
exe = ['.build/Gliff Mac.app/Contents/MacOS/GliffMac','--stdio']
hello = bytes.fromhex('82008301616b858101190f00190870820102816166') # gliff v0.5.1 msg.rs

def wire(b): return struct.pack('<II',len(b),0)+b
for bad in [wire(b'\xff'),wire(hello[:3]+b'\x02'+hello[4:]),wire(hello.replace(b'\x81\x01',b'\x81\x02')),struct.pack('<II',1048577,0),wire(hello)[:-1]]:
    r=sp.run(exe,input=bad,capture_output=True,timeout=3)
    assert r.returncode==2 and not r.stdout, r
print('5 rejected handshakes')
if os.environ.get('GLIFF_BRIDGE'):
    exe = ['./gliff-mac','--pattern','--stdio']
p=sp.Popen(exe,stdin=sp.PIPE,stdout=sp.PIPE,bufsize=0)
def take(n):
    out=b''
    while len(out)<n:
        b=p.stdout.read(n-len(out))
        assert b, p.poll()
        out+=b
    return out

def get():
    n,m=struct.unpack('<II',take(8)); assert n<1024 and m<1048576
    return cbor2.loads(take(n)),take(m)
w,h=1920,1080
if os.getenv('SMALL'):
    w,h=1280,720
    hello=cbor2.dumps([0,[1,'k',[[1],1280,800,[2],[]]]])
p.stdin.write(wire(hello))
assert get()==([0,[1,[False,'Mac'],[['Mac',w,h,1000]],[]]],b'')
assert get()==([1,[1,2,0,w,h,1000,b'',None,w,h,60]],b'')
video=bytearray(); keys=[]; pts=[]
for i in range(1,91):
    (tag,f),data=get()
    assert tag==2 and f[0]==i and f[3:]==[[[0,0,w,h]],len(data),0],f
    if f[2]: keys.append(i)
    pts.append(f[1]);video.extend(data)
    if i==8:
        p.stdin.write(wire(cbor2.dumps([6,[999,0]])))
        assert not select.select([p.stdout],[],[],.15)[0]
    if i==35: p.stdin.write(wire(cbor2.dumps([7,[]])))
    if i>=8: p.stdin.write(wire(cbor2.dumps([6,[i,0]] if i<90 else [12,[]])))
assert p.wait(timeout=3)==0
assert keys[0]==1 and any(35<k<=44 for k in keys) and len(keys)<15, keys
frames=sp.check_output(['ffmpeg','-v','error','-xerror','-f','h264','-i','pipe:0','-f','framemd5','-'],input=video)
assert f'{w}x{h}'.encode() in frames
assert len([x for x in frames.splitlines() if not x.startswith(b'#')])==90
assert len(set(x.split(b',')[-1] for x in frames.splitlines() if not x.startswith(b'#')))>=75
print(w,h,'90 frames decoded, keyframes',keys,'steady pattern fps',round(79e6/(pts[-1]-pts[10]),1))
if not os.environ.get('GLIFF_BRIDGE'):
    for flag in ('--screen','--control','--control-text','--control-rich','--control-files','--audio'):
        assert sp.run(exe+[flag],input=wire(hello),capture_output=True).returncode==77
if w==1920 and os.getenv('GLIFF_TEST_NATIVE'):
    assert not os.getenv('GLIFF_BRIDGE')
    p=sp.Popen(exe,stdin=sp.PIPE,stdout=sp.PIPE,bufsize=0)
    p.stdin.write(wire(hello)); get(); get()
    for msg in ([1,[1000,650,1.0]], [11,[]], [11,[0]]):
        p.stdin.write(wire(cbor2.dumps(msg)))
    replies = 0
    for _ in range(18):
        (tag,f),data=get()
        if tag==8:
            assert f[0]==0
            replies+=1
        else:
            assert tag==2 and f[3]==[[0,0,w,h]]
            p.stdin.write(wire(cbor2.dumps([6,[f[0],0]])))
    assert replies==1
    p.communicate(wire(cbor2.dumps([12,[]])),timeout=3); assert p.returncode==0
    print('initial resolution retained; invalid ping ignored, zero timestamp echoed')
elif w==1920:
    p=sp.Popen(exe,stdin=sp.PIPE,stdout=sp.PIPE,bufsize=0)
    p.stdin.write(wire(hello));get();get()
    for bounds, expected in [((1000,650),(1280,720)),((1440,810),(1920,1080)),((1280,720),(1280,720)),((1920,1080),(1920,1080))]:
        p.stdin.write(wire(cbor2.dumps([1,[*bounds,1.0]])))
        while True:
            (tag,f),data=get()
            if tag==1: break
            assert tag==2
            p.stdin.write(wire(cbor2.dumps([6,[f[0],0]])))
        assert tuple(f[3:5])==expected and f[8:10]==[1920,1080],f
        (tag,f),data=get();assert tag==2 and f[2]
        assert sp.check_output(['ffprobe','-v','error','-show_entries','stream=width,height','-of','csv=p=0','-f','h264','-i','pipe:0'],input=data).strip()==('%s,%s'%expected).encode()
        p.stdin.write(wire(cbor2.dumps([6,[f[0],0]])))
    p.stdin.write(wire(cbor2.dumps([12,[]])))
    p.communicate(timeout=3);assert p.returncode==0
    print('resize down/up with matching keyframes passed')
