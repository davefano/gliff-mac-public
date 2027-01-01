# Contributing

Use an Apple Silicon Mac with the toolchain in the README. Keep stock Gliff compatibility, separate view-only and control authorization, and preserve a working mirror fallback that the user selects explicitly. Do not add machine-specific access shortcuts. Describe the viewer version, mode, expected behavior and sanitized test results in a pull request.

## Local checks

Run from the repository root with Python 3, FFmpeg (including ffprobe) and OpenSSH installed. These checks do not require an invitation or a real viewer. The clipboard fixture uses a separate named pasteboard.

```sh
blood --frozen test
blood --frozen check
blood --frozen lint
./build.sh
python3 -m venv .build/venv
.build/venv/bin/python -m pip install cbor2
./tests/menu.sh
./tests/pairing.sh
python3 tests/mcp.py
python3 tests/client_setup.py
python3 tests/launcher.py
python3 tests/reconnect.py
bash tests/audio.sh
clang -std=c23 -fobjc-arc tests/transfer-board.m -framework AppKit -o .build/transfer-board
.build/venv/bin/python tests/transfers.py '.build/Gliff Mac.app/Contents/MacOS/GliffMac'
.build/venv/bin/python tests/congestion.py
clang -std=c23 -fobjc-arc tests/board.m -framework AppKit -o .build/board
.build/venv/bin/python tests/clipboard.py '.build/Gliff Mac.app/Contents/MacOS/GliffMac'
.build/venv/bin/python tests/smoke.py
```

`tests/video.py` measures host timestamps with controlled ACK delay. `tests/mirror_detail.py BASELINE CANDIDATE` compares decoded synthetic contrast, not actual text readability. `tests/virtual-lifecycle.m` creates real displays; run only on an idle test Mac. `tests/virtual_live.py` requires a running installed host, Virtual Display enabled, Keep Initial Resolution disabled and a fresh **View Only** invitation. It consumes the invitation. Do not use real screen content as a fixture.

## Distribution

Use a clean build directory. Local builds use an ad-hoc signature. For your own signed distribution, review `packaging/notarize.sh` and `packaging/dmg.sh` first. These require your own Developer ID, Apple notarization credentials, Xcode tools and `uvx`; they upload artifacts to Apple. Never commit signing credentials. A signed bundle identifies its signer. Publish a verified Team ID separately for administrators using the Linux management commands. Keep licenses and notices with the app.
