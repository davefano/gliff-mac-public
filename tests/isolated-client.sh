#!/usr/bin/env bash
# Invoked over a dedicated SSH stream. Private bus, compositor and test HOME.
set -eu
umask 077
root=$(mktemp -d /tmp/gliff-isolated.XXXXXXXX)
cleanup_root() {
    for n in {1..50}; do
        if ! grep -Fq " $root/" /proc/self/mountinfo; then
            rm -rf --one-file-system -- "$root"
            return
        fi
        sleep .1
    done
    echo 'Refusing to clean up mounted fixture' >&2
    return 1
}
trap cleanup_root EXIT
mkdir "$root/run" "$root/bin"
cat >"$root/bin/ssh" <<'STUB'
#!/bin/sh
case "$*" in
  *-G*) echo 'stricthostkeychecking yes'; exit 0;;
  *gliff-fixture*--stdio*) exec socat STDIO UNIX-LISTEN:"$HOME/wire";;
  *) exit 64;;
esac
STUB
chmod 700 "$root/bin/ssh"
cat >"$root/test" <<'TEST'
set -eu
cd "$HOME"
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1
printf 'output * mode 1280x720\n' >config
sway -c "$HOME/config" >sway.log 2>&1 & compositor=$!
cleanup() {
    for p in ${keyboard:-} ${copy:-} ${gui:-} "$compositor"; do kill "$p" 2>/dev/null || :; done
}
trap cleanup EXIT
for n in {1..50}; do test -S "$XDG_RUNTIME_DIR/wayland-1" && break; sleep .1; done
export WAYLAND_DISPLAY=wayland-1 GDK_BACKEND=wayland GSK_RENDERER=cairo
[[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]]
/usr/bin/gliff --video cpu --server-bin gliff-fixture fixture >client.log 2>&1 & gui=$!
sleep 2
wtype -s 500 -k Shift_L -s 650 -k Shift_L -s 12500 >keyboard.log 2>&1 & keyboard=$!
sleep 1
kill -0 "$gui"
printf 'Linux → Mac 🌺' | wl-copy --foreground --type 'text/plain;charset=utf-8' & copy=$!
for n in {1..27}; do
    sleep .2
    if [[ $(timeout 2 wl-paste -n --type 'text/plain;charset=utf-8' 2>/dev/null || :) == 'Mac → Linux 🌊' ]]; then
        echo 'isolated GTK clipboard Mac -> Linux verified' >&2
        touch success; exit 0
    fi
done
exit 1
TEST
env -i GIO_USE_VFS=local GTK_USE_PORTAL=0 HOME="$root" PATH="$root/bin:/usr/bin" XDG_RUNTIME_DIR="$root/run" LANG=C.UTF-8 USER="$(id -un)" timeout 24 dbus-run-session -- bash "$root/test" >"$root/session.log" 2>&1 & desktop=$!
for n in {1..80}; do test -S "$root/wire" && break; sleep .1; done
if test -S "$root/wire"; then socat STDIO UNIX-CONNECT:"$root/wire" 2>"$root/relay.log" || :; fi
rc=0; wait "$desktop" || rc=$?
grep "isolated GTK clipboard" "$root/session.log" >&2 || :
test -e "$root/success" && exit 0
exit 1
