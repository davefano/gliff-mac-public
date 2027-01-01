---
name: gliff-mac
description: Install, pair, verify, troubleshoot or upgrade Gliff Mac for remote desktop from Omarchy or Linux to an Apple Silicon Mac over Tailscale and SSH. Use for first setup, a new Mac or viewer, missing shortcuts, matching-code or fingerprint prompts, blank screens, input failures, or a safe rollback. Includes both source and signed builds.
---

# Gliff Mac setup operator

Do the authorized work, not just a walkthrough. Use the user's existing machine access. Resume at the first **unverified** step. If you have access to only one machine, finish the independent work there and give the other operator the smallest exact next action. Speak in terms of the user's machine names, not internal IDs. Do not require MCP, a cloud account, a new relay or a particular agent runtime.

## 1. Establish scope and identity

- Identify the **Linux viewer** and **Mac host**, intended desktop accounts, and what was requested: diagnose, install, pair, connect, update or remove. Use supplied context first. If ambiguous, ask one targeted question. Never infer permission for other machines. A setup request alone does not authorize starting a viewer, permanent trust, login changes or sharing data.
- Work as the desktop users, not root. A third machine can orchestrate, but run viewer checks and pairing **from the actual Linux account**. Keep device keys there. The same filename `gliff-mac` means different programs: Mac SSH bridge vs Linux adapter. Do not swap them or replace `/usr/bin/gliff`.
- `HOST` below is an example variable. Set `HOST=my-mac` on Linux using the user's verified simple SSH alias (letters, digits, dot, underscore, hyphen; start alphanumeric). Use the same spelling throughout. `APP` is a path on the Mac. Shell snippets assume Bash and a trusted working directory. Check each result before proceeding. Do not paste placeholder values into a real config.
- A standalone copy of this guide contains no binaries. Use the user's trusted Gliff Mac checkout, matching release archive or approved signed distribution. If none is available, ask for the project URL or artifact and intended revision, not credentials. Verify provenance, version and available checksums before executing anything. Do not mix private builds, public source builds or unrelated signing identities. Do not silently upgrade to development code.

## 2. Preflight without sharing a screen

**Linux:** inspect only the requested peer. Check the selected device in Tailscale, then compare the effective SSH destination, user and host key with trusted records. The host must be awake, through FileVault and signed in. The paired bridge requires a direct IPv4 connection with both endpoints in `100.64.0.0/10`; a LAN address, VPN jump host or IPv6 can pass SSH but fail pairing.

```bash
/usr/bin/gliff --version
python3 --version
command -v ssh ssh-keygen
ssh -G "$HOST" | grep -E '^(hostname|user|addressfamily|proxyjump|proxycommand) '
ssh -o BatchMode=yes -o StrictHostKeyChecking=yes -o ConnectTimeout=8 -- "$HOST" 'hostname; whoami; stat -f %Su /dev/console; uname -m; sw_vers -productVersion'
```

Expect Apple Silicon (`arm64`), macOS 15+, and SSH user equal to console user. A controller's SSH access does not prove the viewer has access. On missing or changed host keys, wrong account or password prompts, stop that path. Have the owner verify the host key independently and configure key-based SSH and **System Settings → General → Sharing → Remote Login** for the intended account only. Never weaken verification, change SSH trust, expose a public port or collect passwords or private keys.

**Mac:** inspect both possible locations, including symlinks, before writing. Resolve duplicate installs, unknown binaries and custom helpers with the owner. Verify an existing app's provenance before running it.

```bash
for p in "$HOME/Applications/Gliff Mac.app" '/Applications/Gliff Mac.app' "$HOME/.local/bin/gliff-mac"; do
  if test -e "$p" || test -L "$p"; then ls -ld "$p"; fi
done
pgrep -x GliffMac || :
```

For an existing trusted app, set `APP` to the actual bundle and run the Mac checks in §4. If already healthy, skip installation. If `session` is active or unknown, do not quit, update, replace files or restart. Diagnose-only requests stop at read-only checks. Keep diagnostic details local.

## 3. Install the Mac host — choose one path

### A. Public source, no Apple developer account required

On the **Mac**, use the trusted source root. Check `package.blood` for the pinned compiler (0.0.28 for this revision). Check Xcode Command Line Tools with `xcode-select -p`. If missing, guide the user through `xcode-select --install`. Use the matching macOS arm64 release from `https://github.com/anomalyco/blood/releases/tag/v0.0.28` on PATH. For this pin, the release asset is `blood-0.0.28-macos-arm64.tar.gz`. Verify `shasum -a 256 blood-0.0.28-macos-arm64.tar.gz` against the trusted release metadata or `SHA256SUMS.txt` (expected `67037f4b13d6e8eacfd9f320dac2a02f9f6fe393263bed06d02ba281db2d9ee1`). Stop on mismatch. Extract the complete verified archive to a new user-owned directory, keep its support files together and prepend the directory containing `blood` to PATH for this build only. Never use a remote shell installer blindly. Use a clean build directory; preserve any previous artifacts. This is a local ad-hoc build, not notarized.

```bash
blood --version
blood --frozen test && blood --frozen check && blood --frozen lint && ./build.sh
```

Stop on failure. For a **fresh** install only, after verifying there is no running host or existing install, run on the Mac:

```bash
(
  set -eu
  src='.build/Gliff Mac.app'
  dest="$HOME/Applications/Gliff Mac.app"
  for p in "$dest" '/Applications/Gliff Mac.app'; do
    if test -e "$p" || test -L "$p"; then echo 'Existing install: review first'; exit 1; fi
  done
  codesign --verify --deep --strict "$src"
  mkdir -p "$HOME/Applications"
  ditto "$src" "$dest"
  codesign --verify --deep --strict "$dest"
  open "$dest"
)
```

Do not open a build from a disk image, bypass Gatekeeper, remove quarantine or grant TCC programmatically. An ad-hoc signature verifies integrity, not publisher identity. Linux management `doctor HOST`, `setup HOST` and `update HOST` are **not** the source-build path.

### B. Separately distributed signed build

Only use this route with a compatible Linux adapter (§5), an independently verified distribution and the publisher's trusted Team ID. For the public adapter, export `GLIFF_MAC_TEAM_ID` from a trusted source; do not guess it, extract it from an untrusted download or use a placeholder. Its expected bundle ID is `org.gliffmac.host`. On Linux set `DMG` to the verified local notarized image. Choose just the needed command, not all of them:

- Inspect: `~/.local/bin/gliff-mac doctor "$HOST" --json` (a missing app is expected before installation).
- Fresh install: `~/.local/bin/gliff-mac setup "$HOST" --dmg "$DMG" --json`.
- Finish an existing signed installation when authorized: `~/.local/bin/gliff-mac setup "$HOST" --json`.

Stop on a pin, identifier, signature or Gatekeeper failure. Do not fall back to an unsigned install to get past a rejection. Setup success is not proof of permissions or trust.

## 4. Mac setup and human handoff

Set `APP="$HOME/Applications/Gliff Mac.app"` or `APP='/Applications/Gliff Mac.app'` as found. Use the installed executable even before the helper exists:

```bash
EXE="$APP/Contents/MacOS/GliffMac"
"$EXE" --version
"$EXE" doctor --json
"$EXE" permissions --json
```

- If stopped and startup is authorized, `open "$APP"` in the signed-in account. Look for the menu bar icon → **Setup & Permissions**. Check `running`, `session`, `helper_current`, `screen`, `accessibility` and `ready_for_control`. Missing or unknown values are not success.
- Install the bundled helper via **SSH Helper → Install** or, for an authorized fresh setup, run the following on the Mac. Never overwrite a custom file or symlink. Recheck with `doctor`.

```bash
(
  set -eu
  mkdir -p "$HOME/.local/bin"
  src="$APP/Contents/Resources/gliff-mac"; dst="$HOME/.local/bin/gliff-mac"
  test ! -L "$dst"
  if ! test -e "$dst"; then (set -C; umask 077; cat "$src" > "$dst"); chmod 700 "$dst"; fi
  test -f "$dst" && test -x "$dst" && cmp "$src" "$dst"
)
```

- Ask the person at the Mac to approve **Screen Recording** (sometimes **Screen & System Audio Recording**) for video and **Accessibility** only for keyboard/mouse control in **System Settings → Privacy & Security**. Follow macOS reopen prompts when idle. Do not click consent for them. Recheck after they say done. Continue independent Linux prep while waiting.
- **Open at Login** is optional. **Enable Remote Access** on newer builds allows incoming pairing prompts, not SSH or unattended approval. Leave it off unless requested. Turning it off does not revoke existing trust.

## 5. Prepare the Linux viewer and launcher

Use the stock Gliff viewer, Python 3 and OpenSSH. If missing, use the approved distribution package source and normal install policy. On Omarchy, if the configured package channel offers it and package installation is authorized, run `omarchy pkg add gliff` on Linux only, then recheck `/usr/bin/gliff --version`. Do not switch package channels to get it. If unavailable, consult `https://github.com/omacom/gliff` for the approved Linux build route; the Mac runs Gliff Mac, not the upstream Linux server. For the optional graphical manager, verify `python3 -c 'import gi; gi.require_version("Gtk","3.0"); from gi.repository import Gtk'` (Arch packages `gtk3`, `python-gobject`). A non-graphical SSH shell is sufficient for setup, not for opening a viewer.

From the **matching source root on Linux**, install the adapter and, if requested and available, manager. If only the Mac has the source, transfer the matching `client/` files via verified SSH and compare their SHA-256 hashes first. Alternatively, on supported fresh installs, have the user review **Copy Linux Installer** from the trusted Mac setup window and run it in Linux Bash. It installs both tools and the manager shortcut. Do not read their clipboard or execute unknown pasted code.

```bash
(
  set -eu
  mkdir -p "$HOME/.local/bin"
  for f in gliff-mac gliff-manager; do
    if test "$f" = gliff-manager && ! test -f "client/$f"; then continue; fi
    dst="$HOME/.local/bin/$f"
    test ! -L "$dst"
    if ! test -e "$dst"; then (set -C; umask 077; cat "client/$f" > "$dst"); chmod 700 "$dst"; fi
    test -f "$dst" && test -x "$dst" && cmp "client/$f" "$dst"
  done
)
```

For adapter-only setup use just `gliff-mac` in the loop. Stop on conflicts. If the matching manager was requested, run `~/.local/bin/gliff-manager --install`. Validate its `gliff-manager.desktop` under `${XDG_DATA_HOME:-$HOME/.local/share}/applications` using `desktop-file-validate` if available. Existing shortcuts must remain intact.

## 6. Verify or pair without opening a desktop

For view-only use skip this section and use §7. On the actual **Linux viewer**, set `G="$HOME/.local/bin/gliff-mac"`. Run `"$G" check "$HOST"`. Success verifies trust without sharing; skip pairing. A saved key alone is not proof. If unsuccessful, distinguish unpaired from paused, busy, wrong alias, old helper or unreachable. Check `ssh -o BatchMode=yes -o StrictHostKeyChecking=yes -- "$HOST" '~/.local/bin/gliff-mac --status'` for a trusted installed bridge. Do not relay raw output.

If permanent pairing is authorized, explain that trust permits future control and optional plain text. Have the user ready at both screens. Keep comparisons in local UI or private terminals, never in chat, transcripts or logs. If your command output is logged, let the user run the interactive step directly. Use **one** method:

- **Incoming requests** (matching newer tools, `pair_requests=1`): run `"$G" request "$HOST"` in the user's Linux terminal. The user compares all six digits and chooses **Trust Device** on the Mac only for an exact match. The prompt expires after two minutes. The manager's **Request access** also opens the viewer after success; use it only if connection was requested.
- **Manual fallback**: Mac → **Pair New Device → Start Pairing**. Within 90 seconds run `"$G" pair "$HOST"` on Linux. Compare the entire SHA256 fingerprint on both screens before Mac approval. No incoming-request setting needed.

On mismatch, decline and stop. On timeout or a lost reply, run `"$G" check "$HOST"` before another attempt. If it fails, dismiss stale alerts, inspect pause and session state, and await the user's explicit retry. Never silently re-enroll, forget a device, rotate keys or reuse another viewer's key.

After acceptance verify `"$G" check "$HOST"` again. If requested, ensure `"$G" launcher "$HOST"` succeeds and validate `gliff-mac-$HOST.desktop` under the applications directory. Pairing may have already created it. The launcher installer accepts an identical entry and refuses a conflicting one. Preserve customized entries. If the file validates but is invisible, verify the graphical user's `XDG_DATA_HOME`, reopen the launcher, and search for **Gliff Mac** or the alias. Do not restart the desktop, clear caches or launch a remote session just to test a shortcut.

## 7. Connect only when requested

- Control: `"$G" "$HOST"` from the Linux graphical session. No clipboard by default in this adapter. Do not substitute control for view-only.
- View-only: skip permanent pairing. Have the user arm **Allow Next Viewer → View Only** on the Mac, then within 60 seconds run `gliff --video cpu --no-clipboard --server-bin '~/.local/bin/gliff-mac --screen' "$HOST"` with the stock viewer and verified SSH policy. One-shot invitations are not bound to a paired key. Close the window to disconnect.
- Only add separately requested, supported sharing modes. `--clipboard` is text; `--rich-clipboard` includes formatted text and PNG; `--files` is one file up to 16 MiB; `--with-audio` permits one `gliff-audio HOST` stream while the viewer is active. Choose one mode. The last three require separate local approval. Copies may transfer immediately. Never sample real clipboard data, audio or screenshots as a test.
- Virtual display extends the logged-in session; it is not a private desktop. For poor fit, check **Video**, device overrides and Keep Initial Resolution before changing anything. For latency check `"$EXE" performance --json` on the Mac. Do not change shortcuts, resolution or reconnect behavior without a request.

## 8. Recovery, updates and evidence

- **App running but doctor says stopped:** a modal prompt can block status. Check the Mac UI and active viewer before any restart. Never launch a duplicate. **Black screen / no input:** verify the installed copy and permissions separately. **Helper mismatch:** compare with the bundle; the 0.9 device socket names changed. **Launcher missing:** check alias, trust, XDG directory, executable and `Exec` path. A legacy key or stale shortcut is not a reason to overwrite anything.
- **Upgrades:** require explicit scope and an idle session. Preserve paths, versions, app, matching Mac bridge and Linux tools, and any custom shortcuts. Never remove trust stores (`~/.gliff-mac` on Mac, `~/.local/share/gliff-mac` on Linux). Have the user quit the idle host. Signed path: `"$G" update "$HOST" --dmg "$DMG" --json` with the verified pin; record the returned rollback path. Source path: build alongside, verify, keep the previous bundle and helpers as a rollback set, and replace only verified project-owned files in their original locations. On failure restore the matching set while stopped, reopen and repeat checks. Rebuilds can require fresh permissions.
- **Removal:** distinguish revoking one device from uninstalling. Have the owner use **Paired Devices → Forget** for revocation. Do not erase keys, configuration or apps without explicit scope. **Multiple Macs:** use only the named list and verify each pair independently.
- Optional Mac **Agent Integrations** can install this guide or copy a read-only stdio MCP configuration. The five tools are `status`, `doctor`, `permissions`, `devices`, `performance`; MCP cannot install, approve or connect. Never share raw inventories or diagnostic dumps.

Report: **viewer → host; version and install path; SSH; permissions; helper; trust; launcher; actual viewer test or not run; rollback if changed; next human action**. Use verified, blocked, unknown or not requested for each. Do not claim a working desktop from a successful `check` alone.
