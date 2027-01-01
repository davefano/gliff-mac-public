"""Exercise documented local helper installs, not live SSH, TCC or trust."""
from pathlib import Path
import os, re, subprocess as sp, tempfile
source = Path('SKILL.md').read_bytes()
for root in (Path('.'), Path('.build/Gliff Mac.app/Contents/Resources')):
    skill = root/'skills/gliff-mac/SKILL.md'
    assert not skill.is_symlink() and skill.read_bytes() == source
blocks = re.findall(r'```bash\n(.*?)```', source.decode(), re.S)
for snippet in blocks:
    sp.run(['/bin/bash', '-n'], input=snippet, text=True, check=True)
for marker, files in [('src="$APP/Contents/Resources/gliff-mac"', ['gliff-mac']),
                      ('for f in gliff-mac gliff-manager;', ['gliff-mac', 'gliff-manager'])]:
    snippet, = [block for block in blocks if marker in block]
    with tempfile.TemporaryDirectory(prefix='Gliff skill ') as d:
        home = Path(d); app = home/'Gliff Mac.app'; dest = home/'.local/bin'
        directory = app/'Contents/Resources' if len(files)==1 else home/'client'
        directory.mkdir(parents=True)
        for name in files:
            (directory/name).write_text('fixture '+name)
        def run():
            return sp.run(['/bin/bash', '-c', snippet], cwd=home,
                          env=dict(HOME=d, APP=str(app), PATH='/usr/bin:/bin'),
                          capture_output=True, timeout=5).returncode
        assert run()==0
        for name in files:
            path = dest/name
            assert path.read_bytes()==(directory/name).read_bytes() and os.access(path,os.X_OK)
            inode=path.stat().st_ino
            assert run()==0 and path.stat().st_ino==inode
        path.write_text('custom')
        assert run()!=0 and path.read_text()=='custom'
        path.unlink(); path.symlink_to(home/'missing')
        assert run()!=0 and path.is_symlink() and not (home/'missing').exists()
print('Root, installable and bundled guide match. Shell syntax, fresh/repeat installs, conflicts and symlinks passed.')
