# ACCF audio reference (USA Rev 0)

`AUDIO_IDS.csv` contains all 9,244 sound IDs from the original `files/Sound/rv_forest.brsar` (RSAR 1.4). IDs are the zero-based INFO sound-table indices. Exact names come from each sound's INFO label index into SYMB. The `format`, file IDs, bank index and group IDs are native metadata; the group column lists the union of groups containing referenced files, not necessarily a list of groups that must all be loaded. The category is derived from the original label prefix. Readable aliases are interpretations of the native names and known game contexts, not fresh listening tests. Untranslated labels are deliberately retained. Some entries are dummy, silence, voice syllables, variations, or alternate sequences rather than distinct audible effects. No game audio is distributed.

- 244 BGM/stream labels (including 75 MU and 79 KK entries, with a test entry), 8,553 SE labels, 312 animal-voice labels, 129 SEQ labels, 6 TV labels.
- The title screen is `19C3 STRM_TITLE`; town hourly tracks are `1A11`–`1A28`; city tracks include `1AA3 BGM_TOWN_EARLY`, `1AA4 BGM_TOWN_DAY`, `1AA5 BGM_TOWN_NIGHT`, `1AA6 BGM_TOWN_MIDNIGHT`.
- `17BA SE_tree_crush`, `1991 SE_KanHitHead`, `1992 SE_KanKorogaru` (see CSV for exact labels), `1A94 BGM_BEE_CHACE`.
- The music browser matches native labels and aliases case-insensitively; the restored SFX browser lists native labels and aliases, with search and five results per page. All sound IDs can still be entered directly in SFX. Press A on a search result to preview it; Left/Right changes pages. Submit an empty search to clear it. Music browser restricts IDs to BGM/STRM labels, including the K.K. catalog. Some tracks have native playback constraints.

## Free Audio Heap

The Audio page shows the current native scene audio heap's available KiB. Choose **Free Audio Heap (Preview Banks)** to stop the trainer's own sound preview/music request, cancel queued preview playback and wait until the asynchronous native loader is idle. The trainer records a native NW4R SoundHeap SaveState before adding its first cross-scene bank. Cleanup rolls back to that state using SoundHeap LoadState, with the native disposal callbacks. The game's pre-existing allocations stay in place. No shared heap Clear or raw free is performed. Subsequent preview loads can reuse the checkpoint.

The trainer checks the frame-heap identity, section level/tail, scene and group, and monitors native group loads for foreign allocations. Cleanup is refused if ownership cannot be established (including a scene change sharing the same heap), if the loader is not ready, or while a priority-zero audio request is active. In that case change to a room with a different native audio group so the game can rebuild its scene sound heap. Audio playback and heap rollback on actual Wii/Dolphin still need runtime testing. This does not guarantee compatibility with a mod that bypasses the native allocator or modifies the audio heap directly.

To regenerate the catalog from your own original game file:

```
python generate_audio_catalog.py path/to/rv_forest.brsar
```

## Music names
All 244 BGM/STRM entries have readable aliases in the full catalog. 75 MU airchecks and 75 KK live sequences are paired by the native numbered labels. The test and three invalid-request sequences are named separately. The English K.K. song titles were cross-checked against the City Folk numbered song list (https://animalcrossing.fandom.com/wiki/K.K._Slider_song_list_(City_Folk)); spellings are ASCII for the native trainer font. Other aliases describe the native label/context; they are not individually auditioned. Hourly weather variations are not separate BGM IDs in this archive: 24 hourly IDs are listed, not invented rain/snow IDs. The native game's channel selection controls variations.

## Automatic cleanup (v0.0.19)
Automatic cleanup is always enabled. When the last trainer-owned sound or music request ends, the trainer waits for native playback and the loader to settle, then uses the same guarded checkpoint rollback. A replacement preview can reclaim old banks before loading new banks, without discarding the queued replacement. Music and sound effects can coexist; cleanup waits until neither is active. Closing HOME does not stop intentionally playing music. The manual button remains available. Foreign allocations, changed heap ownership and priority-zero audio still prevent rollback; the normal scene unload remains the fallback.

In v0.0.21 both browsers use the same on-screen QWERTY search and pagination; search by label, alias, or hex ID. Unidentified SFX display formatted native labels, not invented audible descriptions. Direct hex playback remains available with an on-screen hexadecimal keypad.

## Continuous browser navigation (v0.0.21)
Down from the final displayed result advances to the next page and selects row 3, the first result. A plays that sound without leaving the list. Left/Right page directly to row 3. The last page stays selected when there are no further matches.
