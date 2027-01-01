---
name: gliff-mac
description: Set up Gliff Mac, pair a Linux viewer over verified SSH, or connect to a paired Mac with explicit consent.
---

For source builds, install locally using the README and use Mac-side diagnostics. Linux `setup`, `update` and `doctor` require a separately verified Developer ID distribution and an explicit `GLIFF_MAC_TEAM_ID` pin. Never guess a team ID or disable signature checks.

Confirm which machine is the Mac host, which is the Linux viewer, and the requested access. `HOST` means the user's existing, host-key-verified SSH alias for the logged-in Mac account. Do not enable Remote Login, change SSH trust or grant permissions yourself.

For a fresh Mac, use `gliff-mac setup HOST --dmg FILE --json` on Linux with an explicitly authorized, notarized release file. For an approved upgrade, use `gliff-mac update HOST --dmg FILE --json` only after the user has closed the Mac app and all viewers. Preserve the reported rollback path, reopen the app, and verify status. If only diagnosing, use `gliff-mac doctor HOST --json`; do not run setup or update.

1. On the Mac, use the installed app executable (for example, `"/Applications/Gliff Mac.app/Contents/MacOS/GliffMac" status --json`). Use `permissions` for permission diagnostics. Have the person at the Mac open Setup & Permissions, approve Screen Recording and install the SSH helper. Accessibility is for keyboard and mouse control. Follow macOS restart prompts.
2. On Linux, with authorization to set up this viewer, run `gliff-mac check HOST`. If already trusted, skip pairing.
3. For a new pairing with incoming requests enabled, have the user select the Mac in the Linux manager and compare all six digits locally before approval. Do not relay codes. Otherwise have the Mac user start pairing in the menu bar. Run `gliff-mac pair HOST` on Linux. The person must compare the full fingerprints on both devices and choose Trust Device only on an exact match. Stop on a mismatch or timeout. Recheck with `gliff-mac check HOST` before connecting.
4. Only when the user requests a control session, run `gliff-mac HOST`. This is not view-only. Add `--clipboard` only with separate consent for bidirectional plain text; existing text may transfer. Close the viewer to disconnect. The Mac user can stop sharing from the menu bar.

Never request or relay passwords, keys, clipboard text, screen contents or pairing material. Installing a skill or configuring MCP is not permission to connect.
