"""Check real Gliff process inheritance inside a disposable private Sway session."""
import base64,pathlib,subprocess,shlex,sys,re
host=sys.argv[1];assert re.fullmatch('[a-zA-Z0-9_.-]+',host)
source=base64.b64encode(pathlib.Path('client/gliff-mac').read_bytes()).decode()
s=pathlib.Path('tests/isolated-client.sh').read_text();s=s[:s.index('cat >"$root/bin/ssh"')]+'''echo '''+source+''' | base64 -d >"$root/adapter"
cat >"$root/bin/ssh" <<'FAKE'
#!/usr/bin/python3 -I
import sys,os,runpy,pathlib
if '-G' in sys.argv: print('stricthostkeychecking yes');sys.exit()
m=runpy.run_path(os.environ['HOME']+'/adapter')
with m['reconnect_attempt']() as probe:
    assert probe is not None
    pathlib.Path(os.environ['HOME']+'/permit').touch()
FAKE
chmod 700 "$root/bin/ssh"
'''+s[s.index('cat >"$root/test"'):];s=s[:s.index('/usr/bin/gliff')]+'''python3 - <<'VIEWER' &
import os,runpy
m=runpy.run_path('adapter')
m['reconnect_viewer'](['gliff','--video','cpu','--no-clipboard','--server-bin','gliff-fixture','fixture'],os.environ)
VIEWER
gui=$!
for n in {1..50};do if test -f permit; then sleep .5;exit 0; fi;sleep .1;done
exit 1
TEST
env -i GIO_USE_VFS=local GTK_USE_PORTAL=0 HOME="$root" PATH="$root/bin:/usr/bin" XDG_RUNTIME_DIR="$root/run" LANG=C.UTF-8 USER="$(id -un)" timeout 12 dbus-run-session -- bash "$root/test" >"$root/session.log" 2>&1 || { tail -8 "$root/session.log" >&2; exit 1; }
test -f "$root/permit" && echo 'stock viewer -> isolated adapter permit: passed'
'''
subprocess.run(['ssh','-T','-o','BatchMode=yes','-o','StrictHostKeyChecking=yes','--',host,'bash -c '+shlex.quote(s)],check=True,timeout=22)
