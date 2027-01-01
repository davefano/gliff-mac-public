"""Exercise the built Mac bridge with disposable Unix sockets, no real host."""
import os,pathlib,socket,subprocess as sp,tempfile
app=pathlib.Path('.build/Gliff Mac.app/Contents/Resources');bridge=app/'gliff-mac'
with tempfile.TemporaryDirectory(dir='/tmp') as home:
    folder=pathlib.Path(home)/'.gliff-mac';folder.mkdir(mode=0o700)
    env=dict(HOME=home,PATH='/usr/bin:/bin')
    args=[bridge,'--pair-request','--stdio']
    assert sp.run(args,env=env).returncode==77
    env['SSH_CONNECTION']='100.64.0.1 50000 100.64.0.2 22'
    for mode in ['pair-request','pair','device-check','manager','client']:
        with socket.socket(socket.AF_UNIX,socket.SOCK_STREAM) as listener:
            listener.bind(str(folder/('socket-device-check' if mode=='device-check' else mode)))
            listener.listen(1);listener.settimeout(3)
            resource={'manager':'gliff-manager','client':'gliff-client'}.get(mode)
            data=(app/resource).read_bytes() if resource else b'challenge\n'
            with sp.Popen([bridge,'--'+mode,'--stdio'],env=env,stdin=sp.PIPE,stdout=sp.PIPE) as p:
                try:
                    stream,_=listener.accept()
                    with stream:
                        if not resource:
                            p.stdin.write(b'fixture\n');p.stdin.flush();stream.settimeout(2)
                            assert stream.recv(8,socket.MSG_WAITALL)==b'fixture\n'
                        stream.sendall(data)
                    out,_=p.communicate(timeout=3);assert out==data and not p.returncode
                finally:
                    if p.poll() is None:p.kill()
print('Bundled helper: non-tailnet refusal, both pairing routes, check and complete client downloads passed')
