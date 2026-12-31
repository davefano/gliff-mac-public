# Gliff Mac 0.8.1

First open-source edition. **Source distribution for Apple Silicon Macs running macOS 15 or later.** Build on the Mac using Blood 0.0.28 and Xcode Command Line Tools. No prebuilt Mac app or notarized DMG is included.

- Use the stock Linux Gliff viewer over existing SSH and Tailscale IPv4.
- Pair with fingerprint confirmation, pause or revoke access, or invite a one-time viewer.
- Mirror the main screen or try a resizable extended display with HiDPI support.
- Opt in to plain-text clipboard sharing per connection.
- Launch from a Linux desktop entry and inspect readiness with read-only diagnostics.
- Adapt frame buffering from the first acknowledgment and avoid extra scaling on medium-sized mirror windows.

Start with the README. The Linux adapter is bundled in the Mac app and also available as `client/gliff-mac` in the source. Virtual displays are experimental and share the logged-in desktop. No audio, file transfer or preboot access.
