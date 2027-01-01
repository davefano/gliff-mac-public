"""A delayed-ACK link, no live desktop or network. Assert in-stream recovery."""
import collections,signal,struct,subprocess as sp,threading,time,cbor2
signal.alarm(25)
p=sp.Popen(['.build/Gliff Mac.app/Contents/MacOS/GliffMac','--stdio'],stdin=sp.PIPE,stdout=sp.PIPE)
def send(msg):
    body=cbor2.dumps(msg);p.stdin.write(struct.pack('<II',len(body),0)+body);p.stdin.flush()
queue=collections.deque();stop=threading.Event()
def ack():
    while not stop.is_set():
        if queue and queue[0][0]<=time.monotonic():send([6,[queue.popleft()[1],0]])
        else:stop.wait(.001)
try:
    send([0,[1,'pacing',[[1],1280,720,[2],[]]]]);thread=threading.Thread(target=ack,daemon=True);thread.start()
    caps=[];video=bytearray();frames=0;start=time.monotonic()
    while time.monotonic()-start<13:
        n,m=struct.unpack('<II',p.stdout.read(8));tag,f=cbor2.loads(p.stdout.read(n));data=p.stdout.read(m)
        elapsed=time.monotonic()-start
        if tag==1:
            assert f[:6]==[1,2,0,1280,720,1000];caps.append(f[-1]);print('cap',caps[-1],round(elapsed,2),flush=True)
        if tag==2:
            frames+=1;video.extend(data);queue.append((time.monotonic()+(.175 if 1<elapsed<5 else .008),f[0]))
            if len(caps)==5 and caps[-1]==60 and elapsed>11:break
    stop.set();thread.join();send([12,[]]);p.communicate(timeout=3)
    assert caps==[60,30,15,30,60] and p.returncode==0,caps
    decoded=sp.check_output(['ffmpeg','-v','error','-xerror','-f','h264','-i','pipe:0','-f','framemd5','-'],input=video)
    assert sum(not x.startswith(b'#') for x in decoded.splitlines())==frames
    print(frames,'decoded; fixed canvas and pacing recovery passed')
finally:
    stop.set()
    if p.poll() is None:p.kill();p.wait()
