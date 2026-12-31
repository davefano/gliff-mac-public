# 0.9 · Seamless

Work on `feature/seamless-09`. Check items only after their stated tests pass. Record limitations and separate synthetic from live results. Keep stock Linux Gliff, H.264 fallback, one-shot view-only and signed device consent. No clipboard, audio or file access by default. Never send real clipboard data as fixtures.

- [x] Clipboard: explicitly signed rich mode, PNG and formatted text with safe fallback, bounded chunks and acknowledgments. Verify round trips on a named test pasteboard, rejection, cancellation, stale offers, and legacy text isolation.
- [x] Files: opt-in Finder and Linux transfers. Private staging, limits, filename and link checks, cleanup and no overwrites. Verify synthetic transfers in both directions, malformed offers and interruptions.
- [ ] Audio: opt-in system audio only, no microphone, separate authenticated stream if needed. Test formats, backpressure and disconnect, distinguish real playback from synthetic checks.
- [ ] Input: modifier mapping, smooth scrolling and cursor shapes. Test mappings, scale, cursor fallback, release and control vs view-only boundaries.
- [ ] Display: per-device preferences and defaults. Test isolation, revocation, virtual display lifecycle and mirror behavior.
- [ ] Video: check stock HEVC compatibility, tune adaptive quality. Compare frame pacing, redraw, detail and congestion recovery against baseline.
- [ ] Reconnect: bounded retry after transport loss with fresh authentication; never reopen intentionally closed or revoked sessions. Simulate failures.
- [ ] Polish: Melt artwork, simpler pairing, connection quality and troubleshooting. Test menu, launchers, diagnostics and agent integration.
- [ ] Release gate: frozen Blood tests/check/lint/build, native and Python tests, isolated stock viewers, privacy and license scan, documented compatibility and rollback. No updates over active sessions. No private identities in public artifacts.

## Evidence

- `tests/transfers.py` verified PNG, limited HTML formatting, 570,013-byte multi-chunk transfer, malformed input, stale copy, incorrect ACK and size mismatch. `tests/clip-file.m` verified file staging protections. Legacy text fixtures passed.
- Stock Gliff 0.5.1 and 0.4.3 under isolated Sway transferred PNG, HTML and one regular file both ways to a UUID pasteboard. An early HTML fixture missed the return paste; traced retries and repeat runs with a longer keyboard-focus interval passed. No general clipboard or real user files used.
- `tests/input-options.m` and offscreen menu tests passed six modifier layouts, fractional scroll and defaults. Live input feel remains to check.
- Codec review: stock 0.5.1 and 0.5.3 advertise H.264 only; do not send HEVC.
