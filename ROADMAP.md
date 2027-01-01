# 0.9 · Seamless

Work on `feature/seamless-09`. Check items only after their stated tests pass. Record limitations and separate synthetic from live results. Keep stock Linux Gliff, H.264 fallback, one-shot view-only and signed device consent. No clipboard, audio or file access by default. Never send real clipboard data as fixtures.

- [x] Clipboard: explicitly signed rich mode, PNG and formatted text with safe fallback, bounded chunks and acknowledgments. Verify round trips on a named test pasteboard, rejection, cancellation, stale offers, and legacy text isolation.
- [x] Files: opt-in Finder and Linux transfers. Private staging, limits, filename and link checks, cleanup and no overwrites. Verify synthetic transfers in both directions, malformed offers and interruptions.
- [x] Audio: opt-in system audio only, no microphone, separate authenticated stream if needed. Test formats, backpressure and disconnect, distinguish real playback from synthetic checks.
- [x] Input: modifier mapping, smooth scrolling and cursor shapes. Test mappings, scale, cursor fallback, release and control vs view-only boundaries.
- [ ] Display: per-device preferences and defaults. Test isolation, revocation, virtual display lifecycle and mirror behavior.
- [x] Video: check stock HEVC compatibility, tune adaptive quality. Compare frame pacing, redraw, detail and congestion recovery against baseline.
- [x] Reconnect: bounded retry after transport loss with fresh authentication; never reopen intentionally closed or revoked sessions. Simulate failures.
- [x] Polish: Melt artwork, simpler pairing, connection quality and troubleshooting. Test menu, launchers, diagnostics and agent integration.
- [x] Source candidate checks: frozen Blood tests/check/lint/build, native and Python tests, isolated stock viewers, privacy and license scan, documented compatibility and rollback. No updates over active sessions. No private identities in public artifacts.

## Evidence

- `tests/transfers.py` verified PNG, limited HTML formatting, 570,013-byte multi-chunk transfer, malformed input, stale copy, incorrect ACK and size mismatch. `tests/clip-file.m` verified file staging protections. Legacy text fixtures passed.
- Stock Gliff 0.5.1 and 0.4.3 under isolated Sway transferred PNG, HTML and one regular file both ways to a UUID pasteboard. An early HTML fixture missed the return paste; traced retries and repeat runs with a longer keyboard-focus interval passed. No general clipboard or real user files used.
- `tests/input-options.m` and offscreen menu tests passed six modifier layouts, fractional scroll and defaults. Live input feel remains to check.
- Codec review: stock 0.5.1 and 0.5.3 advertise H.264 only; do not send HEVC.

- Frozen Blood 0.0.28: 11/11 tests, check, lint and app build passed. Offscreen menu, signed pairing, CLI/MCP, setup, launcher, agent and synthetic audio tests passed. A buffered hello with a closed peer is rejected. Synthetic audio checks include partial SSH failure, stalled output and terminating a stand-in process via Stop Audio and Stop Sharing.
- Both Linux viewers passed isolated clipboard round trips again after consent and staging changes. Both inherited the retry permission; seven simulated retry tests and the Linux pairing-command fixture passed. This does not establish real Wi-Fi recovery.
- Synthetic H.264: 480/480 candidate frames across two Linux decoders, no bad or frozen frames. At simulated 180 ms ACK delay, first 30 frames took 638 ms on the baseline and 636 ms on the candidate (one trial, not a speedup claim). Checker contrast was unchanged. Congestion test: 60 → 30 → 15 → 30 → 60 FPS caps, 289 frames decoded, fixed dimensions.
- Offscreen display selection, overrides, geometry and cursor rasterization passed. **Before stable:** validate the matching app and helpers on an idle Mac with local permission approval. Check device revocation and display restoration, cursor transitions, scrolling and modifier feel, real system audio playback and shutdown on viewer exit, sleep and actual network loss. Do not replace a running host for these checks.

## 0.9.1 · Frictionless development build

- [x] Linux-initiated signed requests with default-off Mac preference, fresh six-digit comparison, two-minute approval deadline, cooldown, single active request and a post-approval trust check. Manual invitations retained.
- [x] Mac onboarding checklist, login option, helper conflict protection and checksum-verified installer. Linux manager with local discovery, search, cancellation and per-device launcher integration.
- [x] Two Linux hosts independently completed isolated code comparison with the Mac host fixture. Both passed disposable installer tests and GTK/Sway UI tests using a simulated adapter. Mac bridge and offscreen setup checks passed.
- [ ] Before rollout: confirm real permission prompts, decline, approval, viewer launch and revocation on an idle test pair. No in-place upgrades or published release implied.
