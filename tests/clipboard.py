"""Adversarial transfer/state checks with a disposable named pasteboard."""
import cbor2, os, signal, struct, subprocess as sp, sys, uuid
signal.alarm(20)
env=dict(os.environ,GLIFF_TEST_UUID=str(uuid.uuid4()))
def board(action):
    return sp.run(['.build/board',action],env=env,timeout=3).returncode
assert board('write')==0
p=sp.Popen([sys.argv[1],'--stdio','--test-text'],env=env,stdin=sp.PIPE,stdout=sp.PIPE)
def send(tag,fields,raw=b''):
    msg=cbor2.dumps([tag,fields]);p.stdin.write(struct.pack('<II',len(msg),len(raw))+msg+raw);p.stdin.flush()
def get():
    while True:
        n,m=struct.unpack('<II',p.stdout.read(8));tag,f=cbor2.loads(p.stdout.read(n));raw=p.stdout.read(m)
        if tag!=2:return tag,f,raw
        send(6,[f[0],0])
def offer(serial,seen=0):
    send(8,[serial,['text/plain'],[],seen]);tag,f,_=get()
    assert tag==6 and f[1:]==[serial,[0,['text/plain']]] and f[0]%2==0
    return f[0]
try:
    send(0,[1,'test',[[1],1280,720,[2],[]]])
    assert get()[0]==0 and get()[0]==1
    mime='text/plain;charset=utf-8'
    send(9,[1,0,[0,[mime]]]);assert get()==(11,[1],b'')
    i=offer(1);send(10,[i,0,1,True],b'\xff');assert get()==(11,[i],b'')
    i=offer(2);send(10,[i,1,1,True],b'a');assert get()==(11,[i],b'')
    i=offer(3);send(10,[i,0,262144,False],b'x'*262144);assert get()==(10,[i,262144],b'')
    send(10,[i,262144,1,True],b'x');assert get()==(11,[i],b'')
    i=offer(4);assert board('write')==0
    assert get()==(11,[i],b'');assert get()==(5,[1,[mime],[]],b'')
    send(10,[i,0,1,True],b'a');assert get()==(11,[i],b'')
    send(9,[3,1,[1,[0]]]);assert get()==(11,[3],b'')
    send(9,[5,1,[0,[mime]]]);expected='Mac → Linux 🌊'.encode()
    assert get()==(7,[5,0,len(expected),True],expected)
    assert board('sensitive')==0;assert get()==(5,[2,[],[]],b'')
    send(9,[7,1,[0,[mime]]]);assert get()==(11,[7],b'')
    send(9,[9,2,[0,[mime]]]);assert get()==(11,[9],b'')
    send(12,[]);p.communicate(timeout=3);assert p.returncode==0
    print('preexisting, malformed UTF-8, bad offset, total cap, crossed copies, files, concealed and stale requests passed')
finally:
    if p.poll() is None:p.kill();p.wait()
    board('clear')
