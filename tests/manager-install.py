"""Test the Mac bundle's Linux install command with disposable files and fake SSH."""
import io,pathlib,re,shlex,subprocess as sp,sys,tarfile
host=sys.argv[1];assert re.fullmatch('[a-zA-Z0-9][a-zA-Z0-9_.-]*',host)
root=pathlib.Path('.build/Gliff Mac.app/Contents/Resources')
buf=io.BytesIO()
with tarfile.open(fileobj=buf,mode='w') as archive:
    for name in ['gliff-client','gliff-manager','install-manager.sh']:
        assert (root/name).is_file() and not (root/name).is_symlink()
        archive.add(root/name,arcname=name)
script=r'''set -eu
umask 077
d=$(mktemp -d /tmp/gliff-installer.XXXXXXXX)
trap 'rm -rf --one-file-system -- "$d"' EXIT
cd "$d"; tar -xf -
export HOME="$d" XDG_DATA_HOME="$d/xdg" PATH="$d:/usr/bin"
cat >ssh <<'FAKE'
#!/bin/bash
set -eu
[[ $* == '-nT -o BatchMode=yes -o StrictHostKeyChecking=yes -- studio ~/.local/bin/gliff-mac --'* ]]
case ${!#} in
 *--client) cat "$HOME/gliff-client";;
 *--manager) if test -e "$HOME/truncate"; then head -c 10 "$HOME/gliff-manager";else cat "$HOME/gliff-manager";fi;;
 *) exit 1;;
esac
FAKE
chmod 700 ssh
run() { bash install-manager.sh <<<"$1"; }
if run '-bad';then exit 1;fi
touch truncate
if run studio;then exit 1;fi
test ! -f .local/bin/gliff-mac;rm truncate
echo keep >.local/bin/gliff-manager
if run studio;then exit 1;fi
grep -qx keep .local/bin/gliff-manager;test ! -e .local/bin/gliff-mac;rm .local/bin/gliff-manager
run studio;run studio
cmp gliff-client .local/bin/gliff-mac;cmp gliff-manager .local/bin/gliff-manager
desktop-file-validate xdg/applications/gliff-manager.desktop
test -z "$(find .local/bin -name '.gliff.*')"
'''
r=sp.run(['ssh','-T','-o','StrictHostKeyChecking=yes','-o','BatchMode=yes','--',host,'bash -c '+shlex.quote(script)],input=buf.getvalue(),capture_output=True,timeout=20)
assert not r.returncode,(r.stdout[-500:],r.stderr[-500:]);print('Installer: invalid alias, truncated download, conflict, clean install, repeated install and desktop validation passed')
