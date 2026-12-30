#!/usr/bin/env bash
# All failures (including unavailable signatures) stop release publication.
# No exclusions, no execution of Windows binaries, no archive modifications.
set -euo pipefail
source_dir="$(realpath "$1")"
mkdir -p "$2"
reports="$(realpath "$2")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
exec > >(tee "$reports/SECURITY-SCAN.txt") 2>&1
echo "UTC: $(date -u +%FT%TZ)"
echo "Workflow commit: $GITHUB_SHA"
python3 .github/scripts/inspect-release.py "$source_dir" "$reports" "$work/extracted"
cat "$reports/VERIFIED-SHA256.txt"
sudo apt-get update -qq
sudo apt-get install -y --no-install-recommends clamav clamav-freshclam
mkdir -p "$work/db"
printf 'DatabaseDirectory %s\nDatabaseMirror database.clamav.net\n' "$work/db" > "$work/freshclam.conf"
freshclam --config-file="$work/freshclam.conf" --stdout
clamscan --database="$work/db" --version
# Bundled Python/SciPy increases the archive scan workload. Keep a finite
# per-file time limit and the fail-closed alerts; scan both ZIPs and extracted files.
clamscan --database="$work/db" --recursive --infected --alert-exceeds-max=yes \
  --max-scantime=600000 \
  --max-filesize=128M --max-scansize=512M --max-files=100000 \
  "$source_dir" "$work/extracted"
echo "RESULT: no detections reported by ClamAV. Not a guarantee of safety."
