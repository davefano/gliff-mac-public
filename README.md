<h1 align="center"><img src="assets/wordmark.svg" width="860" alt="Gliff Mac"></h1>
<p align="center"><strong>Control an Apple Silicon Mac from Linux with the Gliff viewer you already use.</strong></p>
<p align="center"><a href="#agent-setup">Agent setup</a> · <a href="#quick-start">Quick start</a> · <a href="#everyday-use">Everyday use</a> · <a href="#troubleshooting">Troubleshooting</a> · <a href="#credits">Credits</a> · <a href="LICENSE">MIT</a></p>

Gliff Mac is a menu bar app for the **Mac you want to control**. On Linux, a small adapter connects the stock [Gliff](https://github.com/omacom/gliff) viewer to the Mac over SSH. No Gliff Mac account, hosted service, or additional listening port. Your existing SSH and private network still handle transport.

**[Download Gliff Mac for Apple Silicon](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/Gliff-Mac-0.9.1-rc.1.dmg)** · [SHA-256](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/Gliff-Mac-0.9.1-rc.1.dmg.sha256) · [All downloads](https://github.com/davefano/gliff-mac-public/releases/tag/v0.9.1-rc.1) · [Source archive](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/gliff-mac-0.9.1-rc.1.tar.gz)

**0.9.1-rc.1 · Frictionless** is a prerelease for macOS 15 and later. The Mac app and disk image are signed with Developer ID and notarized by Apple. No compiler is needed. One viewer can connect to a logged-in Mac at a time. This is not FileVault preboot access, RDP or VNC.

<p align="center"><img src="assets/setup.png" width="48%" alt="Gliff Mac host setup with Screen Recording, Accessibility, SSH helper and login options"> <img src="assets/manager.png" width="48%" alt="Omarchy connection manager listing saved Macs, Tailscale peers and SSH aliases"></p>
<p align="center"><em>Mac setup on the left. Linux connection manager on the right. Screenshots use sample devices.</em></p>

## Agent setup

Give your agent [SKILL.md](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/SKILL.md) and the matching [0.9.1 source archive](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/gliff-mac-0.9.1-rc.1.tar.gz) or signed disk image. It works as a standalone guide; no MCP server is required. Try:

> Set up Gliff Mac from the 0.9.1 release. My Linux viewer is `laptop` and the Mac SSH alias is `studio`. Install both sides, pair them and add the launcher. Keep existing files and sessions intact. Pause for local approvals, verify trust, and do not open the desktop.

Replace those examples with your own machine names. For persistent discovery, install [the same skill](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/skills/gliff-mac/SKILL.md) as `gliff-mac/SKILL.md` under your agent’s skills directory without overwriting custom files. The Mac app’s **Agent Integrations** menu also offers setup, [troubleshooting](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/skills/gliff-mac-troubleshoot/SKILL.md) and [fleet checks](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/skills/gliff-mac-fleet/SKILL.md). The skill does not grant SSH access or approve requests for you.

## Quick start

### 1. Check the connection from Linux

You need an Apple Silicon Mac running macOS 15 or later, a Linux desktop with `/usr/bin/gliff`, Python 3 and OpenSSH, and both machines on the same tailnet. The paired helper checks for a direct IPv4 SSH connection with both endpoints in `100.64.0.0/10`. A LAN address, IPv6 route or jump host may not work. Gliff 0.5.1 is the protocol reference.

On the Mac, enable **System Settings → General → Sharing → Remote Login** for the intended account only. Use the account that is logged in to the desktop. Set up SSH key authentication and verify the Mac's host key through a trusted channel before continuing. Do not expose SSH to the public internet for this.

If the stock viewer is missing, use `omarchy pkg add gliff` on Linux where your package channel provides it.

Throughout this guide, `my-mac` means a simple SSH alias. If you need one, adapt this entry in `~/.ssh/config` on Linux:

```sshconfig
Host my-mac
    HostName REPLACE_WITH_MAC_TAILSCALE_IPV4
    User REPLACE_WITH_MAC_SHORT_USERNAME
    AddressFamily inet
```

```sh
# Linux: both commands should succeed without a password prompt.
/usr/bin/gliff --version
ssh -o BatchMode=yes -o StrictHostKeyChecking=yes my-mac 'whoami; uname -m'
```

### 2. Install the Mac app

1. Download the [notarized disk image](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/Gliff-Mac-0.9.1-rc.1.dmg) and [its checksum](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/Gliff-Mac-0.9.1-rc.1.dmg.sha256). If you already have Gliff Mac, read [Upgrading](#upgrading) before replacing anything.
2. In the download folder, run `shasum -a 256 -c Gliff-Mac-0.9.1-rc.1.dmg.sha256`. Expect `Gliff-Mac-0.9.1-rc.1.dmg: OK`. Stop on a mismatch.
3. Open the DMG, drag **Gliff Mac** into **Applications**, eject the image and open the installed app. Do not run it from the disk image.

<details>
<summary>Prefer building from source?</summary>

Use the [0.9.1-rc.1 source archive](https://github.com/davefano/gliff-mac-public/releases/download/v0.9.1-rc.1/gliff-mac-0.9.1-rc.1.tar.gz), not an older checkout. Install Xcode Command Line Tools (`xcode-select --install`) and [Blood 0.0.28 for macOS arm64](https://github.com/anomalyco/blood/releases/tag/v0.0.28). From the unpacked source root:

```sh
blood --version
./build.sh
open .build
```

Move the app to Applications and open it there. Local builds are ad-hoc signed, not notarized, and can require new permissions after rebuilding. Do not run two copies.

</details>

Click the display icon in the Mac menu bar → **Setup & Permissions**:

1. Allow **Screen Recording** for video. On some macOS versions this is called **Screen & System Audio Recording**.
2. Allow **Accessibility** for keyboard and mouse control. Skip this for view-only use.
3. Click **Install** beside **SSH Helper**. It installs `~/.local/bin/gliff-mac` for this account, not a new SSH key or daemon. A conflicting file is left untouched.

Quit and reopen the installed app if macOS requests it. Choose **Open at Login** if you want it available after signing in.

### 3. Choose a Mac from Omarchy (recommended)

The Gliff Mac launcher is a separate tool; it does not replace the stock viewer.

1. On the Mac, check **Enable Remote Access** in **Setup & Permissions** to accept pairing requests. This is off by default. It does not enable SSH, grant permissions or trust any device.
2. For a fresh Linux install, choose **Copy Linux Installer** on the Mac. Review the command, transfer it to a Linux Bash terminal and enter the verified SSH alias. It checks both downloads against the Mac build and adds **Gliff Mac** to your launcher. Requires GTK 3 and PyGObject (`gtk3` and `python-gobject` on Arch). If you already have the 0.9.1 release source on Linux, see [manager setup](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/docs/manager.md). Conflicting files are never replaced.
3. Open **Gliff Mac** on Linux, select the Mac and choose **Request access**. Compare all six digits on the two screens. Choose **Trust Device** on the Mac only if they match and you started this request. There’s no invitation to start first. The prompt expires after two minutes. Decline unfamiliar requests.
4. The manager checks the new key, adds a per-Mac shortcut and opens the stock viewer. Clipboard and audio stay off. A paired device can request future control and plain text without another prompt. Turn off **Enable Remote Access** to stop new requests; use **Paired Devices → Forget** to revoke existing trust.

<p align="center"><img src="assets/request.png" width="48%" alt="Selected Mac ready for Request access"> <img src="assets/pairing.png" width="48%" alt="Linux pairing screen showing an example six-digit code"></p>
<p align="center"><em>Request access, then compare the code on your own two screens. The example above is not a pairing credential.</em></p>

For a terminal-only request use `gliff-mac request my-mac`. This verifies trust without opening a viewer. The following manual steps are an alternative, not required after successful setup.

<details>
<summary>Manual alternative: install the adapter and start a Mac invitation</summary>

### 3a. Install the adapter on Linux

With the Mac app running, copy the adapter it bundles over verified SSH. This refuses to overwrite an existing command. **Shortcut:** choose **Pair New Device → Copy Install & Pair** on the Mac. This starts the 90-second invitation. Paste the command in a Linux terminal, enter the SSH alias when prompted, and skip to the fingerprint comparison in step 4. Review a copied shell command before running it. If you already installed the adapter, go directly to step 4.

```bash
# Linux (Bash)
(
  set -eu
  umask 077
  mkdir -p "$HOME/.local/bin"
  tmp=$(mktemp "$HOME/.local/bin/.gliff.XXXXXXXX")
  trap 'rm -f -- "$tmp"' EXIT
  ssh -o BatchMode=yes -o StrictHostKeyChecking=yes my-mac \
    '~/.local/bin/gliff-mac --client' > "$tmp"
  test -s "$tmp"
  chmod 700 "$tmp"
  ln -T "$tmp" "$HOME/.local/bin/gliff-mac"
)
export PATH="$HOME/.local/bin:$PATH"
```

The adapter and the Mac helper have the same command name but different jobs. Do not copy the Mac shell helper to Linux. The adapter does not replace `/usr/bin/gliff`.

### 4. Manual alternative: invite and connect

On the Mac choose **Pair New Device → Start Pairing**. Within 90 seconds, run on Linux:

```sh
gliff-mac pair my-mac
```

Compare the **entire SHA256 fingerprint** on both screens. Only click **Trust Device** on the Mac if it matches and you recognize the request. Pairing grants future control, including optional plain text, without another prompt. Rich clipboard, file transfer and system audio require separate Mac confirmation for each connection.

```sh
gliff-mac check my-mac    # verifies the device without sharing a screen
gliff-mac my-mac          # opens the viewer; clipboard off
```

You should see the Mac desktop and a control indicator in the Mac menu bar. Close the viewer to disconnect. On Omarchy, search your app launcher for **Gliff Mac** after pairing.

</details>

## Everyday use

| On Linux | What happens |
| --- | --- |
| `gliff-mac my-mac` | Control the paired Mac. No clipboard sharing. |
| `gliff-mac my-mac --clipboard` | Enable bidirectional UTF-8 plain text for this session, up to 256 KiB per item. |
| `gliff-mac my-mac --rich-clipboard` | Request PNG, basic HTML formatting and plain text. Choose **Allow Once** on the Mac. |
| `gliff-mac my-mac --files` | Request file-only copy and paste. Choose **Allow Once** on the Mac. |
| `gliff-mac my-mac --reconnect` | Limit the stock viewer’s retries to confirmed SSH keepalive timeouts. |
| `gliff-mac my-mac --with-audio` | Request one audio stream before remote control begins. Clipboard stays off. |
| `gliff-audio my-mac` | Optional [system audio companion](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/docs/audio.md). Requires a matching active viewer and Mac approval. |
| `gliff-mac launcher my-mac` | Add a missing desktop shortcut for an already paired Mac. |
| `gliff-mac check my-mac` | Check trust only. Does not test video or input. |

**View once without pairing:** after steps 1–2, choose **Allow Next Viewer → View Only** on the Mac, then run this within 60 seconds on Linux. This uses the stock viewer directly. Only arm an invitation when ready: another process running as the same Mac user could consume it.

```sh
gliff --video cpu --no-clipboard --server-bin '~/.local/bin/gliff-mac --screen' my-mac
```

**Revoke access:** choose **Paired Devices → device name → Forget …** on the Mac. **Stop Sharing & Pause Access** ends the active paired session and pauses *all* paired devices until you choose **Resume Paired Devices**. Removing a launcher does not revoke trust.

**Protect both accounts.** Pairing uses a separate Ed25519 device key under `~/.local/share/gliff-mac/` on Linux. Each session signs a fresh, mode-specific challenge. The Mac stores trust records and private sockets under `~/.gliff-mac/`. The network address check is not authentication. Keep SSH access restricted and do not share private keys. Clipboard filtering is best effort; leave sharing off when handling secrets.

### Copy and paste

Choose only one sharing mode. Mac prompts expire after 45 seconds. Both sides must run compatible versions; update the Mac helper and the Linux adapter together. The Mac ignores its preexisting clipboard and skips items marked concealed or transient. **An item can transfer as soon as it is copied**, before a paste. Do not copy secrets while sharing.

- Rich mode prefers PNG (8 MiB encoded, 12 megapixels), then basic HTML (256 KiB), then UTF-8 text (256 KiB). Formatting is limited to simple tags; attributes, links, embedded objects and CSS are not preserved. Use plain-text mode if an app requires it.
- File mode: copy one ordinary local file in Finder or a Linux file manager, then paste into a folder on the other computer. Use a nonempty file up to 16 MiB. Folders, hidden paths, symlinks, executable files and unsupported extensions are excluded. Supported suffixes: `txt md csv tsv json pdf png jpg jpeg gif webp heic mp3 wav mp4 mov bin`. File type filters are not malware scanning.
- The Mac stages incoming files with a download quarantine flag in a private temporary directory. Eight staging slots are available; a later transfer can reclaim eligible slots older than 24 hours. Paste the file somewhere permanent before relying on it. The stock client manages its own Linux staging area.

### Keyboard, cursor and connection

**Input** changes the next session. The default maps Super to Command and Alt to Option. Pick a swap or rotation to remap Control, Command and Option. Smooth Scrolling accumulates small movements independently on each axis. Shortcuts reserved by the Linux compositor may not reach the Mac. Cursor shapes are best effort; when macOS cannot provide a global shape, the viewer keeps its local pointer.

**Video** reports actual FPS, the current 60/30/15 FPS cap, throughput and ACK time. Sustained queueing lowers the cap while keeping the desktop size fixed. Four clear sampling intervals allow one recovery step. A static screen may send very few frames. Stock Gliff advertises H.264, not HEVC.

The optional `--reconnect` guard uses the existing window, not another viewer process. It permits up to three fresh authenticated attempts after recognized SSH keepalive timeouts, with 1/2/4 second delays. It cannot guarantee recovery after sleep or every Wi-Fi change. If the reason is ambiguous, close and launch again. Without this flag, the stock viewer handles reconnects normally.

### Mirror or extend?

Mirroring the main display is the default. To give the viewer its own screen size, disconnect, then choose **Video → Virtual Display** on the Mac and reconnect. Leave **Keep Initial Resolution** off to follow window resizing. The setting persists. To override it for one client while idle, choose **Paired Devices → device name → Mirror main display** or **Virtual display**. Choose **Use Video menu default** to clear the override. Forgetting a device clears its override. The display is removed when the worker exits.

> **Extended, not private.** Both screens share one login, keyboard focus, pointer and apps. Existing windows may remain on the physical display. Move a window to the new screen if you see only wallpaper. Windows can move back on disconnect.

Virtual mode uses non-public macOS APIs and can break after a system update. It supports up to 2560×1600, uses 2× HiDPI from 2048×1280 on both axes, and ignores resize requests below 960×540. If creation fails, the session ends rather than silently sharing the main display. Turn **Virtual Display** off to return to mirroring.

**Video → Keep Initial Resolution** can help small mirror windows at the cost of more decoding. **Low Decode Delay** tries H.264 Baseline on the next connection. Compare it with the default on your viewer. The Video menu's ACK time is not input-to-screen latency.

## Troubleshooting

Start on the Mac with `~/.local/bin/gliff-mac doctor --json`. If the helper is not installed yet, run `"/Applications/Gliff Mac.app/Contents/MacOS/GliffMac" doctor` (adjust for `~/Applications`).

| Symptom | First thing to check |
| --- | --- |
| SSH works but pairing fails | Check the logged-in account, direct tailnet IPv4 and matching helper. For Linux-initiated requests, check **Enable Remote Access** on the Mac. |
| Approval timed out | Run `gliff-mac check my-mac` first. If trust was saved, do not pair again. Otherwise dismiss stale prompts and retry when both screens are available. |
| Helper reports a conflict | Inspect the existing file. Back it up before replacing it; the installer will not overwrite it. |
| Video but no control | Check Accessibility and whether this was a view-only invitation. |
| No video or blank screen | Check Screen Recording, reopen the app if prompted, and try mirroring. An empty extended desktop may be normal. |
| Device check fails after stopping | Look for **Paired Devices · Paused**. Resume only if you intend to restore access. |
| Busy | Close the other viewer. Only one live session is supported. |
| No launcher entry | Verify `~/.local/bin/gliff-mac` is the adapter and rerun `gliff-mac launcher my-mac`. |

## Upgrading

1. Disconnect the viewer and quit the Mac app. Keep rollback copies of the app, its SSH helper, and Linux tools. Leave trust records and SSH keys in place.
2. Install the new app in the same location. The device sockets changed in 0.9. If the previous helper matches the old bundle, move it aside before clicking **Install** in the new app. Review custom helpers rather than overwriting them.
3. Update the Linux adapter and manager together. The installer refuses conflicting files. Back up and move aside only known previous versions. Recheck Mac permissions, then run `gliff-mac check my-mac` from the original Linux account. This checks trust without opening a desktop.

For removal, forget paired devices first, disable Open at Login, quit and remove the app. Remove the helper and launcher only after confirming they belong to this install. Review Remote Login separately; other applications may rely on it.

## Development and automation

[Contributing and tests](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/CONTRIBUTING.md) · [Security and reporting](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/SECURITY.md) · [Release notes](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/CHANGELOG.md)

Blood implements the wire protocol, frame pacing and clipboard negotiation. Objective-C binds AppKit, ScreenCaptureKit, VideoToolbox and CoreGraphics. The optional **Agent Integrations** menu provides skills and a stdio MCP configuration. `gliff-mac mcp` on the Mac exposes only `status`, `doctor`, `permissions`, `devices` and `performance`. Treat diagnostic output as private.

Linux `setup`, `update` and `doctor` are for Developer ID builds such as the signed 0.9.1 DMG only. They require a trusted `GLIFF_MAC_TEAM_ID` pin and signature verification. Do not use them for the source build above or guess a team ID.

[Test results and remaining checks](https://github.com/davefano/gliff-mac-public/blob/v0.9.1-rc.1/ROADMAP.md) · Notarization verifies distribution, not every feature. Live audio, network recovery and the complete first-run pairing flow still need testing on real desktops.

## Credits

- [Gliff](https://github.com/omacom/gliff) and [Omarchy](https://github.com/omacom/omarchy) provided the viewer, the workflow and the [v0.5.1 protocol reference](https://github.com/omacom/gliff/tree/v0.5.1/crates/gliff-proto). This project is an independent Mac host, not an official port.
- [Blood](https://github.com/anomalyco/blood) provides the language, toolchain, CBOR and MCP packages. [Bloodstream](https://github.com/fayazara/bloodstream) inspired the choice to build a native app with Blood.
- [RustDesk](https://github.com/rustdesk/rustdesk) inspired the self-hosted remote desktop goal. No RustDesk account, server or client is required.
- [Hex](https://github.com/anomalyco/hex) inspired the combination of a native menu bar app, installable skills and read-only agent diagnostics.

## License

[MIT](LICENSE) for Gliff Mac. Upstream projects retain their own licenses. See [third-party notices](THIRD_PARTY_NOTICES.md) and [Blood notices](notices/blood/THIRD-PARTY-NOTICES.md).
