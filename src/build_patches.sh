#!/bin/sh
# Regenerates patches.h from breast/patches.h.orig (the 1.9.5 file) + the Breast settings group (breast/gen.py).
# Only needed after changing breast/breast.c, breast/chain.asm, or the row texts. Then: make
set -e
cd "$(dirname "$0")/breast" && sh build.sh && python3 gen.py
cd .. && python3 check_caves.py
