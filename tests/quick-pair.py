"""Test the exact menu command in a temporary HOME with a fake SSH transport."""
import json, os, pathlib, subprocess as sp, tempfile, sys
if sys.platform != "linux":
    print("Skip: Linux installer requires GNU ln")
    sys.exit(0)
P=pathlib.Path
line=next(x for x in P('native/devices.h').read_text().splitlines() if 'NSString *cmd=@' in x)
cmd=json.loads(line.split('cmd=@')[1][:-1])
with tempfile.TemporaryDirectory() as d:
    home=P(d); stub=home/'ssh'; adapter=home/'.local/bin/gliff-mac'
    stub.write_text("""#!/bin/sh
set -eu
test "$*" = '-o BatchMode=yes -o StrictHostKeyChecking=yes -- mac ~/.local/bin/gliff-mac --client'
cat <<'END'
#!/bin/sh
printf '%s' "$*" > "$HOME/result"
END
""");stub.chmod(0o700)
    def run(alias):
        return sp.run(['/bin/bash','-c',cmd],env=dict(HOME=d, PATH=d+':/usr/bin:/bin'),input=alias,text=True,capture_output=True,timeout=5)
    for alias in ['', '-bad', 'x;echo', 'one two']:
        assert run(alias+'\n').returncode and not adapter.exists()
    result=run('mac\n')
    assert result.returncode==0, result.stderr
    assert (home/'result').read_text()=='pair mac'
    before=adapter.stat().st_ino
    assert run('mac\n').returncode and adapter.stat().st_ino==before
    assert not list(adapter.parent.glob('.gliff.*'))
print('One-command pairing, alias restrictions, cleanup and no overwrite passed')
