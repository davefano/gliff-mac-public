"""Generate a synthetic packet fixture and measure the host at a controlled ACK delay."""
import argparse, collections, os, struct, subprocess, time, cbor2, signal

parser = argparse.ArgumentParser()
parser.add_argument('binary')
parser.add_argument('output')
parser.add_argument('--delay', type=int, default=0, help='extra ACK delay in ms')
parser.add_argument('--detail', action='store_true')
parser.add_argument('--frames', type=int, default=120)
a = parser.parse_args()
signal.alarm(45)
env = dict(os.environ, GLIFF_TEST_DETAIL=str(int(a.detail)))
p = subprocess.Popen([a.binary, '--stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, env=env)

def send(msg):
    body = cbor2.dumps(msg)
    p.stdin.write(struct.pack('<II',len(body),0)+body)
    p.stdin.flush()

def get():
    n, m = struct.unpack('<II',p.stdout.read(8))
    assert 0 < n <= 1024 and m <= 8388608
    msg = cbor2.loads(p.stdout.read(n))
    data = p.stdout.read(m)
    assert len(data) == m
    return msg, data

try:
    send([0,[1,'test',[[1],1920,1080,[2],[]]]])
    assert get()[0][0] == 0 and get()[0][0] == 1
    pts, total = [], 0
    # Separate ACK timer: sleeping in the reader would serialize the whole stream.
    import threading
    pending = collections.deque()
    stop = threading.Event()
    def ack():
        while not stop.is_set():
            if pending and pending[0][0] <= time.monotonic():
                send([6,[pending.popleft()[1],0]])
            else:
                stop.wait(.0005)
    thread = threading.Thread(target=ack,daemon=True)
    thread.start()
    with open(a.output,'wb') as out:
        for i in range(1,a.frames+1):
            (tag, fields), data = get()
            assert tag == 2 and fields[0] == i and fields[4] == len(data) and data
            pending.append((time.monotonic()+a.delay/1000,i))
            pts.append(fields[1]); total += len(data)
            out.write(struct.pack('<I',len(data))+data)
    stop.set(); thread.join()
    send([12,[]]); p.communicate(timeout=4)
    assert p.returncode == 0
    first=pts[:30]
    gap=max((b-a for a,b in zip(first,first[1:])),default=0)
    print(f'first_{len(first)}_ms={(first[-1]-first[0])/1000:.1f} max_gap_ms={gap/1000:.1f} {a.binary} delay={a.delay}ms frames={len(pts)} fps={(len(pts)-1)*1e6/(pts[-1]-pts[0]):.2f} bytes={total}')
finally:
    if p.poll() is None:
        p.kill(); p.wait()
