---
name: gliff-mac-troubleshoot
description: Diagnose Gliff Mac connection, trust, capture, remote input and clipboard problems without starting a session.
---

For source builds, install locally using the README and use Mac-side diagnostics. Linux `setup`, `update` and `doctor` require a separately verified Developer ID distribution and an explicit `GLIFF_MAC_TEAM_ID` pin. Never guess a team ID or disable signature checks.

Identify the failing step and last known working state. Use the actual installed Mac app executable, e.g. `"/Applications/Gliff Mac.app/Contents/MacOS/GliffMac" doctor`. Run `status --json`, `permissions` and `devices` as separate subcommands as needed. On Linux, use `gliff-mac doctor HOST` and `gliff-mac check HOST` for the approved, verified Mac SSH alias. Summarize findings rather than pasting raw outputs.

- **Host unreachable:** confirm the intended machine is awake, logged in and reachable over the expected private network. Check the alias and existing SSH access. Stop on a changed host key; never disable verification.
- **Helper or app missing:** ask the Mac user to open the installed app and inspect Setup & Permissions. Do not replace an existing helper or alter SSH settings.
- **Not trusted or paused:** check the device list and alias. Ask the owner to review the paused state or explicitly authorize a fresh pairing. Never reset trust, delete keys, or approve prompts to make a check pass.
- **Blank display or no input:** check Screen Recording for capture and Accessibility for control. Ask the Mac user to review permissions and reopen the app if prompted, when idle.
- **Clipboard unavailable:** plain text sharing is optional. Do not read clipboard contents or reconnect with sharing enabled as a diagnostic.

Report the failing layer, one next action and who must take it. Repeat the relevant check after remediation. Do not start a viewer or interrupt an active session without explicit approval.
