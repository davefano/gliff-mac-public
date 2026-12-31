"""Opt-in integration: enable Virtual Display and authorize View Only in the Mac menu first.
No input or clipboard messages. Only probes frame dimensions; never writes pixels to disk.
"""
import cbor2, os, signal, struct, subprocess as sp, sys
signal.alarm(50)
bridge=os.path.expanduser('~/.local/bin/gliff-mac')
status=sp.check_output([bridge,'--status'],text=True)
assert 'virtual_requested=1' in status and 'session=idle' in status and 'pairing=0' in status
assert len(sys.argv)==1 and 'armed=1' in status and 'mode=view' in status
cmd=[bridge,'--screen','--stdio']
p=sp.Popen(cmd,stdin=sp.PIPE,stdout=sp.PIPE)
def send(msg):
    body=cbor2.dumps(msg);p.stdin.write(struct.pack('<II',len(body),0)+body);p.stdin.flush()
def get():
    prefix=p.stdout.read(8);assert len(prefix)==8, 'stream closed'
    n,m=struct.unpack('<II',prefix);assert 0<n<4096 and m<=8388608
    tag,fields=cbor2.loads(p.stdout.read(n));data=p.stdout.read(m);assert len(data)==m
    if tag==9:raise RuntimeError(fields[1])
    return tag,fields,data
try:
    send([0,[1,'virtual-test',[[1],3840,2160,[2],[]]]]);assert get()[0]==0
    for i,(w,h,scale) in enumerate([(2560,1600,2000),(1600,1000,1000),(1366,768,1000),(2200,1400,2000)]):
        if i:
            send([1,[1200,750,1.0]]);send([1,[w,h,1.0]])
        while True:
            tag,f,data=get()
            if tag==1:break
            assert tag==2;send([6,[f[0],0]])
        assert f[3:6]==[w,h,scale] and f[8:10]==[w,h],f
        tag,f,data=get();assert tag==2 and f[2] and f[3]==[[0,0,w,h]]
        dimensions=sp.check_output(['ffprobe','-v','error','-f','h264','-show_entries','stream=width,height','-of','csv=p=0','-i','pipe:0'],input=data).strip()
        assert dimensions==f'{w},{h}'.encode(); print('IDR verified',w,h,scale);send([6,[f[0],0]])
    send([12,[]]);p.communicate(timeout=6);assert p.returncode==0
finally:
    if p.poll() is None:p.terminate();p.wait(timeout=3)
