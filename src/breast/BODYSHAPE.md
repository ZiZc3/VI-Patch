# Body Shape rows (VI-Patch 1.9.8)

Seven own rows in the VI-PATCH tab. Section **Mandy** (above Body, section index 10): Mandy Outfit (0 = untouched, 1-9 = the n-th ready outfit of the current character, LeonidaMenu "Ready outfits" table 0xB50C730, applied through the appearance request create/start/poll/apply), Mandy Hair Style (0 = untouched, n = n-th female hair style, wardrobe category 0x864B03AE, sorted by item hash, put on top of the outfit). Section **Body**: Breast Cosmetic Volume, Breast Spacing, Breast Height, Breast Volume, Breast Lift. They belong to the payload group **Breast settings** (vipatch.txt, default 0; needs "Unlock hidden settings"). The data lines are `gBR` in `patches.h`; build: `src/build_patches.sh` (gen.py starts from `patches.h.orig`, the 1.9.5 file).
They drive the four LeonidaMenu body-shape wardrobe categories `0x1f4b44fb`, `0xe6ddd8d7`, `0xe740422f`, `0xe52a2d00`, `0x7bea1930`
(`Breast Cosmetic Volume`, `Breast Spacing`, `Breast / Chest Height`, `Breast / Chest Volume`).

## Pieces

| Piece | Where | What |
|---|---|---|
| rows | `patches.h` (group gBR "Breast settings") | 5 rowrecs (RVA 0xE7C5A00.., bss tail: the data-segment gap at 0x9EC9BD0 is used by the game and blackened the world), 5 state records (0xE7C56D0..), values 0xE7C7D5C..0xE7C7D68, section hash `joaat("vip_section_body")` index 11 |
| row list | 0xE7C5900 (ROWTAB v2 at 0xE7C5900, 28 rows) | the loader at 0x8F6B954 now reads it (the old 0xE7C72C0 table had one free slot) |
| text | table 2 at 0xE7C5B90 | the lookup cave 0x8F6B880 jumps (not-found path, 0x8F6B8B1) to the chain code at 0x8F6B660 (`chain.asm`), which searches table 2 and then does the original prologue |
| engine | own block 0xE804000 (`breast.c`, 3261 B), state 0xE806000 | hook: `call 0x401050` (script lock) in the GET_ENTITY_COORDS handler, RVA 0x6B5D311 -> entry |
| payload | `vipatch.c` `bs_tick()` | restores the saved values at first sight (`breastrow.txt`), saves changes, writes the engine lines (code first, hook last) when a row is not 0, sets the row maximum from the engine's item counts |

## Engine (breast.c)

Once per frame, under the script lock, `bs_check` decides (cheap, no natives). `bs_act` runs after the lock is released:

1. Scan the wardrobe pool (0xE95FB08 registry, buckets 0xD0 B x 16 slots of 12 B) for the four categories, keep at most 32 keys per category, sort as u64, item hash = low 32 bits. Same as LeonidaMenu `bs_scan` (these four categories need no Build filter).
2. `pass`: alloc a request handle (native 0x6FAEFA0), fill it from the player's current look (native 0x6FB2990), read its items, for every category whose row differs remove the category's items (native 0x6FB1940) and set `{item, 0x44E21C90}` (native 0x6FAF1D0); validate (0x60383B0), start streaming type 6 (0x1D07E80).
3. `stream_poll`: when the token is ready (native 0x6FADD30) apply it to the player (native 0x6FACBF0), release (0x2EEE7D0, native 0x6FAEEA0). 301 frames at most.

Row 0 puts back the item the ped had before the first change. A new ped (load, respawn, swap) resets the bookkeeping and the engine puts the body shape on again 90 frames later; with a row set it also looks again every ~20 s.
Same call sequence as LeonidaMenu `wd_tick` (teleport_wd.inc), several categories in one request.

## Tested

Host test `test_engine.c` (engine against a mock of the game: pool scan, sort, clamp, restore, new ped, streaming timeout): all pass.
`verify.py` walks the generated menu data like the game's loader (list -> state -> rowrec -> text) and finds all 27 rows with their texts.
Not tested on a console.

## Known limits / risks

* One more hook in the script thread. It is a different handler from the Mandy patch (PLAYER_PED_ID), but both use the script lock.
* If the Mandy patch rebuilds the look (hat / clothes save), the periodic re-check puts the body shape back within ~20 s.
* The row menu limits (rows per page, section index 11) are not known from the game: if the VI-PATCH tab misbehaves, remove the four rows by using the 1.9.5 payload.


## 1.9.9: Mandy section (Outfit, Hair Style)

* Rows: ROWS[5] = Mandy Hair Style (value RVA 0xE7C7D70), ROWS[6] = Mandy Outfit (0xE7C7D74); rowrecs 0xE7C5B90 / 0xE7C5BE0, state records 0xE7C5520 / 0xE7C5588, section hash `joaat("vip_section_mandy")` index 10, text table 2 moved to 0xE7C5C30 (790 B).
* Engine (breast.c): NCAT 6, hair = category 5 (female filter `is_female`: LeonidaMenu tag walk, property 0x3A57A0FC), item cap MAXI 96, scratch keys in BS. New phase 2 (`outfit_start` / `outfit_poll`): create 0x02EC0430, start 0x01D07E80 (mode 0), ready 0x6FADD30, apply 0x6FACBF0, release 0x02EEE7D0. After an outfit was applied, `touched[]` is cleared and the breast / hair rows are put on top again (90 frames later).
* BS_t is 0x1C20 B (n at +0x20, nout at +0x38, fail +0x9AC, status +0x9B4; status 5 outfit applied, 6 failed, 7 number too high, 8 request failed).
* Row 0 = untouched: setting Outfit back to 0 does not undo the outfit (it stays until the ped is rebuilt).
* Own switch: vipatch.txt `Mandy outfits & hair=1` (default 0), independent of `Breast settings`. gen.py makes three variants of the shared row list: gBR (5 breast rows), gMO (2 Mandy rows), gBM (all 7; the payload applies it when both are on). bodyrows.txt keeps the values of the rows of a group that is off. bodyrows.txt now has 7 numbers (an old 5 number file still reads).
* Not tested on hardware at the time of writing.

## Outfit list diagnostics (1.9.9b)

The ready-outfit table (0xB50C730) is keyed by `*(ped def + 0x68)`. Reported: with Combat Ready Mandy on, the Outfit / Hair rows gave Lucia's looks. The engine now (a) remembers key, model (def+0x21C), count in BS (+0xA20), (b) when the model is cs_mandy (0xD7C0CDFF) and the key found a list of another size than 9, uses the single table entry with 9 outfits. The payload logs `outfits:` lines (player ped def / key / model and every table entry key / count / first outfit hash) when the ped changes and when the Outfit row changes. The Hair Style row is still the wardrobe's female hair list (Lucia's wardrobe); Mandy's own hairs come with her ready outfits and are not separated yet.

## 1.9.9c: outfit list of the real player ped

Log of the first test: after the Combat Ready Mandy swap `LOCAL_PED` (0xE0DBCB0) still holds the Lucia ped (def key E472B687, asset 6B13B6B43F959856); the Leonida menu reads the same pointer, so it lists Lucia's outfits too. The engine now takes the ped def from the entity of PLAYER_PED_ID (`F_ENTITY_FROM_HANDLE`), like LeonidaMenu's outfit_tick does for the appearance, for the ready-outfit key. The outfit count is refreshed every 128 frames outside the script lock (`pad_` flag), not under it.

## 1.9.9d: Mandy's list by model key

Second log: the PLAYER_PED_ID entity of Combat Ready Mandy is also Lucia's definition (key = model = E472B687; key equals the model hash +0x21C). So the Outfit row no longer asks the ped: it uses the ready-outfit table entry of cs_mandy's model hash 0xD7C0CDFF (the one LeonidaMenu GAME_MANDY_MODEL_HASH names) and creates the request with Mandy's asset 0x95460BFDB3907738 (not the ped's Lucia asset). If the entry is missing the row does nothing (count 0 in the log: "has 0 ready outfits").

## 1.9.9e: Mandy Hair Style = the hair of a Mandy outfit

The row is now 1-9 = the hair style (category 0x864B03AE) and hair colour (0x83BC550A) items that Mandy's n-th ready outfit puts on the ped. The engine learns them: 60 frames after an outfit was applied by the Outfit row it reads the ped's look (alloc + fill, no apply) and keeps the two items with their variants in `BS_t.mh[n-1]`; `mandyhair.txt` (9 lines `styleItem styleVar colourItem colourVar`) keeps them across launches (the payload writes them back into BS at first sight and logs `Mandy hair learned`). The hair row then sets those two items on top of whatever outfit is worn (pass(): categories 5 and 6 follow the one row, items from mh). Until outfit n has been applied once the row does nothing for n (status 9). Wardrobe female hair list and its MAXI 96 cap are gone; BS_t is 0x960 B (n +0x24, fail +0x344, status +0x34C, dkey +0x3B8, mh +0x8C8).

## 1.9.9f

* Mandy Outfit / Mandy Hair Style rows start at 0 at every launch (bodyrows.txt only restores the five Breast rows). A restored outfit number put the engine in the game at launch and fought the game's own clothes change.
* A new ped no longer re-applies the Outfit row (the game's clothes change makes a new ped, the log showed `ped changed` for it). The Outfit row is applied only when it is changed.
* The `outfits:` table dump is gone from the log.

## 1.9.9g (diagnostics for Combat Ready Mandy outfit changes)
The Combat Ready Mandy code is the same as the standalone XML entry (checked instruction by instruction: same code, same game addresses, only its
state moved to RVA 0xE80A0C0). To see why a wardrobe change is not kept, the swap state is now logged to payload.log as "Mandy state: ..." whenever
it changes: stage, done, wardrobe type-6 requests seen by the guard hook, requests remembered, fix-up runs and the fix-up result
(1 nothing to do, 2/3 applied, 100/101 skipped: the ped is not the dressed one). Four counters (State.dg_*) were added; no behaviour change.

## 1.9.9h (Combat Ready Mandy: late second wardrobe fix-up)
Log of 1.9.9g: every outfit change was caught (type6 seen) and the fix-up applied (result 3), yet the player saw Mandy's original look return. The fix-up
ran the frame after the game's request started, so the ped's current look (R) could still lack the new clothes and the game's own request could land
after ours. Now a second fix-up runs 24 frames later (LATEWAIT in mandy.c, State.late), taking the ped's look at that point. A new wardrobe request
cancels a waiting second pass. Result codes: 1-3 first pass, 21-23 late pass, 100/101 skipped.

## 1.9.9i (diagnostics: what the wardrobe fix-up sees)
1.9.9h log: the late pass ran (result 23) and the look still went back to Mandy's default. payload.log now also gets "Mandy fix-up look: ..." per fix-up:
items of the ped's current look, of Mandy's look, how many equal Lucia's / Mandy's, how many differ from Lucia's (the player's picks) and how many
the remembered wardrobe request holds. State grew by 24 B (reservation 0xE80A0C0..0xE80A140). No behaviour change.

## 1.9.9j (Combat Ready Mandy: the guard copies the wardrobe picks)
1.9.9i log: at every fix-up the ped's look equalled Mandy's exactly (39 of 39 items, none differing from Lucia's) and the remembered request held 0 picks, although
the guard had counted requests with real items. The game's request is gone one frame after the guard sees it, so the fix-up never saw the player's clothes.
The guard now copies the request's item pairs into State.snap (up to 64) right when the game applies it; touched / npicked / addpicked read that copy.
It is cleared after the first fix-up (the late pass then sees the picks in the ped's own look). State is now 620 B (reservation 0xE80A0C0..0xE80A340).

## 1.9.9k (diagnostics: every wardrobe request on the dressed ped)
1.9.9j log: the three type-6 requests the guard saw held no real items at all (remembered 0), and the ped's look never differed from Lucia's/Mandy's.
So the player's clothes are not in the type-6 requests. The guard now also stores type, item count and items of EVERY request applied to the dressed ped
(State.dg_ty / dg_any / dsn; reservation 0xE80A0C0..0xE80A540) and payload.log gets "Mandy wardrobe request #n: type T, N items, M set: item:variant ...". No behaviour change.

## 1.9.9l (Combat Ready Mandy: wardrobe fix-up modes, /data/vi-patch/mandywardrobe.txt)
1.9.9k log: a wardrobe change arrives as a type-6 request with 43-44 items of which ONE is set (the pick, e.g. dc09f658:1e2f0834); our fix-up answers with a type-2
request that also carries it, and then the game sends another type-6 one: the two keep alternating. The ped's data does hold the pick, yet the look goes back to Mandy's.
So the fix-up now has modes, chosen with the first number of mandywardrobe.txt (created on first launch, default 3, read at every game launch; restart GTA VI only):
0 = first pass + late pass (1.9.9h-k), 1 = no fix-up at all, 2 = only when Mandy's look or a pick is missing from the ped's current look, 3 = one pass 24 frames later.
State.mode at RVA 0xE80A538 (reservation 0xE80A0C0..0xE80A560).

## 1.9.9m
Mode 3 (one wardrobe fix-up 24 frames after the game's own change) confirmed on the console: Mandy keeps the picked clothes. It stays the default (mandywardrobe.txt). The on-screen
"Mandy: ..." messages are removed; payload.log keeps the "Mandy state / fix-up look / wardrobe request" lines.

## 1.9.9n (the Mandy Outfit row no longer changes the hair)
Before an outfit request is started the engine reads the ped's hair style / colour (BS.keep, bit mask BS.keeph). After the outfit has landed (the hair of the outfit is learned first, at
60 frames) one ordinary pass puts the old hair back (hair row 0; a non-zero hair row still wins). Wait after an outfit: 64 frames (150 when a breast row is on). A restore that is still
pending keeps its older snapshot; a new ped clears it. BS_t grew by 24 B (keep[2], keeph). test_engine.c: new check "outfit does not change the hair"; all checks ok.

## 1.9.9o (Hair Style row = Mandy's distinct hair styles)
Mandy has 3 hair styles, but the 9 outfits share them, so the row had clones. The engine now lists the learned hairs once each (BS.dh / BS.ndh, in outfit order): the Hair Style row
goes 0..N (N = distinct learned hairs, 9 until anything is learned) and n applies dh[n-1] (style + colour). Picking an outfit once learns its hair (mandyhair.txt as before), so
the three styles appear as the outfits wearing them have been picked. BS_t +144 B (reservation 0xE806000..0xE806C00). test_engine: range = distinct hairs, a duplicate is listed once.

## 1.9.9p (Combat Ready Mandy: back to Mandy sooner after a wardrobe change)
Report: after closing the wardrobe she stays Lucia for ~20 s. The wait is 24 script frames (not seconds), so the time is more likely Mandy's face/hair streaming back in.
The fix-up wait (mode 3) now starts streaming Mandy's asset at once and every 8 frames (mstream), instead of only when the fix-up runs. The "Mandy state" and "Mandy wardrobe request" log
lines carry a millisecond timestamp, so payload.log shows how long each step takes.

## 1.9.9q (the wardrobe fix-up waits in real time)
1.9.9p log (timestamps): wardrobe request at 8489768 ms, fix-up at 8502423 ms = 12.7 s for "24 frames". The swap code only runs when a script calls PLAYER_PED_ID, about twice a second,
so a frame count is seconds. The wait is now real time: the payload measures the TSC rate once per game launch (State.tscms) and the code compares rdtsc against the time of the last
wardrobe request (State.t0). Default 2500 ms; second number of /data/vi-patch/mandywardrobe.txt (e.g. `3 2500`, 200..60000). If the TSC rate cannot be measured the old frame count is used.

## 1.9.10
Combat Ready Mandy was removed from the payload (mandy/ is no longer built). The outfit and hair rows are unchanged and use the old "Mandy replaces Lucia" model swap instead. Not tested on hardware.
