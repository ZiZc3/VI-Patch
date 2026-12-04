# Building the radio ELFs (optional)

`vi-patch.elf` embeds two radio payloads. They are committed as ready headers in `src/`, so a normal `make` needs nothing else:

| Header | ELF | Size | FNV-1a 32 |
|---|---|---|---|
| `vi_radio_elf.h` | `vi-radio.elf` (player: playlist, decoders, speaker service) | 477,192 B | `ec2c881c` |
| `radiocustom_elf.h` | `radiocustom.elf` (Custom station) | 145,216 B | `cfc4edac` |

`python3 fnv.py --header vi_radio_elf.h radiocustom_elf.h` prints these numbers; the payload log shows the same value when it starts the player.

Rebuilding them yourself:
- `radio/custom/`: `build.sh` (PS5 payload SDK + nasm) -> `radio/custom/radiocustom.elf`.
- `radio/player/` + `radio/svc/`: built inside an OnionHEN source tree (CMake + ninja; it links the OnionHEN process / platform /
  ELF-loader libraries). Put `vi-radio.elf` at `src/radio/vi-radio.elf`.
- then `make radio` regenerates the two headers, and `make` builds `vi-patch.elf`.

With Docker, `docker/build.sh --radio` (from the repo root) does all of this with the release toolchain: it fetches OnionHEN
at the pinned revision, builds `radiocustom.elf`, the `radioinject` caves (`ri_cave.h`, `ri_iconhook.h`) and `vi-radio.elf`
with its speaker service, regenerates the headers in `src/`, then runs `make`. `docker/build.sh` alone runs only `make`.
`git status src` afterwards shows whether anything differs from the committed files.

Decoders in `radio/third_party/`: dr_flac / dr_mp3 / dr_wav (public domain or MIT-0) and stb_vorbis (public domain or MIT).
