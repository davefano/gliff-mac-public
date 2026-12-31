"""Compare a synthetic detail patch at the same displayed size, without capture."""
import os, signal, statistics, struct, subprocess as sp, sys
import cbor2


def measure(binary):
    p = sp.Popen([binary, '--stdio'], env=dict(os.environ, GLIFF_TEST_DETAIL='1'),
                 stdin=sp.PIPE, stdout=sp.PIPE)

    def send(msg):
        body = cbor2.dumps(msg)
        p.stdin.write(struct.pack('<II', len(body), 0) + body)
        p.stdin.flush()

    try:
        send([0, [1, 'detail', [[1], 1920, 1080, [2], []]]])
        send([1, [1440, 810, 1.0]])
        frames = []
        while len(frames) < 30:
            n, m = struct.unpack('<II', p.stdout.read(8))
            assert 0 < n < 4096 and m <= 8388608
            tag, fields = cbor2.loads(p.stdout.read(n))
            data = p.stdout.read(m)
            if tag == 1:
                width = fields[3]
                frames.clear()
            elif tag == 2:
                assert frames or fields[2]
                send([6, [fields[0], 0]])
                frames.append(data)
        send([12, []])
        p.communicate(timeout=4)
        assert p.returncode == 0
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
    # Patch stays clear of the moving stripe for the first 30 frames.
    pixels = sp.check_output(['ffmpeg', '-v', 'error', '-xerror', '-f', 'h264', '-i', 'pipe:0',
                              '-vf', 'scale=1440:810:flags=bilinear,crop=360:168:60:60,format=gray',
                              '-f', 'rawvideo', 'pipe:1'], input=b''.join(frames), timeout=10)
    assert len(pixels) == 30 * 360 * 168
    print(f'{binary}: stream width={width}, checker contrast={statistics.pstdev(pixels):.2f}')


if __name__ == '__main__':
    signal.alarm(45)
    if len(sys.argv) != 3:
        sys.exit('usage: mirror_detail.py BASELINE CANDIDATE')
    for path in sys.argv[1:]:
        measure(path)
