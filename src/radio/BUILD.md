# Building the radio ELFs (optional)

`vi-patch.elf` embeds two radio payloads. They are committed as ready headers in `src/`, so a normal `make` needs nothing else:

| Header | ELF | Size | FNV-1a 32 |
|---|---|---|---|
| `vi_radio_elf.h` | `vi-radio.elf` (player: playlist, decoders, speaker service) | 559,296 B | `61c3bd05` |
| `radiocustom_elf.h` | `radiocustom.elf` (Custom station) | 145,216 B | `cfc4edac` |

`python3 fnv.py --header vi_radio_elf.h radiocustom_elf.h` prints these numbers; the payload log shows the same value when it starts the player.

Rebuilding them yourself:
- `radio/custom/`: `build.sh` (PS5 payload SDK + nasm) -> `radio/custom/radiocustom.elf`.
- `radio/player/` + `radio/svc/`: build against [OnionHEN v0.9.0](https://github.com/aydencharles/onionHEN/tree/v0.9.0)
  (commit `aaa4264588e00da33faccc7642d27c3c4cc339b1`) with the PS5 payload SDK, CMake, and Ninja. This version provides
  `Inject_Toolbox`, `onion_proc_copyin`, and `onion_proc_copyout`, which the radio sources use. OnionHEN v1.0.0-beta1
  renamed `Inject_Toolbox` to `inject_toolbox` and is not compatible with `vr_inject.c` as written. Build
  `svc/vi_radio_svc.c` first as `vi-radio-svc.elf`; then build the player from `player/vi_radio.c`, `player/decoders.c`,
  and `svc/vr_inject.c`, embedding the service ELF with `VR_SVC_ELF` and linking OnionHEN's `NineS`, `onion_proc`,
  `onion_elfldr`, and `onion_platform` libraries. Put the resulting `vi-radio.elf` at `src/radio/vi-radio.elf`.
- `make radio` regenerates both headers. To update only the player header, run from `src/`:
  `xxd -i -n vi_radio_elf radio/vi-radio.elf > vi_radio_elf.h`. Then `make` builds `vi-patch.elf`.

The radio player test covers genre extraction (MP3 ID3v1/v2, FLAC and OGG Vorbis comments, WAV INFO), recursive discovery,
multiple and missing genres, station sorting, and the 16-station limit. From the repository root, run:

```sh
clang -std=gnu11 -O1 -ffunction-sections -fdata-sections \
  -Isrc/radio/player/test_support -Isrc/radio/player \
  src/radio/player/genre_test.c -Wl,-dead_strip -o /tmp/vi-patch-genre-test
/tmp/vi-patch-genre-test
```

Decoders in `radio/third_party/`: dr_flac / dr_mp3 / dr_wav (public domain or MIT-0) and stb_vorbis (public domain or MIT).
