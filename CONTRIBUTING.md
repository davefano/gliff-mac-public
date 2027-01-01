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

## Connection manager and pairing checks

After building, run `tests/menu.sh`, `tests/pairing.sh`, `python3 tests/bridge091.py`, `python3 tests/launcher.py` and `python3 tests/manager.py`. These use isolated files, synthetic prompts or temporary keys, not real approvals. For an explicitly authorized Linux fixture with Sway, GTK 3, Python GObject, grim, GNU coreutils, desktop-file-utils and OpenSSH:

```sh
python3 tests/pair-linux.py HOST
python3 tests/manager-install.py HOST
python3 tests/manager-ui.py HOST
```

The first runs the Linux adapter over a dedicated SSH stream against a temporary Mac socketpair host. The others use fake SSH or adapter responses under disposable homes. They do not test real on-screen Mac approval. Before release, test an idle Mac with the matching installed bundle and helper: compare codes, decline once, verify cancellation, approve a fresh request, verify launch, close the viewer, forget the device and check that saved credentials alone cannot reconnect.

## Setup skill

Edit the portable `SKILL.md` at the repository root. Run `cp SKILL.md skills/gliff-mac/SKILL.md` from the source root, then `./build.sh` and `python3 tests/skill.py`. Both files must be regular files: the app installer intentionally refuses symbolic links. The build checks equality. Keep the guide useful when passed alone, and test any shell changes with temporary homes only.
