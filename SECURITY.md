# Security

Gliff Mac is experimental. Use it only between machines and accounts you trust. A paired viewer can control the logged-in desktop and request plain-text clipboard sharing. Images, markup, files and audio require separate approval. Sharing may transfer data immediately on copy. Never treat a transferred file as safe based on its name. A one-time invitation may be consumed by another process running as the same Mac user. An extended screen is not a separate session.

If access is unexpected, stop sharing, pause paired devices, forget the affected device and review SSH access separately. Do not bypass SSH host-key checks, Gatekeeper or macOS privacy controls.

Use **Security → Report a vulnerability** on the repository for sensitive reports. If unavailable, open a minimal issue requesting a private reporting channel without disclosing the vulnerability. Never post keys, pairing data, screenshots of private desktops, raw diagnostics or clipboard contents.

## Linux-initiated requests

Incoming requests are off by default. An SSH login can request a prompt only when enabled and idle; the Mac verifies a fresh, mode-specific OpenSSH signature before asking the local user. The six digits are a visual comparison of the challenge, device name and public key, not a password or substitute for SSH host verification. Check the entire code on both screens, never accept an unsolicited prompt, and decline if more than one request is in progress. A process with control of your Mac account may independently modify that account’s files; Gliff is not a sandbox against a compromised login.
