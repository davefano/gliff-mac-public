# Gliff Mac 0.9.1-dev.1 · Frictionless

- Optional Linux-initiated pairing with matching six-digit prompts, local approval, a fresh signed trust check and automatic individual shortcuts.
- Linux GTK manager for local discovery, alias search and verified launch. Manual invitations and existing shortcuts remain supported.
- Mac permission checklist, optional login and a copyable, checksum-verified Linux installer. Update the app, SSH helper and Linux tools together. Development build; not a signed distribution.

# Gliff Mac 0.9.0-rc.1 · Seamless

Source candidate for Apple Silicon macOS 15+. Update both helpers; keep a copy of your previous app and adapter. This is not a notarized installer.

- Transfer PNG, basic formatted text or one regular file between Finder and Linux with separate per-session approval.
- Try the optional system-audio companion during a paired session. No microphone capture.
- Remap modifiers, enable fractional scroll, use best-effort cursor shapes and set display preferences per paired device.
- Adaptive H.264 frame pacing and quality indicators, guarded reconnect and a copyable install-and-pair command.
- Melt icon and wordmark across Mac, README and Linux launcher assets.

See the README for consent and transfer limits and ROADMAP.md for test scope. Audio playback, desktop input feel and recovery across an actual network outage require further live validation.

# Gliff Mac 0.8.1

First open-source edition. **Source distribution for Apple Silicon Macs running macOS 15 or later.** Build on the Mac using Blood 0.0.28 and Xcode Command Line Tools. No prebuilt Mac app or notarized DMG is included.

- Use the stock Linux Gliff viewer over existing SSH and Tailscale IPv4.
- Pair with fingerprint confirmation, pause or revoke access, or invite a one-time viewer.
- Mirror the main screen or try a resizable extended display with HiDPI support.
- Opt in to plain-text clipboard sharing per connection.
- Launch from a Linux desktop entry and inspect readiness with read-only diagnostics.
- Adapt frame buffering from the first acknowledgment and avoid extra scaling on medium-sized mirror windows.

Start with the README. The Linux adapter is bundled in the Mac app and also available as `client/gliff-mac` in the source. Virtual displays are experimental and share the logged-in desktop. No audio, file transfer or preboot access.
