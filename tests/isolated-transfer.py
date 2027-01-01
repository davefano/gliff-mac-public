"""Run a stock Gliff viewer in private Sway and use a disposable Mac board."""
import os,pathlib,re,shlex,subprocess as sp,sys,tempfile,time,uuid
P=pathlib.Path
binary,host,mode=sys.argv[1:];assert re.fullmatch('[a-zA-Z0-9_.-]+',host) and mode in ('files','rich','png')
nonce=str(uuid.uuid4()); env=dict(os.environ,GLIFF_TEST_UUID=nonce)
script=P('tests/isolated-client.sh').read_text()
i=script.index("printf 'Linux"); j=script.index('TEST\nenv -i',i)
file_fixture=r'''python -c 'open("sample.bin","wb").write(b"a"*570013)'
printf 'file://%s/sample.bin\r\n' "$HOME" | wl-copy --foreground --type 'text/uri-list' & copy=$!
for n in {1..24}; do
 sleep .22
 if timeout 3 wl-paste -n --type 'text/uri-list' >received 2>/dev/null && python - <<'PYTEST'
import pathlib,urllib.parse
uri=urllib.parse.urlsplit(open('received').read().strip()); assert uri.scheme=='file' and not uri.netloc
p=pathlib.Path(urllib.parse.unquote(uri.path));assert p.name=='reply.bin' and p.stat().st_size==570013 and p.read_bytes()==b'b'*570013
PYTEST
 then echo 'isolated GTK clipboard: file bytes verified'; touch success; exit 0; fi
done
exit 1
'''
html_fixture='''printf '<b>hello</b>' | wl-copy --foreground --type 'text/html' & copy=$!
for n in {1..24};do
 sleep .22
 if [[ $(timeout 2 wl-paste -n --type 'text/html' 2>/dev/null || :) == '<i>reply</i>' ]];then echo 'isolated GTK clipboard: HTML verified';touch success;exit 0;fi
done
exit 1
'''
png_fixture=r"""python - <<'PNG'
import struct,zlib
pack=lambda n:struct.pack('>I',n)
def block(t,b):return pack(len(b))+t+b+pack(zlib.crc32(t+b))
open('fixture.png','wb').write(b'\x89PNG\r\n\x1a\n'+block(b'IHDR',pack(2)+pack(2)+bytes([8,2,0,0,0]))+block(b'IDAT',zlib.compress((b'\0'+b'\xff\0\0'*2)*2))+block(b'IEND',b''))
PNG
wl-copy --foreground --type image/png <fixture.png & copy=$!
for n in {1..25};do
 sleep .2
 if timeout 2 wl-paste -n --type image/png > test.png && [[ $(wc -c <test.png) -gt 2000 ]] && [[ $(ffprobe -v error -show_entries stream=width -of csv=p=0 test.png) == 1024 ]];then echo 'isolated GTK clipboard: PNG verified';touch success;exit 0;fi
done
exit 1
"""
script=script[:i]+dict(files=file_fixture,rich=html_fixture,png=png_fixture)[mode]+script[j:]
def board(op,path='-'):
    return sp.run(['.build/transfer-board',nonce,op,path],stdout=sp.PIPE,timeout=3)
with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='gliff-fixture-') as tmp:
    sample=P(tmp)/'sample.bin'; sample.write_bytes(b'a'*570013)
    reply=P(tmp)/'reply.bin'; reply.write_bytes(b'b'*570013 if mode=='files' else b'<i>reply</i>')
    worker=sp.Popen([binary,'--stdio','--test-'+('files' if mode=='files' else 'rich')],env=env,stdin=sp.PIPE,stdout=sp.PIPE)
    client=sp.Popen(['ssh','-T','-o','BatchMode=yes','-o','StrictHostKeyChecking=yes','--',host,'bash -c '+shlex.quote(script)],stdin=worker.stdout,stdout=worker.stdin)
    worker.stdout.close();worker.stdin.close()
    try:
        for _ in range(62):
            if client.poll() is not None or worker.poll() is not None:break
            received=board('file-read',sample) if mode=='files' else board('png-read' if mode=='png' else 'html-read')
            if received.returncode==0:
                if mode=='files':
                    staged=P(os.fsdecode(received.stdout.strip()));assert staged.name=='sample.bin' and staged.parent.parent.name=='gliff-fixture-'+nonce.upper() and uuid.UUID(staged.parent.name)
                    assert staged.read_bytes()==sample.read_bytes(); staged.unlink(); staged.parent.rmdir(); staged.parent.parent.rmdir()
                elif mode=='png':assert received.stdout.startswith(b'\x89PNG') and int.from_bytes(received.stdout[16:20],'big')==2
                else:assert received.stdout==b'<b>hello</b>'
                print(host,mode,'Linux -> Mac passed',flush=True);time.sleep(.95)
                assert board(dict(files='file',rich='html',png='png')[mode],P('assets/GliffMac.png') if mode=='png' else reply).returncode==0
                assert client.wait(timeout=16)==0
                print(host,mode,'Mac -> Linux passed',flush=True);break
            time.sleep(.12)
        else:raise TimeoutError('no test offer')
        assert received.returncode==0 and client.returncode==0
    finally:
        for child in (client,worker):
            if child.poll() is None:child.terminate();child.wait(timeout=5)
        board('clear')
