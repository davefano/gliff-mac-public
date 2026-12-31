"""Stock Gliff running in an isolated headless Sway; no general clipboard."""
import os, pathlib, shlex, subprocess as sp, sys, time, uuid

env=dict(os.environ,GLIFF_TEST_UUID=str(uuid.uuid4()))
script=pathlib.Path('tests/isolated-client.sh').read_text()
def board(action):
    return sp.run(['.build/board',action],env=env,timeout=3).returncode

worker=sp.Popen([sys.argv[1],'--stdio','--test-text'],env=env,stdin=sp.PIPE,stdout=sp.PIPE)
try:
    client=sp.Popen(['ssh','-T','-o','BatchMode=yes','--',sys.argv[2],'bash -c '+shlex.quote(script)],stdin=worker.stdout,stdout=worker.stdin)
    worker.stdout.close();worker.stdin.close()
    verified=False
    try:
        for _ in range(80):
            if client.poll() is not None or worker.poll() is not None:
                print("early exit",client.poll(),worker.poll());break
            if board('check')==0:
                print('isolated pasteboard Linux -> Mac verified',flush=True)
                time.sleep(.75)  # allow the isolated keyboard to focus the GTK surface
                assert board('write')==0
                assert client.wait(timeout=13)==0
                verified=True
                break
            time.sleep(.12)
        else: raise TimeoutError('no Linux selection')
        assert client.wait(timeout=22)==0 and verified
    finally:
        if client.poll() is None: client.terminate();client.wait(timeout=4)
finally:
    if worker.poll() is None: worker.terminate();worker.wait(timeout=4)
    board('clear')
