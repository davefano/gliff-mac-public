# System audio from a paired Mac

On a little-endian Linux desktop with Python 3 and `pw-cat` (PipeWire) or
`pacat` (PulseAudio), place the executable `gliff-audio` beside the matching
`gliff-mac` client. Pair the Mac normally first and open a control session with `gliff-mac HOST`. Keep that viewer open. Approve the separate audio request on the Mac. Start playback explicitly:

```sh
gliff-audio HOST
```

Use the same SSH alias as pairing. Start at low volume. Press Ctrl-C to stop.
The companion prefers `pw-cat` when installed and otherwise uses `pacat`.
It uses the default output, not the microphone. It does not install anything,
change the default sink, mute the Mac, or start automatically with a viewer.

**Privacy:** This shares the Mac's system mix, including potentially sensitive
notifications and calls, not just audio from one window. The Mac needs an
active display and existing Screen & System Audio Recording permission for
Gliff Mac (macOS 15+). Protected content may be silent. ScreenCaptureKit uses
a display filter but only an audio output is registered. No screen frames or
microphone samples are sent. Audio is independent of any video session;
closing the viewer does not stop it. There is no A/V synchronization.

## Integration contract

- `gliff-audio` invokes its sibling `gliff-mac audio-stream HOST` with a
  silent, open stdin pipe. Use the existing known-host SSH and paired-device
  signature exchange with the distinct `device-audio` challenge. No new port,
  pairing flow, persistent service, or trust exception. Relay stdout as binary
  only; send errors to stderr. Propagate disconnects and authorization failures.
- Include `native/audio.h` once in the ARC Objective-C host and call
  `static int gliffAudio(void)` only inside the dedicated, authorized worker
  after normal sharing/pause checks. The caller owns supervision and revocation;
  exit the worker on return. It ignores SIGPIPE and makes stdout nonblocking.
  Keep stdin open and silent after authorization; EOF or input ends the pump.
- Wire format: headerless interleaved stereo signed 16-bit little-endian PCM,
  left then right, 48,000 frames/s (192,000 bytes/s before SSH). No text prefix.
  The worker accepts up to 100 ms per callback, replaces stale pending audio,
  and ends on a write stalled for 500 ms. It stops after one hour; reconnect
  explicitly. Discovery and startup each allow five seconds, shutdown two.
  The companion also has a 60-minute plus 30-second wall-clock guard.
- `tests/audio.sh` on macOS builds synthetic CoreMedia tests and runs isolated
  fake relay/player tests. `python3 -I tests/audio.py` runs just the latter.
  Neither opens a real capture stream, connects to a Mac, nor plays audio.
