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
# Rack exits when stdin closes; keep it open for $seconds.
(sleep "$seconds") | (cd "$rack_dir" && LD_LIBRARY_PATH=. ./Rack -h -u "$user" "$repo/tests/headless/dbug.vcv") >/dev/null 2>&1
log="$user/log.txt"
grep -E "Loaded plugin (CaptainsSounds|DBugExample)" "$log"
if grep -qiE "fatal|crash" "$log"; then
    grep -iE -B2 -A20 "fatal|crash" "$log"
    echo "FAIL: Rack crashed"
    exit 1
fi
modules=$(grep -c "Creating module Captain's Sounds DBug" "$log" || true)
tail -n 1 "$log"; echo
echo "OK: $modules DBug modules ran for ${seconds}s, clean shutdown"
