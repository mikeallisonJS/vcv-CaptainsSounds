#!/usr/bin/env bash
# Run tests/headless/dbug.vcv in headless VCV Rack 2 and fail if Rack crashes.
#
#   make dist && make -C examples/dbug-sender dist
#   tests/headless/run.sh /path/to/Rack2Free [seconds]
#
# The patch puts DBug to the right of Dip, Audio-8, another DBug, Fundamental VCO, the example third-party sender
# (examples/dbug-sender) and Nip with a 3-voice poly input, plus a DBug with nothing on its left.
set -euo pipefail
rack_dir=$(cd "$1" && pwd)
seconds=${2:-30}
repo=$(cd "$(dirname "$0")/../.." && pwd)
user=$(mktemp -d)
trap 'rm -rf "$user"' EXIT
mkdir -p "$user/plugins-lin-x64"
cp "$repo"/dist/CaptainsSounds-*-lin-x64.vcvplugin "$repo"/examples/dbug-sender/dist/DBugExample-*-lin-x64.vcvplugin \
    "$user/plugins-lin-x64/"
fail() {
    echo "FAIL: $*"
    exit 1
}
# Rack exits when stdin closes; keep it open for $seconds. A hard timeout catches a Rack that never exits (it hangs,
# for example, when a plugin the patch needs is missing).
status=0
(sleep "$seconds") | (cd "$rack_dir" && LD_LIBRARY_PATH=. timeout --kill-after=10 $((seconds + 30)) \
    ./Rack -h -u "$user" "$repo/tests/headless/dbug.vcv") >/dev/null 2>&1 || status=$?
log="$user/log.txt"
[ -f "$log" ] || fail "Rack wrote no log"
if [ "$status" -eq 124 ] || [ "$status" -eq 137 ]; then
    grep -E "Loaded plugin" "$log" || true
    fail "Rack did not exit within $((seconds + 30))s (a missing plugin makes it wait on a dialog)"
fi
if grep -qiE "fatal|crash" "$log"; then
    grep -iE -B2 -A20 "fatal|crash" "$log"
    fail "Rack crashed"
fi
for plugin in CaptainsSounds DBugExample; do
    grep -E "Loaded plugin $plugin " "$log" || fail "plugin $plugin did not load"
done
expected=8
modules=$(grep -c "Creating module Captain's Sounds DBug" "$log" || true)
[ "$modules" -eq "$expected" ] || fail "$modules DBug modules created, expected $expected"
[ "$status" -eq 0 ] || fail "Rack exited with status $status"
grep -q "Destroying logger" "$log" || fail "Rack did not shut down cleanly"
echo "OK: $modules DBug modules ran for ${seconds}s, clean shutdown"
