"""Run from repo root. No GI, peer traffic, actual viewer or desktop required."""
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess as sp
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch


class Manager(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix='Gliff manager ')
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name)
        self.data = self.home/'xdg'
        env = patch.dict(os.environ, HOME=str(self.home), XDG_DATA_HOME=str(self.data))
        env.start()
        self.addCleanup(env.stop)
        self.exe = self.home/'gliff-manager'
        shutil.copy2('client/gliff-manager', self.exe)
        self.exe.chmod(0o700)
        self.client = self.home/'gliff-mac'
        self.client.touch(mode=0o700)
        self.m = runpy.run_path(str(self.exe))

    def test_discovery(self):
        (self.home/'.ssh').mkdir()
        (self.home/'.ssh/config').write_text('''Host * !bad mac-? -option
Host=studio "second" # comment
    HostName studio.local
    User alice
    IdentityFile ~/.ssh/fleet
    Port 2222
    ProxyCommand touch unsafe
Match exec "touch unsafe"
    User ignored
Include extra
Host other
    HostName %h.example.com
    IdentityFile $(touch unsafe)
''')
        key = self.home/'.local/share/gliff-mac/old/device'
        key.parent.mkdir(parents=True)
        key.touch()
        raw = json.dumps({'Peer': {'a': {'OS': 'macOS', 'DNSName': 'air.tail.ts.net.', 'Online': True},
                                  'b': {'OS': 'linux', 'HostName': 'linux'},
                                  'c': {'OS': 'macOS', 'HostName': '-bad'}}})
        with patch.object(sp, 'check_output', return_value=raw) as status, patch.object(sp, 'Popen', side_effect=AssertionError):
            config, rows, saved = self.m['discover']()
        status.assert_called_once_with(['/usr/bin/tailscale', 'status', '--json'], timeout=4,
                                       stdin=sp.DEVNULL, stderr=sp.DEVNULL)
        self.assertEqual(set(rows), {'studio', 'second', 'other', 'air', 'old'})
        self.assertEqual(saved, {'old'})
        self.assertIn('not verified', rows['old'])
        self.assertEqual(config['other'], {})
        self.assertEqual(config['studio'], {'hostname': 'studio.local', 'user': 'alice',
                                            'identityfile': '~/.ssh/fleet', 'port': '2222'})
        cmd = self.m['command']('status', 'studio', config)
        self.assertEqual(cmd[:3], ['/usr/bin/ssh', '-F', '/dev/null'])
        self.assertIn('-oStrictHostKeyChecking=yes', cmd)
        self.assertIn('-oBatchMode=yes', cmd)
        self.assertIn('-ouser=alice', cmd)
        self.assertEqual(cmd[-3:], ['--', 'studio', '~/.local/bin/gliff-mac --status'])
        with patch.object(sp, 'check_output', side_effect=FileNotFoundError):
            self.assertIn('studio', self.m['discover']()[1])

    def test_tailnet_alias(self):
        (self.home/'.ssh').mkdir()
        (self.home/'.ssh/config').write_text('Host studio\n HostName 192.0.2.4\n')
        raw=json.dumps({'Peer':{'a':{'OS':'macOS','HostName':'long-host','Online':True,'TailscaleIPs':['192.0.2.4']}}})
        with patch.object(sp,'check_output',return_value=raw):
            self.assertEqual(self.m['discover']()[1],{'studio':'Tailscale'})

    def test_actions(self):
        for action in ('request', 'check', 'status'):
            for bad in ('', '-V', 'a b', 'a;id', 'a\n', 'a/b', 'me@mac'):
                with self.assertRaises(ValueError):
                    self.m['command'](action, bad, {})
            if action != 'status':
                self.assertEqual(self.m['command'](action, 'air', {}), [str(self.client), action, 'air'])
        ready = self.m['readiness']
        self.assertEqual(ready(0, b'pair_requests=1', False)[1], 'request')
        self.assertEqual(ready(0, b'pair_requests=1', True)[1], 'check')
        self.assertEqual(ready(0, b'version=0.9', True)[1], 'check')
        self.assertIn('Start Pairing', ready(0, b'not_pair_requests=1', False)[0])
        self.assertIn('Enable', ready(0, b'pair_requests=0', False)[0])
        for status in (b'devices_paused=1', b'screen=not-granted', b'accessibility=not-granted'):
            self.assertEqual(ready(0, status+b' pair_requests=1', False)[1], 'status')
        self.assertEqual(ready(255, b'pair_requests=1', False)[1], 'status')

    def test_verified_launch_only(self):
        launch = self.m['open_verified']
        token = threading.Event()
        with patch.object(sp, 'Popen') as viewer:
            for mode in ('request', 'check'):
                self.assertFalse(launch('air', mode, 1, token))
                self.assertFalse(launch('-bad', mode, 0, token))
                self.assertFalse(launch('air', 'status', 0, token))
                viewer.assert_not_called()
                self.assertTrue(launch('air', mode, 0, token))
                viewer.assert_called_once_with([str(self.client), 'air'], start_new_session=True, stdin=sp.DEVNULL)
                viewer.reset_mock()
            token.set()
            self.assertFalse(launch('air', 'request', 0, token))
            viewer.assert_not_called()

    def test_stream_and_cancel(self):
        codes = []
        event = threading.Event()
        def cancel(code):
            codes.append(code)
            event.set()
        fake = "import time; print('Verification code: 123 456', flush=True); time.sleep(30)"
        rc, _ = self.m['run']([sys.executable, '-I', '-c', fake], event, cancel, 3)
        self.assertNotEqual(rc, 0)
        self.assertEqual(codes, ['123 456'])
        fake = "print('Verification code: 123xyz'); print('Verification code: 012 345')"
        rc, _ = self.m['run']([sys.executable, '-I', '-c', fake], threading.Event(), codes.append, 3)
        self.assertEqual(rc, 0)
        self.assertEqual(codes, ['123 456', '012 345'])

    def test_desktop(self):
        apps = self.data/'applications'
        apps.mkdir(parents=True)
        other = apps/'gliff-mac-studio.desktop'
        other.write_text('individual')
        entry = apps/'gliff-manager.desktop'
        install = self.m['install']
        install()
        install()
        self.assertIn(f'Exec="{self.exe}"\n', entry.read_text())
        entry.write_text('custom')
        with self.assertRaises(FileExistsError):
            install()
        self.assertEqual(entry.read_text(), 'custom')
        self.assertEqual(other.read_text(), 'individual')
        entry.unlink()
        entry.symlink_to(other)
        with self.assertRaises(FileExistsError):
            install()
        self.assertEqual(other.read_text(), 'individual')


if __name__ == '__main__':
    unittest.main()
