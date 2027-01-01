import os, pathlib, socket, subprocess as sp, tempfile, struct, re, runpy, contextlib, sys
from unittest.mock import patch

Popen=sp.Popen
with tempfile.TemporaryDirectory() as d:
    root=pathlib.Path(d)
    def host(mode, **flags):
        a,b=socket.socketpair(); a.settimeout(5)
        p=Popen(['.build/pair-test',d,mode],stdin=b,stderr=sp.PIPE if mode=="pair-request" else None,env=dict(os.environ,**flags)); b.close()
        return p,a
    def finish(p,s):
        s.close()
        if p.poll() is None: p.terminate()
        assert p.wait(timeout=3) in (0,-15), (p.args[-1],p.returncode)
    def request(mode,key,**flags):
        p,s=host(mode,**flags)
        try:
            data=b'linux' + (b' '+pathlib.Path(str(key)+'.pub').read_bytes().split()[1] if mode in ('pair','pair-request') else b'')
            s.sendall(data+b'\n'); msg=s.recv(256)
            if not msg:return b''
            assert re.fullmatch(b'GliffMac-v1 '+mode.encode()+b' [0-9a-f]{64}\n',msg)
            sig=sp.check_output(['ssh-keygen','-Y','sign','-q','-n','gliff-mac-v1','-f',key],input=msg)
            s.sendall(struct.pack('>I',len(sig))+sig); return s.recv(256)
        except ConnectionResetError:return b''
        finally: finish(p,s)
    key=root/'test'; bad=root/'bad'
    for k in [key,bad]:sp.run(['ssh-keygen','-q','-t','ed25519','-N','','-f',k],check=True)
    for denial in ['TEST_CLOSED','TEST_REJECT','TEST_EXPIRE','TEST_CANCEL']:
        assert not request('pair',key,**{denial:'1'}) and not (root/'device-linux').exists()
    assert request('pair',key)==b'paired\n'
    assert request('pair',bad)==b'name-in-use\n'
    assert not request('device-check',bad,TEST_CLOSED='1')
    assert not request('device-check',key,TEST_CLOSED='1',TEST_PAUSED='1')
    assert request('device-check',key,TEST_CLOSED='1')==b'trust-ok\n'
    for mode in ['device-control','device-text']:
        assert request(mode,key,TEST_CLOSED='1')==mode.encode()+b'\n'
    assert not request('device-audio',key,TEST_CLOSED='1',TEST_ALLOW_ONCE='1')
    assert not request('device-audio',key,TEST_CLOSED='1',TEST_VIEWER='other',TEST_SOUND='1')
    assert not request('device-audio',key,TEST_CLOSED='1',TEST_VIEWER='linux')
    assert request('device-audio',key,TEST_CLOSED='1',TEST_VIEWER='linux',TEST_SOUND='1')==b'audio-approved\n'
    for mode in ['device-rich','device-files','device-sound']:
        assert not request(mode,key,TEST_CLOSED='1',TEST_VIEWER='linux',TEST_ALLOW_ONCE='1')
        assert not request(mode,key,TEST_CLOSED='1')
        assert not request(mode,bad,TEST_CLOSED='1',TEST_ALLOW_ONCE='1')
        assert not request(mode,key,TEST_CLOSED='1',TEST_ALLOW_ONCE='1',TEST_CHANGED='1')
        assert request(mode,key,TEST_CLOSED='1',TEST_ALLOW_ONCE='1')==mode.encode()+b'\n'
    (root/'device-linux').unlink(); assert not request('device-check',key,TEST_CLOSED='1')
    print('Closed, rejected, expired, cancelled, approved, duplicate, wrong key, pause, proof, both modes and revocation passed')
    # Exercise the actual portable client with a socket in place of SSH.
    client=runpy.run_path('client/gliff-mac'); exchange=client['exchange']; exchange.__globals__['ROOT']=root/'client'
    def spawn(args,*a,**kw):
        if args[0]!='/usr/bin/ssh': return Popen(args,*a,**kw)
        mode=args[-2][2:]; p,s=host(mode,**({} if mode=='pair' else {'TEST_CLOSED':'1'}))
        p.stdin=s.makefile('wb',buffering=0); p.stdout=s.makefile('rb',buffering=0); s.close(); return p
    with patch('subprocess.Popen',spawn), patch('socket.gethostname',return_value='linux'), contextlib.redirect_stdout(None):
        exchange('fixture','pair');exchange('fixture','device-check')
    print('Portable client pair + check passed')

    (root/'device-linux').unlink()
    enabled=dict(TEST_CLOSED='1',TEST_ENABLED='1')
    for flags in [dict(TEST_CLOSED='1'),dict(TEST_ENABLED='1')]+[dict(enabled,**{flag:'1'}) for flag in ['TEST_PAUSED','TEST_ARMED','TEST_LIMIT','TEST_VIEWER','TEST_REJECT','TEST_CANCEL','TEST_DISABLE']]:
        assert not request('pair-request',key,**flags) and not (root/'device-linux').exists(),flags
    import io
    prompts=[]
    def incoming(args,*a,**kw):
        if args[0]!='/usr/bin/ssh':return Popen(args,*a,**kw)
        mode=args[-2][2:]; p,s=host(mode,**enabled)
        if mode=='pair-request': prompts.append(p.stderr)
        p.stdin=s.makefile('wb',buffering=0); p.stdout=s.makefile('rb',buffering=0); s.close(); return p
    output=io.StringIO()
    with patch('subprocess.Popen',incoming),patch('socket.gethostname',return_value='linux'),contextlib.redirect_stdout(output):
        client['main'](['request','new-mac'])
    code=prompts[0].readline().strip().decode()
    assert re.fullmatch('[0-9]{3} [0-9]{3}',code) and 'Verification code: '+code in output.getvalue()
    assert 'Trust verified.' in output.getvalue()
    assert request('pair-request',bad,**enabled)==b'name-in-use\n'
    print('Linux-initiated pairing: matching codes, verified trust, opt-in, busy, pause, cooldown, revocation and duplicate checks passed')
