#!/usr/bin/env bash
# Put together the USB update web page with the Stable, Beta and Dev firmware.
#   build-site.sh <develop checkout> <site output folder>
# Stable = newest official release, Beta = newest release of any kind (pre-releases
# included), Dev = the develop branch as it is now. A release without firmware files gets
# them built from its tag and attached, so every release ends up with its firmware.
set -euo pipefail
repo_dir="$(cd "$1" && pwd)"; site="$2"
scripts="$repo_dir/.github/scripts"
mkdir -p "$site"
cp "$repo_dir/updater/index.html" "$site/index.html"
# The interface simulator (develop's design), shown at ruckushub.me/device/speedometer
mkdir -p "$site/simulator"
cp "$repo_dir/simulator.html" "$site/simulator/index.html"
touch "$site/.nojekyll"
FILES="bootloader.bin partitions.bin boot_app0.bin firmware.bin"

manifest() {  # folder, version text
  cat > "$1/manifest.json" <<JSON
{
  "name": "RuckusHub Speedometer",
  "version": "$2",
  "new_install_prompt_erase": true,
  "new_install_improv_wait_time": 0,
  "builds": [{
    "chipFamily": "ESP32-S3",
    "parts": [
      {"path": "bootloader.bin", "offset": 0},
      {"path": "partitions.bin", "offset": 32768},
      {"path": "boot_app0.bin", "offset": 57344},
      {"path": "firmware.bin", "offset": 65536}
    ]
  }]
}
JSON
}
entries=()

# ---- Dev: the develop branch now ----
fw=$(grep -oP '#define FW_VERSION "\K[^"]+' "$repo_dir/firmware/speedometer/speedometer.ino")
sha=$(git -C "$repo_dir" rev-parse --short=7 HEAD)
when=$(git -C "$repo_dir" log -1 --format=%cI HEAD)
"$scripts/build-firmware.sh" "$repo_dir/firmware/speedometer" "$site/dev"
manifest "$site/dev" "$fw ($sha)"
notes() { python3 "$scripts/notes.py" "$repo_dir/CHANGELOG.md" "$1"; }   # "What's new" box
entries+=("$(jq -cn --arg v "$fw" --arg b "$sha" --arg d "$when" --arg n "$(notes Unreleased)" \
  '{channel:"dev",version:$v,build:$b,date:$d,notes:$n}')")

# ---- Stable and Beta: from GitHub Releases ----
releases=$(gh api "repos/$GITHUB_REPOSITORY/releases?per_page=30")
# Highest version number wins (not the most recently published), so publishing an
# official release after a newer pre-release doesn't move Beta backwards.
# v1.1.0-pre.1 sorts above v1.0.0 and below v1.1.0.
newest() {  # $1 = "all" or "official"
  python3 -c '
import json, re, sys
rels = [r for r in json.load(sys.stdin) if not r["draft"] and (sys.argv[1] == "all" or not r["prerelease"])]
def key(r):
    m = re.match(r"v?(\d+)\.(\d+)\.(\d+)(?:-pre\.(\d+))?", r["tag_name"])
    if not m: return (-1, 0, 0, 0, 0)
    a, b, c, pre = m.groups()
    return (int(a), int(b), int(c), 0 if pre else 1, int(pre or 0))
print(max(rels, key=key)["tag_name"] if rels else "")
' "$1" <<<"$releases"
}
stable=$(newest official)
beta=$(newest all)

for pair in "stable:$stable" "beta:$beta"; do
  ch="${pair%%:*}"; tag="${pair#*:}"
  if [ -z "$tag" ]; then
    entries+=("{\"channel\":\"$ch\",\"version\":null}")
    continue
  fi
  dl="$(mktemp -d)"
  gh release download "$tag" -R "$GITHUB_REPOSITORY" -p 'speedometer-*' -D "$dl" || true
  missing=0
  for f in $FILES; do [ -f "$dl/speedometer-$f" ] || missing=1; done
  if [ "$missing" = 1 ]; then
    echo "Release $tag has no firmware files yet: building them from the tag"
    wt="$(mktemp -d)/src"
    git -C "$repo_dir" worktree add --detach "$wt" "$tag"
    "$scripts/build-firmware.sh" "$wt/firmware/speedometer" "$dl/raw"
    for f in $(cd "$dl/raw" && ls); do cp "$dl/raw/$f" "$dl/speedometer-$f"; done
    gh release upload "$tag" -R "$GITHUB_REPOSITORY" --clobber "$dl"/speedometer-*
    # The build guide PDF from that tag, if the release doesn't have it yet
    for pdf in "$wt"/docs/RuckusHub-Speedometer-Build-Guide-*.pdf; do
      [ -f "$pdf" ] || continue
      gh release view "$tag" -R "$GITHUB_REPOSITORY" --json assets --jq '.assets[].name' \
        | grep -qx "$(basename "$pdf")" || gh release upload "$tag" -R "$GITHUB_REPOSITORY" "$pdf"
    done
    git -C "$repo_dir" worktree remove --force "$wt"
  fi
  mkdir -p "$site/$ch"
  for f in $FILES; do cp "$dl/speedometer-$f" "$site/$ch/$f"; done
  manifest "$site/$ch" "${tag#v}"
  date=$(jq -r --arg t "$tag" '.[] | select(.tag_name==$t) | .published_at' <<<"$releases")
  url=$(jq -r --arg t "$tag" '.[] | select(.tag_name==$t) | .html_url' <<<"$releases")
  entries+=("$(jq -cn --arg c "$ch" --arg v "${tag#v}" --arg d "$date" --arg u "$url" --arg n "$(notes "$tag")" \
    '{channel:$c,version:$v,date:$d,url:$u,notes:$n}')")
done

(IFS=,; echo "[${entries[*]}]") | jq . > "$site/channels.json"
cat "$site/channels.json"
