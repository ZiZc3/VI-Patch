#!/bin/bash
# Runs the payload's own code against the real game code on a PC: EBOOT=/path/to/decrypted/eboot.bin test/run.sh
# All parts at the same time, each in its own network (the players use one port).
cd "$(dirname "$(readlink -f "$0")")"; set -e
[ -f image.bin ] || python3 -I mkimage.py "${EBOOT:?a decrypted eboot of 01.003.001}"
rm -rf radio; mkdir radio; ffmpeg -v error -y -f lavfi -i "sine=440:d=40:r=44100" -f lavfi -i "sine=1000:d=40:r=44100" -filter_complex "[0][1]amerge=2,volume=2" -metadata title="Sun, I Rise (feat. Angélica Garcia) - Extended Album Version" -metadata artist="McKinley Dixon & Friends" -b:a 320k radio/tone.mp3 & tone=$!
gcc -O2 -w -Wa,-I.. -D_GNU_SOURCE -DDIR_="\"$PWD/radio\"" -Istub -I../src -I../../player -I../../third_party -o host host.c ../src/station.c ../src/picture.c ../src/player.c ../../player/decoders.c -lm -pthread
rm -rf radio2; mkdir radio2; ffmpeg -v error -y -f lavfi -i "sine=300:d=40:r=44100" -metadata title=One -metadata artist=A radio2/one.mp3; ffmpeg -v error -y -f lavfi -i "sine=600:d=40:r=44100" -metadata title=Two -metadata artist=B radio2/two.mp3
gcc -O2 -w -DAWAY -Wa,-I.. -D_GNU_SOURCE -DDIR_="\"$PWD/radio2\"" -Istub -I../src -I../../player -I../../third_party -o hostaway host.c ../src/station.c ../src/picture.c ../src/player.c ../../player/decoders.c -lm -pthread
wait $tone
one() { unshare -Urn sh -c 'ip link set lo up; exec ./host "$@"' x "$@"; }
rm -f part.*
for m in 1 2 3; do one 1 0 $m > part.refuse$m 2>&1 & done
for p in 1 2 3 4 5 6; do one 1 1 0 $p > part.picture$p 2>&1 & done
unshare -Urn sh -c 'ip link set lo up; exec ./hostaway 14 1 0' > part.away 2>&1 & one 14 1 0 > part.full 2>&1 & wait || true
grep -hE 'REFUSE|check' part.refuse* || true; grep -hE 'PICTURE|own picture|BAD' part.picture*; cat part.full; grep -E 'AWAY|broadcast' part.away || true
python3 -I check_audio.py
[ "$(cat part.refuse* part.picture* part.full | grep -cE 'REFUSE.*PASS|PICTURE case .: PASS')" = 10 ] && grep -q 'LABEL ALL: PASS' part.full && grep -q 'AWAY.*PASS' part.away && ! grep -qE 'FAIL|BAD' part.* && echo ALL PASS || { echo SOMETHING FAILED; exit 1; }
