"""Compare pattern workers over an existing SSH path. No viewer access required."""
import os, re, signal, statistics, struct, subprocess as sp, sys, time, threading
from pathlib import Path
import cbor2

host, old, new = sys.argv[1:]
if not re.fullmatch(r'[a-zA-Z0-9][a-zA-Z0-9.-]*',host): raise ValueError('invalid SSH alias')
ssh=['ssh','-T','-o','BatchMode=yes','-o','Compression=no','-o','ConnectTimeout=6','--',host]
dirname=sp.check_output(ssh+['umask 077; mktemp -d /tmp/gliff-path.XXXXXXXX'],text=True).strip()
if not re.fullmatch('/tmp/gliff-path[.][A-Za-z0-9]{8}',dirname): raise ValueError('unexpected staging directory')
count=120

def trial(binary,fast):
    env=dict(os.environ,GLIFF_TEST_DETAIL='1')
    env.pop('GLIFF_TEST_BASELINE',None)
    if fast: env['GLIFF_TEST_BASELINE']='1'
    times={}; delays=[]; pts=[]; errors=[]
    with sp.Popen(ssh+[f'cd {dirname} && exec nice -n 5 ./redraw 1920 1080 {count} detail'],stdin=sp.PIPE,stdout=sp.PIPE) as remote, sp.Popen([binary,'--stdio'],stdin=sp.PIPE,stdout=sp.PIPE,env=env) as p:
        def send(msg):
            b=cbor2.dumps(msg);p.stdin.write(struct.pack('<II',len(b),0)+b);p.stdin.flush()
        def read_ack():
            try:
                for i in range(1,count+1):
                    assert remote.stdout.read(1)==b'!'
                    delays.append((time.monotonic()-times[i])*1000)
                    if i<count-1: send([6,[i,0]])
            except Exception as e: errors.append(e)
        try:
            assert remote.stdout.read(1)==b'R'
            send([0,[1,'test',[[1],1920,1080,[2],[]]]])
            thread=threading.Thread(target=read_ack,daemon=True);thread.start()
            while len(pts)<count:
                n,m=struct.unpack('<II',p.stdout.read(8));assert n<1024 and m<=8388608
                tag,fields=cbor2.loads(p.stdout.read(n)); data=p.stdout.read(m)
                if tag!=2:continue
                assert fields[0]==len(pts)+1 and len(data)==m
                pts.append(fields[1]);times[fields[0]]=time.monotonic()
                remote.stdin.write(struct.pack('<I',m)+data);remote.stdin.flush()
            remote.stdin.close();thread.join(8)
            assert not errors and len(delays)==count,errors
            send([12,[]]);p.communicate(timeout=4);assert p.returncode==0
            assert remote.wait(timeout=5)==0
            print("first10_ms=",[round(x) for x in delays[:10]],"steady_p95_ms=",round(sorted(delays[10:])[104],1))
            print(binary,'baseline' if fast else 'default', 'fps=%.1f median_ms=%.1f p95_ms=%.1f'%((count-1)*1e6/(pts[-1]-pts[0]),statistics.median(delays),sorted(delays)[113]),flush=True)
        finally:
            for proc in (remote,p):
                if proc.poll() is None: proc.kill()

def timeout(*_): raise TimeoutError()
signal.signal(signal.SIGALRM,timeout)
try:
    signal.alarm(85)
    mode = "-DDECODE_ONLY" if os.getenv("DECODE_ONLY") == "1" else ""
    source=Path(__file__).with_name('redraw.cpp').read_bytes()
    sp.run(ssh+[f'cd {dirname} && nice -n 10 g++ -std=c++17 -DACK_STREAM {mode} -O2 -x c++ - -lopenh264 -o redraw'],input=source,check=True)
    for binary, fast in [(old,False),(new,False),(new,True),(new,True),(new,False),(old,False)]:
        trial(binary,fast)
finally:
    signal.alarm(0)
    sp.run(ssh+[f'rm -f {dirname}/redraw; rmdir {dirname}'],check=True)
