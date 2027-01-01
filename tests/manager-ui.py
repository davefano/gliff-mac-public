"""Run GTK inside private Sway with a disposable HOME and fake adapter only."""
import base64,pathlib,re,shlex,subprocess as sp,sys
P=pathlib.Path
host=sys.argv[1]; assert re.fullmatch('[a-zA-Z0-9][a-zA-Z0-9_.-]*',host)
script=P('tests/isolated-client.sh').read_text()
s=script[:script.index('cat >"$root/bin/ssh"')]+script[script.index('cat >"$root/test"'):script.index('/usr/bin/gliff')]
s=s.replace('output * mode 1280x720','output * mode 480x500\ndefault_border none')
s+='''base64 -d >gliff-manager <<'ADAPTER'
'''+base64.b64encode(P('client/gliff-manager').read_bytes()).decode()+'''
ADAPTER
cat >gliff-mac <<'STUB'
#!/bin/sh
case "$*" in
 'request studio') echo 'Verification code: 123 456'; sleep 2; touch verified;;
 'studio') test -f verified && touch opened;;
 *) exit 1;;
esac
STUB
chmod 700 gliff-mac gliff-manager
./gliff-manager --install
desktop-file-validate .local/share/applications/gliff-manager.desktop
python3 -I - <<'DRIVER'
import gi,runpy,subprocess,pathlib
gi.require_version('Gtk','3.0')
from gi.repository import Gtk,GLib
m=runpy.run_path('gliff-manager')['gui'];g=m.__globals__
g['discover']=lambda: ({},{'studio':'Tailscale','laptop':'Saved · not verified','office':'SSH alias','mini':'Tailscale'},{'laptop'})
real=g['command']
g['command']=lambda mode,h,c: ['/usr/bin/echo','pair_requests=1 screen=granted accessibility=granted'] if mode=='status' else real(mode,h,c)
def children(w):
    yield w
    if isinstance(w,Gtk.Container):
        for child in w.get_children():yield from children(child)
phase=0
def tick():
    global phase
    window=next(w for w in Gtk.Window.list_toplevels() if w.get_title()=='Gliff Mac')
    widgets=list(children(window))
    if phase==0:
        subprocess.run(['grim','list.png'],check=True)
        box=next(w for w in widgets if isinstance(w,Gtk.ListBox))
        row=next(r for r in box.get_children() if r.host=='studio');box.emit('row-activated',row);phase=1
    elif phase==1:
        btn=next(w for w in widgets if w.get_name()=='primary')
        if btn.get_visible() and btn.get_label()=='Request access': btn.clicked();phase=2
    elif phase==2:
        code=next(w for w in widgets if w.get_name()=='code')
        if code.get_visible() and code.get_text()=='123 456':phase=3
    elif phase==3:
        assert not pathlib.Path('opened').exists()
        subprocess.run(['grim','shot.png'],check=True);phase=4
    return True
GLib.timeout_add(300,tick);GLib.timeout_add_seconds(9,lambda:Gtk.main_quit());m();assert phase==4
DRIVER
for n in {1..20};do test -f opened && exit 0; sleep .1;done;exit 1
TEST
env -i GIO_USE_VFS=local GTK_USE_PORTAL=0 HOME="$root" PATH=/usr/bin XDG_RUNTIME_DIR="$root/run" LANG=C.UTF-8 USER="$(id -un)" timeout 18 dbus-run-session -- bash "$root/test" >"$root/session.log" 2>&1 || { tail -20 "$root/session.log" >&2;exit 1; }
test -f "$root/opened" && tar -C "$root" -cf - shot.png list.png
'''
r=sp.run(['ssh','-T','-o','BatchMode=yes','-o','StrictHostKeyChecking=yes','--',host,'bash -c '+shlex.quote(s)],stdout=sp.PIPE,timeout=30)
import io,tarfile
assert not r.returncode
with tarfile.open(fileobj=io.BytesIO(r.stdout)) as shots:
    for name in ('shot.png','list.png'):
        data=shots.extractfile(name).read();assert data.startswith(b'\x89PNG')
        P('.build/manager-'+name).write_bytes(data)
print('GTK launcher, host selection, request, code and verified launch passed')
