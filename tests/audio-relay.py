"""Exercise the real adapter with synthetic PCM and an unread output pipe."""
import subprocess as sp, sys
code='''import runpy,subprocess as sp,sys
proc=sp.Popen([sys.executable,'-c',sys.argv[1]],stdin=sp.PIPE,stdout=sp.PIPE)
try: runpy.run_path('client/gliff-mac')['relay'](proc,True)
finally:
    if proc.poll() is None: proc.kill()
    proc.wait()
'''
for child,expected in [("import os;os.write(1,b'abcd');os._exit(255)",b'transport failed'),("import os;os.write(1,b'x'*8388608)",b'player stalled')]:
    with sp.Popen([sys.executable,'-c',code,child],stdin=sp.PIPE,stdout=sp.PIPE,stderr=sp.PIPE) as p:
        try: assert p.wait(timeout=7)!=0 and expected in p.stderr.read()
        finally:
            if p.poll() is None: p.kill()
print('Partial PCM transport failure and stalled output passed')
