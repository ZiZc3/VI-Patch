#!/bin/bash
# Build vi-patch.elf in Docker with the release toolchain (docker/Dockerfile). Needs only Docker.
#
#   docker/build.sh           -> src/vi-patch.elf (the same `make` as in src/)
#   docker/build.sh --radio   -> first rebuilds radiocustom.elf, the radioinject caves and vi-radio.elf with its speaker
#                                service from source and writes their headers to src/, then builds vi-patch.elf
#
# The build runs on a copy of src/ inside the container; only the outputs come back. Afterwards `git status src` shows
# whether anything differs from the committed files.
set -euo pipefail
cd "$(dirname "$0")/.."
RADIO=0
case "${1:-}" in
  --radio) RADIO=1 ;;
  "") ;;
  *) sed -n '2,9p' "$0"; exit 2 ;;
esac

export MSYS_NO_PATHCONV=1  # Git Bash on Windows: leave the container paths alone
REPO="$(pwd -W 2>/dev/null || pwd)"
docker build -t vi-patch-build docker
docker rm -f vipatch-build >/dev/null 2>&1 || true
docker run --rm --name vipatch-build -v "$REPO:/repo" -e RADIO="$RADIO" vi-patch-build bash -euo pipefail -c '
mkdir -p /src && cp -r /repo/src /src/src && cd /src/src
# Windows checkouts may have CRLF line ends, which bash refuses.
find . -name "*.sh" -exec sed -i "s/\r$//" {} +
out=vi-patch.elf
if [ "$RADIO" = 1 ]; then
  echo "== radiocustom.elf"; bash radio/custom/build.sh
  echo "== radioinject caves"; bash radioinject/build.sh; bash radioinject/build_icon.sh
  # Put the new cave bytes into the committed headers, so their comments stay.
  python3 - <<EOF
import re
for h, name, bin in [("ri_cave.h", "RI_CAVE", "ri.bin"), ("ri_iconhook.h", "RI_ICONHOOK", "icon.bin")]:
    s = open("/repo/src/" + h, newline="").read(); b = open("radioinject/" + bin, "rb").read()
    s = re.sub(name + r"_LEN \d+", "%s_LEN %d" % (name, len(b)), s)
    s = re.sub(name + r"_HEX\[\] = \"[0-9a-f]*\"", "%s_HEX[] = \"%s\"" % (name, b.hex()), s)
    open(h, "w", newline="").write(s)
EOF
  echo "== vi-radio.elf"
  "$PS5_PAYLOAD_SDK/bin/prospero-cmake" -S "$ONION/source" -B "$ONION/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DPS5_PAYLOAD_SDK="$PS5_PAYLOAD_SDK" -DVI_PATCH_RADIO_DIR=/src/src/radio >/tmp/cmake.log || { cat /tmp/cmake.log; exit 1; }
  ninja -C "$ONION/build" vi_radio
  cp "$ONION/build/bin/vi-radio.elf" radio/vi-radio.elf
  echo "== make radio"; make radio
  out="$out vi_radio_elf.h radiocustom_elf.h ri_cave.h ri_iconhook.h"
fi
echo "== make"; make
# Keep the line ends of the checkout, so that git status shows only real changes.
for f in $out; do
  case $f in *.h) if grep -q "$(printf "\r")" "/repo/src/$f"; then sed -i "s/\r*$/\r/" "$f"; fi ;; esac
done
cp $out /repo/src/ && cd /repo/src && chown --reference=. $out
sha256sum vi-patch.elf
'
