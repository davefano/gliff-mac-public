#!/usr/bin/env bash
# Usage: tests/linux-redraw.sh ssh-alias baseline.pkt candidate.pkt detail.pkt
# Only transfers the checker and synthetic streams. No desktop or sudo required.
set -euo pipefail
host=$1
shift
[[ $# == 3 && $host =~ ^[a-zA-Z0-9][a-zA-Z0-9.-]*$ ]]
dir=$(ssh -o BatchMode=yes "$host" 'umask 077; mktemp -d /tmp/gliff-test.XXXXXXXX')
[[ $dir =~ ^/tmp/gliff-test\.[a-zA-Z0-9]{8}$ ]]
trap 'ssh "$host" "rm -f $dir/negative $dir/redraw $dir/base $dir/new $dir/detail; rmdir $dir"' EXIT
ssh "$host" "cd $dir && g++ -std=c++17 -Wall -Wextra -O2 -x c++ - -lopenh264 -o redraw" <tests/redraw.cpp
for f in base new detail; do
    ssh "$host" "cat >$dir/$f" <"$1"
    shift
done
ssh "$host" "cd $dir && bash -s" <<'CHECK'
set -euo pipefail
hostname
for f in base new detail; do
    printf '%s ' "$f"
    opt=()
    if [[ $f = detail ]]; then opt=(detail); fi
    ./redraw 1920 1080 120 "${opt[@]}" <"$f"
done
# Two copies of the same IDR must fail visually, not because of a missing frame.
if python3 -c 'import sys,struct; f=open("base","rb"); n=f.read(4); sys.stdout.buffer.write((n+f.read(struct.unpack("<I",n)[0]))*2)' | ./redraw 1920 1080 2 >negative 2>&1; then
    cat negative; rm negative; exit 1
fi
cat negative; grep -q 'frames=2/2 bad=1 frozen=1' negative && ok=yes || ok=no
rm negative; test "$ok" = yes
CHECK
