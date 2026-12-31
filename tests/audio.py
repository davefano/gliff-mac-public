"""Only temporary fake executables are on PATH; no SSH or playback."""
import pathlib, shutil, subprocess as sp, sys, tempfile

with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    companion = root / 'gliff-audio'
    shutil.copy(pathlib.Path(__file__).resolve().parents[1]/'client/gliff-audio', companion)
    def fake(name, body):
        file = root/name
        file.write_text('#!' + sys.executable + '\nimport sys, pathlib, os\n' + body)
        file.chmod(0o700)
    def run(host='mac'):
        return sp.run([sys.executable, '-I', companion, host], cwd=root, env={'PATH':tmp},
                      capture_output=True, timeout=8)
    assert run().returncode != 0
    fake('gliff-mac', '''assert sys.argv[1:] == ['audio-stream', 'mac']
os.write(1, bytes(range(256))*16)
''')
    player = '''pathlib.Path('args').write_text(' '.join(sys.argv))
pathlib.Path('pcm').write_bytes(sys.stdin.buffer.read())
'''
    for name, fmt in [('pacat','s16le'), ('pw-cat','s16')]:
        fake(name, player)
        result = run()
        assert result.returncode == 0, result.stderr
        assert (root/'pcm').read_bytes() == bytes(range(256))*16
        args = (root/'args').read_text().split()
        assert pathlib.Path(args[0]).name == name
        assert {'--playback','--rate=48000','--channels=2','--format='+fmt} <= set(args)
    assert run('mac;bad').returncode == 2
    fake('gliff-mac', 'sys.exit(1)')
    assert run().returncode != 0
    fake('gliff-mac', '''assert sys.stdin.buffer.read() == b''
pathlib.Path('closed').touch()
''')
    fake('pw-cat', 'sys.exit(1)')
    assert run().returncode != 0 and (root/'closed').exists()
print('Offline companion tests passed.')
