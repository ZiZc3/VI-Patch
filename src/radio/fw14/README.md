# Custom radio for GTA VI 01.003.001 on firmware 14.xx

VI-Patch's Custom radio as a payload of its own: your music as the last station on the radio wheel, and nothing else. VI-Patch itself supports 01.002.001 and 01.002.002; this is for 01.003.001, where the game is loaded at a changing address and its memory can only be reached through the system's debugger calls.

**Tested on one console:** base PS5 (CFI-1200A), firmware 14.40, `PPSA01547` 01.003.001 as an FPKG, together with ViceFX 1.1.3-test2. A retail copy's code cannot be read on 14.xx, so the payload does not find the game there. Other firmware is untested.

## What it does

- MP3, FLAC, WAV and OGG from `/data/gta-radio/radio/` or a `radio` folder on a USB drive. Next / previous song: R2 / L2 with the wheel open, or L3 + D-pad right / left.
- Song and artist on the wheel, right at the first look and right after a skip. With the radio off it shows the station's name and the game's "OFF", like the game's own stations.
- The station's name (`name=` in `radio.txt`) and picture (`cover.png` or `cover.jpg` beside the music). Without one it uses VI-Patch's icon.
- `radio.txt` is made on the first start. `payload.log` and `radio/radio.log` are in `/data/gta-radio/`.

Start it before the game, after other mods. It writes only to places that are empty or already its own, checks the game's bytes before every hook, and leaves the game alone when something is not as expected (`payload.log` says why).

Known limits: 01.003.001 only. "OFF" is recognised in English only. The game keeps running with the changes after the payload is stopped; restarting the game clears them.

## Build and test

`PS5_PAYLOAD_SDK=/path/to/sdk ./build.sh`. The SDK must know your firmware: 14.23, 14.40 and 14.42 are in its master, not in the v0.50 release.

`EBOOT=/path/to/decrypted/eboot.bin test/run.sh` runs the payload on a PC against the real game code: refusing to start, the picture, the label, the music. It needs your own eboot, ffmpeg and python3. No game file is part of this repository.

`src/game/` is the code that runs in the game; `build.sh` and `build-label.sh` there make `picture_cave.h` and `label_cave.h`.

## Where it lives in the game

| | |
|---|---|
| Code | `0x8ec9400`..`0x8eca000` in the padding behind the game's code. ViceFX 1.1.3-test2 uses `0x8eca000`..`0x8ecb814` |
| Data | `0xe6e3b00`..`0xe6e3fc0` |
| Hooks | wave player `0xa2f1688`, text lookup `0x1e19c40`, track lookup `0xf9c0b0`, wheel picture `0x37154b0`, UI update `0x8c177f0` |

## Credits

- **[ZiZc3](https://github.com/ZiZc3/VI-Patch)** and contributors: Custom radio, the player, the way into the game's wave player, the station picture. This is their work moved to another version.
- **[lowbit](https://github.com/lowbit)**: the song name on the wheel, skipping, live broadcast, loudness levelling, the resampler.
- **[MochiKernel](https://github.com/MochiKernel/Miami-Patch)**: vi-lite, which has these places for 01.003.001.
- **[Swordpdf](https://github.com/Swordpdf/ps5-fgng)**: the idea behind the memory rules (read everything back, never write to memory in use). No FGNG code is used.
- dr_libs (mackron), stb_vorbis and stb_image (Sean Barrett).
