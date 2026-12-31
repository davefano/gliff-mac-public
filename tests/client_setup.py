"""Run with python3 tests/client_setup.py. No real SSH, app, mount or keychain."""
import contextlib, io, json, os, pathlib, runpy, shlex, shutil, subprocess, tempfile, unittest
from unittest import mock

client=runpy.run_path(str(pathlib.Path(__file__).resolve().parents[1]/'client/gliff-mac'))
run=subprocess.run


class Setup(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory(); self.addCleanup(tmp.cleanup)
        self.home=pathlib.Path(tmp.name); self.bin=self.home/'bin'; self.bin.mkdir()
        pin=mock.patch.dict(os.environ,GLIFF_MAC_TEAM_ID='TEST123456')
        pin.start(); self.addCleanup(pin.stop)
        root=mock.patch.dict(client['main'].__globals__,ROOT=self.home/'devices')
        root.start(); self.addCleanup(root.stop)
        self.app=self.home/'Applications/Gliff Mac.app'
        self.helper=self.home/'.local/bin/gliff-mac'
        self.image=self.home/'a ; bad name.dmg'; self.image.write_bytes(b'release')
        self.env=dict(HOME=str(self.home),PATH='/usr/bin:/bin',LOG=str(self.home/'log'),REPORT='{"ready_for_control":true}')
        self.bundle=self.home/'release/Gliff Mac.app'
        for sub in ['MacOS/GliffMac','Resources/gliff-mac']:
            f=self.bundle/'Contents'/sub; f.parent.mkdir(parents=True)
            f.write_text('''#!/bin/bash
echo "$*" >> "$LOG"
case "$*" in
  'doctor --json') echo "${REPORT:-}";;
  --status) echo 'session=idle';;
  *) exit 1;;
esac
'''); f.chmod(0o755)
        (self.bundle/'Contents/Info.plist').write_text('15')
        for name,body in {
            'stat':'echo fixture-no-console', 'uname':'echo Darwin', 'pgrep':'[[ ${BUSY:-} == yes ]]',
            'codesign':'''[[ "$*" == *TEST123456* && ${REJECT:-} != signature ]] || exit 1
if [[ "$*" != *.dmg ]]; then [[ "$*" == *org.gliffmac.host* ]]; fi''',
            'spctl':'[[ "$*" != *"type ${REJECT:-none}"* ]]',
            'plutil':'''case $2 in
CFBundleIdentifier) echo "${ID:-org.gliffmac.host}";;
CFBundleExecutable) echo GliffMac;;
CFBundleVersion) cat "$6";;
CFBundleShortVersionString) echo "${VERSION:-0.7.0}";;
esac''',
            'hdiutil':'''case $1 in
verify) [[ $(cat "$2") == release ]];;
attach) cp -R "$HOME/release/Gliff Mac.app" "$6/";;
detach) rm -rf "$2/Gliff Mac.app";;
esac''',
            'ditto':'cp -R "$1" "$2"',
            'mv':'''if [[ ${FAIL_MOVE:-} == yes && $2 == */.gliff-install.*/Gliff\\ Mac.app ]]; then exit 1; fi
exec /bin/mv "$@"''',
        }.items():
            f=self.bin/name; f.write_text('#!/bin/bash\necho "${0##*/} $*" >> "$LOG"\n'+body+'\n'); f.chmod(0o755)

    def ssh(self,argv,**kwargs):
        self.assertEqual(argv[:-1],client['SSH']+['mac'])
        self.assertIn('StrictHostKeyChecking=yes',argv); self.assertIn('BatchMode=yes',argv)
        self.assertNotIn(str(self.image),argv[-1])
        cmd=shlex.split(argv[-1]); self.assertEqual(cmd[:2],['/bin/bash','-c'])
        cmd[2]=cmd[2].replace('export PATH=', 'export PATH="${HOME}/bin":').replace("systemapp='/Applications/Gliff Mac.app'",'systemapp="$HOME/system/Gliff Mac.app"')
        self.assertIn('systemapp="$HOME/system/',cmd[2]); self.assertIn('export PATH="${HOME}/bin":',cmd[2])
        return run(cmd,env=self.env,**kwargs)

    def call(self,mode,*args,ok=True):
        out=io.StringIO()
        with mock.patch.object(subprocess,'run',self.ssh), contextlib.redirect_stdout(out):
            try: client['main']([mode,'mac','--json',*map(str,args)])
            except SystemExit as e: self.assertEqual(e.code,1); self.assertFalse(ok,out.getvalue())
        data=json.loads(out.getvalue()); self.assertEqual(data['ok'],ok,data); return data

    def install(self):
        shutil.copytree(self.bundle,self.app); (self.app/'Contents/Info.plist').write_text('14')

    def test_fresh_repeat_and_doctor(self):
        result=self.call('setup','--dmg',self.image)
        self.assertEqual(result['helper'],'installed'); self.assertTrue(result['doctor']['ready_for_control'])
        inode=self.helper.stat().st_ino
        self.assertEqual(self.call('setup')['helper'],'ready')
        self.assertEqual(self.call('doctor')['status'],'session=idle')
        self.assertEqual(self.helper.stat().st_ino,inode)
        self.assertNotIn('pair --stdio',(self.home/'log').read_text())

    def test_not_ready(self):
        self.install(); self.call('setup')
        self.env['REPORT']='{"ready_for_control":false,"steps":["Review permissions"]}'
        self.assertIn('Review permissions',self.call('doctor',ok=False)['next'])

    def test_read_only_and_old_version(self):
        self.call('doctor',ok=False); self.assertFalse(self.app.parent.exists())
        self.install(); self.env['VERSION']='0.6.2'
        self.assertNotIn('doctor',self.call('doctor',ok=False)); self.assertFalse(self.helper.parent.exists())
        self.assertNotIn('doctor --json',(self.home/'log').read_text())

    def test_rejections(self):
        for rejection in ('signature','open','execute'):
            self.env['REJECT']=rejection; self.call('setup','--dmg',self.image,ok=False)
            self.assertFalse(self.app.exists()); self.assertFalse(self.helper.exists())
        self.env.update(REJECT='',ID='org.gliffmac.host.other')
        self.call('setup','--dmg',self.image,ok=False)
        self.assertNotIn('doctor --json',(self.home/'log').read_text())

    def test_conflict(self):
        self.install(); self.helper.parent.mkdir(parents=True); self.helper.write_text('unknown')
        self.assertEqual(self.call('setup',ok=False)['helper'],'conflict')
        self.assertEqual(self.helper.read_text(),'unknown')
        self.helper.unlink(); self.helper.symlink_to(self.home/'missing')
        self.call('setup',ok=False); self.assertFalse((self.home/'missing').exists())

    def test_update(self):
        self.install(); self.env['BUSY']='yes'
        self.call('update','--dmg',self.image,ok=False)
        self.env.update(BUSY='no',FAIL_MOVE='yes')
        self.call('update','--dmg',self.image,ok=False)
        self.assertEqual((self.app/'Contents/Info.plist').read_text(),'14')
        self.env['FAIL_MOVE']='no'
        result=self.call('update','--dmg',self.image)
        self.assertEqual((pathlib.Path(result['rollback'])/'Contents/Info.plist').read_text(),'14')
        self.assertEqual((self.app/'Contents/Info.plist').read_text(),'15')
        self.call('update','--dmg',self.image,ok=False)

    def test_update_helper(self):
        self.install(); self.call('setup')
        new=self.bundle/'Contents/Resources/gliff-mac'
        new.write_text(new.read_text()+'# updated\n')
        result=self.call('update','--dmg',self.image)
        self.assertEqual(result['helper'],'updated')
        self.assertEqual(self.helper.read_bytes(),new.read_bytes())

    def test_custom_helper_blocks_update(self):
        self.install(); self.call('setup'); self.helper.write_text('custom')
        self.call('update','--dmg',self.image,ok=False)
        self.assertEqual(self.helper.read_text(),'custom')
        self.assertEqual((self.app/'Contents/Info.plist').read_text(),'14')

    def test_pin_required_before_ssh(self):
        with mock.patch.object(subprocess,'run') as ssh:
            for pin in (None,'','test123456','TEST12345','TEST1234567','TEST1234;x','TEST123456\n'):
                if pin is None: os.environ.pop('GLIFF_MAC_TEAM_ID',None)
                else: os.environ['GLIFF_MAC_TEAM_ID']=pin
                for args in (['setup'],['doctor'],['update','--dmg',str(self.image)]):
                    out=io.StringIO()
                    with contextlib.redirect_stdout(out), self.assertRaises(SystemExit):
                        client['main']([args[0],'mac','--json',*args[1:]])
                    self.assertIn('GLIFF_MAC_TEAM_ID',json.loads(out.getvalue())['error'])
            ssh.assert_not_called()

    def test_wrong_pin(self):
        os.environ['GLIFF_MAC_TEAM_ID']='OTHER12345'
        self.call('setup','--dmg',self.image,ok=False)
        self.assertFalse(self.app.exists())
        self.install(); self.call('doctor',ok=False)
        self.assertNotIn('doctor --json',(self.home/'log').read_text())

    def test_bad_alias(self):
        with mock.patch.object(subprocess,'run') as ssh,self.assertRaises(SystemExit):
            client['main'](['setup','mac;id'])
        ssh.assert_not_called()


if __name__=='__main__': unittest.main()
