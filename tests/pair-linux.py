"""Run a Linux adapter against the socketpair Mac fixture; no installed Gliff state."""
import base64,os,pathlib,re,shlex,socket,subprocess as sp,sys,tempfile
host=sys.argv[1]; assert re.fullmatch('[a-zA-Z0-9][a-zA-Z0-9_.-]*',host)
source=base64.b64encode(pathlib.Path('client/gliff-mac').read_bytes()).decode()
remote='''import base64,os,pathlib,runpy,subprocess as sp,sys,tempfile
from unittest.mock import patch
with tempfile.TemporaryDirectory() as tmp:
    os.environ['HOME']=tmp
    path=pathlib.Path(tmp)/'adapter';path.write_bytes(base64.b64decode('''+repr(source)+'''))
    client=runpy.run_path(str(path)); original=sp.Popen
    class Wire:
        stdin=os.fdopen(os.dup(1),'wb',buffering=0)
        stdout=os.fdopen(os.dup(0),'rb',buffering=0)
        def poll(self):return 0
        def wait(self,timeout):return 0
    def spawn(args,*a,**kw):
        if args[0]!='/usr/bin/ssh':return original(args,*a,**kw)
        assert args[-2]=='--pair-request';return Wire()
    sys.stdout=sys.stderr
    with patch('subprocess.Popen',spawn),patch('socket.gethostname',return_value='fixture'):
        client['exchange']('fixture','pair-request')
'''
with tempfile.TemporaryDirectory() as root:
    a,b=socket.socketpair()
    p=sp.Popen(['.build/pair-test',root,'pair-request'],stdin=b,stderr=sp.PIPE,env=dict(os.environ,TEST_ENABLED='1',TEST_CLOSED='1'));b.close()
    try:
        r=sp.run(['ssh','-T','-o','StrictHostKeyChecking=yes','-o','BatchMode=yes','--',host,'python3 -I -c '+shlex.quote(remote)],stdin=a,stdout=a,stderr=sp.PIPE,timeout=14)
        assert not r.returncode,r.stderr[-500:]
        code=p.stderr.readline().strip(); assert re.fullmatch(rb'\d{3} \d{3}',code) and b'Verification code: '+code in r.stderr and b'Paired.' in r.stderr
        assert pathlib.Path(root,'device-fixture').is_file()
        print('Linux adapter and isolated Mac host agreed on the code and completed pairing')
    finally:
        a.close();p.terminate();p.wait()
