# Gliff Mac connection manager · Linux 0.9.1

On Omarchy, use the system Python with GTK 3 and PyGObject (`gtk3` and
`python-gobject` on Arch). Keep stock Gliff, OpenSSH and the 0.9.1 Linux
`gliff-mac` client installed. For a fresh install with the source on Linux,
run from its root (GNU coreutils). For upgrades, back up the previous commands
and update both together. Do not replace unrelated tools or device keys.

```sh
mkdir -p ~/.local/bin
cp -nT client/gliff-mac ~/.local/bin/gliff-mac
cp -nT client/gliff-manager ~/.local/bin/gliff-manager
```

After confirming both executables match this build, run:

```sh
~/.local/bin/gliff-manager --install
```

Open **Gliff Mac** in the app launcher, or run `~/.local/bin/gliff-manager`
directly. `--install` registers the current absolute executable path; it doesn't
copy binaries. It adds only `applications/gliff-manager.desktop` and
`icons/hicolor/scalable/apps/gliff-manager.svg` under `$XDG_DATA_HOME`
(default `~/.local/share`). Identical files are reused; conflicting files are
not replaced. Remove just those manager files and the manager executable to
uninstall. Individual Mac shortcuts and device keys stay in place.

<p align="center"><img src="../assets/manager.png" width="45%" alt="Gliff Mac connection manager with sample devices"> <img src="../assets/pairing.png" width="45%" alt="Gliff Mac matching-code screen with an example code"></p>

## Connect

1. Select a Mac or enter a simple SSH alias or hostname. **Refresh** reads
   local state only: optional `/usr/bin/tailscale status --json`, literal
   `Host` names in `~/.ssh/config`, and saved device keys. SSH aliases are
   candidates, not necessarily Macs. No subnet scans, polling or auto-trust.
2. Selection checks `~/.local/bin/gliff-mac --status` over noninteractive SSH
   with strict host-key checking. First establish SSH key login and verify the
   host fingerprint independently. Start Gliff Mac on the Mac and grant the
   requested permissions. The readiness check ignores system and user SSH
   config execution (`-F /dev/null`); only simple literal HostName, User,
   Port, IdentityFile and HostKeyAlias values from explicit blocks are reused.
   Includes, wildcards, proxies, Match rules and substitutions aren't supported
   by this check. Use the CLI for complex setups. Explicit client operations
   (request, verify and open) use normal SSH configuration; trust that file
   and ensure the alias points to the intended Mac.
3. Choose **Request access**. Compare all six digits on both screens. Only
   accept on the intended Mac if they match. **Cancel** stops the local request;
   dismiss any remaining Mac prompt. Cancellation doesn't revoke prior approval.
   After acceptance the client verifies trust and adds the individual shortcut,
   then the manager opens the viewer without enabling optional sharing.
4. **Saved** means a local device key exists, not that the Mac still trusts it.
   **Verify & open** runs `gliff-mac check HOST` first. On failure check SSH,
   then request access again if the Mac forgot the key. No key is deleted.

If requests are disabled, enable them on the Mac. For older versions use
**Pair New Device → Start Pairing**, run `gliff-mac pair HOST` in a terminal,
and compare fingerprints before approving. Refresh the manager afterward.

Run `python3 tests/manager.py` from the repo root for isolated fixture tests.
