"""Local-only protocol fixtures: no viewer, SSH, display or network."""
import os, pathlib, runpy, struct, subprocess, sys, unittest
from unittest.mock import Mock, patch

source = pathlib.Path(__file__).resolve().parents[1]/'client/gliff-mac'
module = runpy.run_path(str(source))
viewer = module['reconnect_viewer']
attempt = module['reconnect_attempt']
key = module['_RETRY_PIPE']
timeout = b'Timeout, server mac not responding.\r\n'


def wire(body, payload=b''):
    body = bytes.fromhex(body)
    return struct.pack('<II', len(body), len(payload)) + body + payload


bye = wire('820c80')
error = wire('820983190101616d01')
video = wire('8202860102f5818400000a0a18641832', (bye+error).ljust(100, b'x'))
ack = wire('820682011903e8')


class Reconnect(unittest.TestCase):
    def setUp(self):
        r, w = os.pipe()
        os.set_blocking(r, False); os.set_blocking(w, False)
        self.addCleanup(os.close, r)
        self.addCleanup(os.close, w)
        os.write(w, b'\0')
        if sys.platform == 'darwin':
            # Darwin assigns distinct inode numbers to anonymous pipe ends.
            pair = (os.fstat(r).st_ino, os.fstat(w).st_ino)
            original = os.path.samestat
            same = patch.object(os.path, 'samestat', side_effect=lambda a,b: (a.st_ino,b.st_ino) == pair or original(a,b))
            same.start(); self.addCleanup(same.stop)
        self.w = w
        self.env = patch.dict(os.environ, {key: f'{r}:{w}'})
        self.env.start(); self.addCleanup(self.env.stop)
        for name, target in [('sleep', 'time.sleep'), ('ready', 'select.select'), ('poll', 'select.poll')]:
            p = patch(target); setattr(self, name, p.start()); self.addCleanup(p.stop)
        self.ready.return_value = ([], [], [])
        self.poll.return_value.poll.return_value = []

    def loss(self, rc=255, diagnostic=timeout, sent=ack, received=video, end=b''):
        with attempt() as probe:
            command = probe.command(['/usr/bin/ssh','-T','--'])
            self.assertEqual(command[-2:], ['-T','--'])
            pathlib.Path(command[command.index('-E')+1]).write_bytes(diagnostic)
            for server, packet in [(True, received), (False, sent), (True, end)]:
                for i in range(len(packet)):
                    probe.feed(server, packet[i:i+1])
            proc = Mock(); proc.wait.return_value = rc
            probe.remote_eof(proc)

    def denied(self):
        with self.assertRaises(SystemExit), attempt():
            self.fail('unexpected authorization')

    def test_bounded(self):
        for _ in range(4): self.loss()
        self.denied()
        self.assertEqual([c.args[0] for c in self.sleep.call_args_list], [1,2,4])

    def test_terminal(self):
        for case in [dict(rc=0), dict(rc=1), dict(rc=-9), dict(diagnostic=b''),
                     dict(diagnostic=b'Permission denied\n'), dict(diagnostic=timeout+b'other'),
                     dict(received=b''), dict(received=error), dict(sent=b''), dict(sent=ack+bye),
                     dict(end=error), dict(end=video[:-1]), dict(end=error[:7]), dict(end=b'\0'*12)]:
            with self.subTest(case=case):
                self.loss(**case); self.denied()
                os.write(self.w, b'\0')

    def test_user_close(self):
        self.ready.return_value = ([0], [], [])
        self.loss(); self.denied()

    def test_close_during_backoff(self):
        self.loss()
        self.poll.return_value.poll.return_value = [(0, 16)]
        self.denied(); self.denied()

    def test_no_overlap_or_retry_on_rejection(self):
        self.loss()
        with self.assertRaises(RuntimeError), attempt():
            self.denied()
            raise RuntimeError('challenge rejected')
        self.denied()

    def test_opt_in(self):
        del os.environ[key]
        with attempt() as probe: self.assertIsNone(probe)
        for bad in ('', '0:1', '40000:40001', 'bad'):
            os.environ[key] = bad
            self.denied()

    def test_single_viewer(self):
        env = {'GLIFF_MAC_ALIAS':'mac', 'GLIFF_MAC_MODE':'device-control'}
        args = ['gliff','--no-clipboard','--server-bin','gliff-device-control','mac']
        def launch(argv, *, executable, env, pass_fds):
            self.assertEqual(executable, '/usr/bin/gliff')
            self.assertEqual(argv, args)
            self.assertEqual(env[key], ':'.join(map(str, pass_fds)))
            self.assertEqual(env['GLIFF_MAC_MODE'], 'device-control')
            self.assertEqual(os.read(pass_fds[0], 1), b'\0')
            child = unittest.mock.MagicMock(); child.wait.return_value = 255
            return child
        with patch.object(subprocess, 'Popen', side_effect=launch) as start:
            self.assertEqual(viewer(args, env), 255)
            start.assert_called_once()
        self.assertNotIn(key, env)


if __name__ == '__main__': unittest.main()
