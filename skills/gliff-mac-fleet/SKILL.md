---
name: gliff-mac-fleet
description: Audit Gliff Mac readiness across an approved list of Macs from Linux and summarize per-host blockers.
---

For source builds, install locally using the README and use Mac-side diagnostics. Linux `setup`, `update` and `doctor` require a separately verified Developer ID distribution and an explicit `GLIFF_MAC_TEAM_ID` pin. Never guess a team ID or disable signature checks.

Ask for the explicit host list, intended Linux viewer and scope. Use only existing, verified SSH aliases. Skip excluded or dormant machines; do not discover additional hosts, accept new host keys or modify SSH configuration.

1. On the intended Linux viewer, run `gliff-mac check HOST` once per approved alias. Keep results separate: trust is specific to the viewer and target. A successful check does not prove display capture or input works.
2. For failures, use `gliff-mac doctor HOST` if authorized. Stop on identity mismatches. Mark unreachable or unverified hosts as unknown rather than unpaired.
3. If local Mac checks are in scope, use the installed app executable (for example `"/Applications/Gliff Mac.app/Contents/MacOS/GliffMac" status --json`) and its `permissions` or `doctor` subcommand. Leave untested fields unknown. Do not collect raw device inventories.
4. Report a compact table: approved alias, reachability, trust, capture/input readiness, next human action. Omit credentials, key material, device identifiers and raw logs.

An audit does not authorize setup, pairing, trust changes, viewing, clipboard sharing or restarts. Handle remediation one approved host at a time; fingerprint comparison and permission grants stay with the human operator.
