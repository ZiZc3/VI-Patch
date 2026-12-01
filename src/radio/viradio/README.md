# viradio: Custom radio as a live station

An optional payload for VI-Patch's **Custom radio**. VI-Patch adds the station to the radio wheel and its player
(`vi-radio.elf`) plays your music through the speaker service it puts into SceShellUI. viradio takes that player's
place and makes the station behave like the game's own ones. GTA VI `PPSA38500` `01.002.001`.

<img src="../../../images/viradio/wheel.jpg" width="720" alt="The radio wheel on The Vault: station name, the song on air and the L2 / R2 skip hint">

In the wheel the station is called **The Vault**: it gets the artwork of the unused station `0x914C61B6`, which is
The Vault's, instead of an empty box.

## What it does

- **Live broadcast.** The station starts at a random song and point when viradio starts and keeps running while
  nobody listens. Tune back in later and you hear wherever the broadcast has got to, mid-song.
- **Car and headphones.** Plays when your radio is on the station, in a car or on foot. It follows what the wheel
  shows: the radio's on byte and its playing emitter (getting into a car with the headphones on, the game sometimes
  keeps the first and drops the second, and the wheel then shows the radio off; viradio goes quiet with it).
- **Getting out of the car.** The car keeps playing, muffled (low-pass 2.8 kHz at the car, 1.2 kHz at 40 m) and
  quieter with distance, silent past 60 m. Getting back in returns to full sound without a gap.
- **Pause menu.** The sound stops where it is and continues after.
- **Radio switched off** (X in the wheel): stops at once.
- **Even loudness.** Every song is brought to -16 LUFS (ITU-R BS.1770 integrated loudness, matches ffmpeg's ebur128 to
  0.1 LU), measured once per song a chunk at a time and cached in `/data/viradio/loudness.txt`. Modern masters sit at
  -6 to -13 LUFS and were much louder than the game's stations. Decoding is in float, so nothing clips.
- **Song in the wheel.** While the radio is on, the station's label shows the song on air and an L2 / R2 hint with the
  game's own button glyphs; with the radio off, just the station name, as the game's stations do. This works from the
  first wheel view after a launch.
- **Skipping songs.** R2 / L2 with the wheel open on the station (the wheel's L1 / R1 change station), and L3 +
  D-pad Right / Left anywhere the station plays, also on foot (VI-Patch only sends next / previous in a vehicle).
- **Live label.** After a skip, the radio switched on, or a song ending while the open wheel is on the station, the
  wheel shows the new song at once (see "How the live label works").
- **Rest mode.** Rest mode ends the speaker service. viradio notices within about 8 s and brings it back by starting
  VI-Patch's player once (it injects the service), then takes over again. It does the same when it starts and no
  service answers, so it can also be loaded before the game.

## Install

1. VI-Patch's **Custom radio** on, music in `/data/vi-patch/radio/` or `radio/` on a USB drive.
2. Put VI-Patch's player as a file at `/data/vi-patch/vi-radio.elf` (or name its path with `player=`). viradio starts
   it whenever no speaker service answers: straight to the ELF loader on 127.0.0.1:9021, which often does not listen
   after rest mode, else through Payload Manager (port 8084), which only starts payloads from its own storage: its slot
   `local/vi-radio`, which viradio uploads the file into first when it is missing.
3. Build `viradio.elf` (below) and load it, through the ELF loader (port 9021) or Payload Manager. If VI-Patch's player
   runs, viradio stops it and takes its place. Load it again after each jailbreak (or autoload it).

Settings, in VI-Patch's `/data/vi-patch/radio/radio.txt` (read at start; VI-Patch's own lines are left alone):

| Line | Meaning |
| --- | --- |
| `volume=70` | VI-Patch's: the output volume, 0-100 (the VI-PATCH tab's Radio Volume row also works) |
| `loudness=-16` | the level every song is brought to, in LUFS |
| `wheel_refresh=0` | no live label in the open wheel (it then updates the next time the wheel opens) |
| `player=/data/...` | where VI-Patch's `vi-radio.elf` is (default `/data/vi-patch/vi-radio.elf`) |

Log: `/data/viradio/viradio.log` (kept across starts, starts over past 1 MB).

## How it fits with VI-Patch

viradio stops VI-Patch's player (`stop` on UDP 127.0.0.1:9112) and holds its ports: the lock 9118 (so VI-Patch does
not start another player at the next game launch), control 9112 and the service log 9119. It drives the same speaker
service (UDP 9110, 48 kHz s16 stereo) with the same packets. VI-Patch's `pause` / `resume` / `stop` / `mode` are
ignored (viradio follows the game itself); `next`, `prev` and `vol N` work. If viradio stops, VI-Patch starts its own
player again at the next game launch.

Game memory is read and written through a page-table walk and the kernel's direct map, never mdbg. viradio writes no
code. It writes:

- the label text, in two buffers of free bss used in turn (RVA `0xE7C6F80` and `0xE7C7380`, 0x140 bytes each) and the
  game's original string pointer at `0xE7C70C0`, put back when viradio quits. These sit in the two gaps of the free bss
  page that no VI-Patch group uses in 1.8 or 1.9 (`0xE7C6F54-0xE7C7180` and `0xE7C7350-0xE7C7500`);
- the icon keys of Custom's UI table entry (copied from station `0x914C61B6`'s entry);
- at launch, VI-Patch's name capture slot (`0xE7C7180` object, `+8` hits = 1), see below;
- for the live label, events into the wheel's own queue.

## The first wheel view

VI-Patch's name capture points the text lookup (`0x1F6B340`) at its capture cave until the wheel first asks for
Custom's text key, then its 250 ms poll puts its names jump back and writes "Custom" into the captured text object.
viradio can only take the label over after that, so the first wheel view of each launch used to show plain "Custom".
The object has been at `0x80616726D10` on every launch (vtable VA `0xA7B7D20`, string "Thrillbilly Mud Club Radio").
While the capture jump is still in place and the hit count is 0, viradio checks that object (class, and the end of the
name from byte 7 on, which VI-Patch's 7-byte "Custom" leaves alone) and fills in the slot itself. VI-Patch's poll then
finishes as usual and viradio takes the label over before anyone opens the wheel. If the object does not match,
nothing is written and the capture works as before.

## How the live label works

The wheel builds a station's label only when its selection changes: moving onto a station queues an event for the
label script's listener (`0x2C790E9C`) in the queued script event manager `[0xE7688E0]`: `{0x984750E7, index in the
radio object's station list, list id, 0, 7}`, and the script selects that station (it retunes the radio) and builds
its label. It ignores a selection of the station it already has, so viradio queues the neighbouring station, waits
until the radio is on it (0.05-0.25 s), then queues the station again. The neighbour shows and plays for that moment;
viradio keeps the music going through it. The list id is copied from an event the wheel itself queued (its high half
changes per launch).

If you move the highlight during that quarter second, the wheel queues its own selection and viradio drops the rest
of the refresh, so your move stands. Without that check, a move onto the neighbour during the hop was ignored by the
script (it already had the neighbour), the second event put the radio back on the station, and the wheel stayed one
selection behind its highlight until the game restarted.

## Game state it reads (RVAs, eboot at 0x400000)

| What | Where |
| --- | --- |
| Radio object | `[0xDCEC6C0]`: +0xF68 station, +0xF90 playing emitter (0 while off), +0xF98 player's vehicle (0 on foot), byte +0x1008 on |
| Custom station | VI-Patch's clone at bss `0xE7C6000` |
| Paused | byte `0xADB71AD` != 0 |
| Wheel open | byte `0xADB71AC` bit 0x04 with the game clock (u32 `0xAD9857C`) at 1/10 speed |
| Controller 0 | held bits u32 `0xE063660`: L2 0x1, R2 0x2, L3 0x200, Right 0x2000, Left 0x8000 |
| Player and cars | `[0xDCDBCB0]`, entity id at +0x9C; positions from the component tables (peds `0xDCECE4C` slot 0x32, vehicles `0xDCDBC74` slot 0), world position at +0x70 |

## Limits

- The sound goes through SceShellUI's audio output, not the game's mixer: no ducking for phone calls or cutscenes, and
  the game's volume sliders do not apply.
- The live label briefly plays the neighbouring station (a quarter second).
- 01.002.001 only (viradio idles on any other version).

## Build

```
make PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
```

Uses the decoders in `../third_party`. One thread only: the payload's main loop hung for good when the loudness meter
ran in a second thread.
