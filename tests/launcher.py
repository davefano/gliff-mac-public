"""Isolated XDG home; no real viewer, SSH, or desktop changes."""
import contextlib, io, os, pathlib, runpy, shutil, subprocess, sys, tempfile, unittest
from unittest.mock import patch
from xml.etree import ElementTree

class Launcher(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory(prefix='Gliff test '); self.addCleanup(tmp.cleanup)
        self.home=pathlib.Path(tmp.name); self.data=self.home/'xdg'; self.bin=self.home/'.local/bin'
        self.bin.mkdir(parents=True); self.app=self.bin/'gliff-mac'
        shutil.copy2('client/gliff-mac',self.app)
        env=patch.dict(os.environ,HOME=str(self.home),XDG_DATA_HOME=str(self.data)); env.start(); self.addCleanup(env.stop)
        os.environ.pop('GLIFF_MAC_TEAM_ID',None)
        self.main=runpy.run_path(str(self.app))['main']; self.entry=self.data/'applications/gliff-mac-mac.desktop'
        self.key=self.home/'.local/share/gliff-mac/mac/device'; self.key.parent.mkdir(parents=True); self.key.touch()
    def test_pair_success_only(self):
        with patch.object(sys,'platform','linux'),patch.dict(self.main.__globals__,exchange=lambda *_:sys.exit(1)):
            with self.assertRaises(SystemExit):self.main(['pair','mac'])
        self.assertFalse(self.entry.exists())
        with patch.object(sys,'platform','linux'),patch.dict(self.main.__globals__,exchange=lambda *_:None):
            self.main(['pair','mac']); self.assertTrue(self.entry.exists())
            self.entry.write_text('mine'); self.main(['pair','mac']); self.assertEqual(self.entry.read_text(),'mine')
    def test_request_verifies_before_shortcut(self):
        calls=[]
        def fail(host,mode):
            calls.append(mode)
            if mode=='device-check': raise SystemExit(1)
        with patch.object(sys,'platform','linux'),patch.dict(self.main.__globals__,exchange=fail):
            with self.assertRaises(SystemExit):self.main(['request','mac'])
        self.assertEqual(calls,['pair-request','device-check']);self.assertFalse(self.entry.exists())
        with patch.object(sys,'platform','linux'),patch.dict(self.main.__globals__,exchange=lambda *_:None):
            self.main(['request','mac']);self.assertTrue(self.entry.exists())
    def test_routes(self):
        self.main(['launcher','mac'])
        ElementTree.parse(self.data/'icons/hicolor/scalable/apps/gliff-mac.svg')
        h,exe='mac',self.app
        entry=self.entry.with_name(f'gliff-mac-{h}.desktop')
        self.assertIn(f'Exec="{exe}" {h}\n',entry.read_text())
        if shutil.which('desktop-file-validate'):subprocess.run(['desktop-file-validate',entry],check=True)
        if sys.platform=='linux':
            from gi.repository import Gio
            item=Gio.DesktopAppInfo.new_from_filename(str(entry)); self.assertTrue(item.should_show())
            self.assertEqual(item.get_name(),'Gliff Mac — '+h.capitalize())
            exe.write_text('#!/bin/sh\nprintf "%s:%s:%s" "${0##*/}" "$#" "$1" > "$HOME/result"\n')
            self.assertTrue(item.launch([],None))
            import time
            for _ in range(80):
                if (self.home/'result').exists() and (self.home/'result').stat().st_size:break
                time.sleep(.025)
            self.assertEqual((self.home/'result').read_text(),f'{exe.name}:1:{h}'); (self.home/'result').unlink()
    def test_check_and_connect_without_pin(self):
        with patch.dict(self.main.__globals__,exchange=lambda *args:args):
            self.assertEqual(self.main(['check','mac']),('mac','device-check'))
        with patch.object(os,'execv') as viewer:
            self.main(['mac'])
            self.assertIn('--no-clipboard',viewer.call_args[0][1])
            self.assertEqual(os.environ['GLIFF_MAC_MODE'],'device-control')
    def test_modes(self):
        with patch.object(os,'execv') as viewer:
            for flag,mode in [('--rich-clipboard','device-rich'),('--files','device-files'),('--with-audio','device-sound'),('--clipboard','device-text'),('--no-clipboard','device-control')]:
                self.main(['mac',flag])
                self.assertEqual(os.environ['GLIFF_MAC_MODE'],mode)
                self.assertEqual('--no-clipboard' in viewer.call_args[0][1],mode in ('device-control','device-sound'))
            with self.assertRaises(SystemExit): self.main(['mac','--files','--clipboard'])
    def test_no_clobber(self):
        self.main(['launcher','mac']); ino=self.entry.stat().st_ino; self.main(['launcher','mac'])
        self.assertEqual(ino,self.entry.stat().st_ino); self.entry.unlink(); self.entry.symlink_to(self.key)
        with self.assertRaises(SystemExit): self.main(['launcher','mac'])
        self.assertEqual(self.key.read_bytes(),b'')
    def test_reject(self):
        for args in [['other'],['mac','--unexpected'],['bad%U'],['x;id'],['mac','--clipboard']]:
            with self.assertRaises(SystemExit): self.main(['launcher',*args])
        self.assertFalse(self.data.exists())

if __name__=='__main__':
    with contextlib.redirect_stdout(io.StringIO()): unittest.main()
