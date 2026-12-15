# Town / shops / museum editor (RUUE01 Rev 0)

All edits are made to the live town save buffer, not directly to NAND. Back up your save first. Use the ordinary game's save process to persist changes. While the trainer is open, the world is paused. The new pages require a loaded town with native field creation state 5 or 8 with no active network session. Do not load old emulator states over a new build.

## Town

- Grid: the 7×7 map shows all 49 acre type IDs. Select a row with up/down and column with left/right, then A to edit the acre. X/Z 0–6 selects one of 49 acres. Acre type is a hex value from 00–B7; edits are limited to the same native block kind, preserving river/cliff/facility topology. The low acre flag can be toggled. The 25 inner acres (X/Z 1–5) have 256 tiles each. Select tile X/Z 0–15. Ground item is a hex ID (valid field object 00–E4, canonical inventory item, or FFF1 empty). Grass wear is decimal 0–255; buried/watered are toggles. Edit from the outdoor town only; use Reload Current Scene to rebuild the field. Load Current Position selects the current acre and tile if in the usable town field. Ground item opens a submenu for hex entry or fuzzy search including all 229 field IDs (not available in pocket/shop searches). Grass is clamped to native ground limits.
- Villagers: all ten resident slots; inspect names, edit existing friendship with the selected saved player (-128..127), moving-out state, clothing, wallpaper, carpet and held item, plus jump to the raw RAM editor. Edits to saved attributes may only appear after the actor is recreated. Villager replacement is available through the resident actions menu (see below); building relocation is not performed.
- Town flags: all 64, including unnamed bits, via the native set/clear functions. Public works flags can trigger native behavior later. Do not toggle unknown flags unless debugging on a backed-up save.
- Town fund and settings: public works Bells (0–999999999), perfect-town days, native fruit (9000/9004/9008/900C/9010), grass shape (0–2), gate style (0–2), villager house style (0–4), public works vote days (255 means none). Setting the fund does not automatically award a project; the normal day-change logic and flags still apply. Grass/gate/house style changes are outdoor-town only.

## Shops

- Nook's four stages share a 36-slot stock array. Not every slot is displayed by every stage. Able Sisters 14 slots; Redd 3; GracieGrace 23. Each saved stock slot shows its item ID/name (where the loaded item database supports it) and sold byte. Select it to replace its canonical item ID, fuzzy-search a replacement or toggle sold status. Leave the relevant shop before editing and re-enter it afterward. An incompatible item category may not be rendered or sold properly by the native shop; choose a matching category. Daily/weekly restocks may overwrite changes. Able Sisters' design slots refer to separate pattern records; changing a slot does not change the underlying pattern.
- Joan and Nook turnip prices: Joan's buy price plus all 14 AM/PM prices (Sunday through Saturday). Values use native money setter.
- Auction house: inspect the nine saved listing slots, sold status and minimum price; read-only to avoid corrupting settlement/bid records. Other services do not expose this persistent retail stock format. Their service transactions, catalog orders and shoe/hair inventories are not implemented as editable stock here.

## Museum

Fossils 58, fish 64, insects 64, paintings 23. Select a section to fill, clear or edit individually; bulk operations need a second A press. Fill preserves existing donors and credits the currently selected valid resident (or departed donor if no resident is selected). Individual A toggles donation, +/- cycles valid donor IDs, left/right changes pages. 0 = none, 1–4 = resident, 5 = departed donor. Leave the museum before editing; reenter to see exhibits. The completion timestamp is updated/reset through native routines. Filling does not emulate donation dialogue, update the player's encyclopedia or award completion gifts directly.

## Meteors

Select 1–256 per request, +/- changes by 16. Up to 4,096 pending stars; batches use the original 16 star slots, skipping occupied slots and waiting 90 updates between batches. Pending events stay queued while indoors, paused, or the sky actor is unavailable. Reset Sky clears pending events. Thunder unchanged (1–16 per request, 64 queued).

## Save layout

Offsets relative to dSaveTown_c: animals 0x21B20 (stride 0x3040), public works fund 0x5EC7C, shops 0x5EC80, town info 0x68372, main field 0x68414, museum 0x7352A, flags 0x735C3. Shop stock offsets relative to shops: Nook 0x4448, tailor 0x4400, Redd 0x450C, Gracie 0x4520; each stock stride 4. Donation nibbles relative to museum: fossil 0, fish 0x1E, insect 0x3F, painting 0x60. See supplied decompilation headers for structure details.

### Item keyboard
Press A directly on a ground item, shop item, native fruit, or villager clothing/wallpaper/flooring/held item. Enter a fuzzy name or four-digit/0x-prefixed hex ID using USB keyboard, then select a result. Ground search alone includes field objects. Category-specific searches filter before ranking. B cancels without editing.


## Villager slot menu

Select HOME > Town > Villagers > Slot. Occupied slots open with Villager Properties, Teleport to Villager, Teleport to House, Friendship / Clothing / Items, Villager Actions / Raw Memory, and Teleport Villager to Me. Empty slots offer Spawn Villager and Restore from SD.

Use Up/Down to scroll through the villager menus. Down on the last row selects the first row of the next page; Up on the first row selects the last row of the previous page. The first and last pages wrap, including single-page submenus and empty search/backup lists. Left/Right paging and value editing remain unchanged. The moving-in/home-stay line is read-only.

- Teleport to Villager resolves the live actor using its native resident-record pointer and uses the existing actor teleport routine. If the resident is not loaded but their saved schedule indicates they are at home, it requests the native house scene. An unloaded resident elsewhere cannot be located reliably; the trainer reports this instead of guessing coordinates.
- Teleport to House enters the selected slot's native house scene (0x11 through 0x1A) after checking the saved house location and native spawn availability. This does not move the house. Both teleport options require an active local player, no dialogue, no loading or saving, and no network session.

## Villager replacement

1. Back up the town and start the patched game from a fresh boot.
2. HOME > Town > Villagers. Select the resident, then **Villager actions / Raw memory > Replace villager**.
3. Search by a native name or four-digit/0x-prefixed hexadecimal NPC ID. Submit a blank query for the entire loaded roster. LEFT/RIGHT changes pages. Residents already in town can also be selected. Duplicate identities are disambiguated with a distinct native origin-town number.
4. Review the old and new names and confirm. The default selection is Cancel. Reload the area before checking the result. Save normally to persist changes.

Existing slots retain their building-list entry. Select an empty slot and Spawn Villager to initialize a new resident; a new house requires outdoor town and a free native building site. Native `dAnimal_c::init` initializes a fresh resident from `dNpcSetup::getList`, including identity, personality, clothing, furniture template, wall/floor, default memories and wishes. `mSetupLoaded` remains clear so normal NPC resource loading can supply setup data. Native umbrella selection, appeared/moved-out bookkeeping, outdoor queue and animal-save checksum routines are reused. Old friendship, memories and requests are not transferred. The native appeared flag routine ignores IDs outside its vanilla bitset rather than indexing past its bounds.

### Deluxe compatibility

The loader now reads the count from the live `dNpcSetup` pack and verifies the returned pointer, all entry IDs, uniqueness and personality values. Vanilla has 210 entries; The capacity is 512 distinct IDs (0–511), not a requirement that they are contiguous.

The replacement browser constructs a temporary native `dAnmPersonalID_c` from each template and calls the existing `getName(language)` engine function. The existing ASCII Trainer renderer falls back to the engine's English name for non-ASCII characters. Hex search remains available. This is not a Unicode rendering upgrade. Deluxe's own setup resources must remain installed for its villagers to load.

### Delete, SD backup and restore

From the same actions menu:

- **Backup Villager to SD:** writes the full `0x3040` native record, town identity, slot, house coordinates and template fingerprint. Files are named after the resident, with an ID and snapshot number, for example `Bob-007D-0001.AVB` and `Bob-007D-0002.AVB` (illustrative IDs). No existing file is overwritten. Native FAT directory lookup confirms the filename is unused before opening it, and checksum/readback checks confirm successful writes. Backups are stored in the SD root.
- **Delete Villager:** invokes native house removal, moved-out bookkeeping, resident clear, outdoor queue compaction and save checksum updates. Backup first if you want to undo deletion. The native game can still move in another resident later.
- **Restore Villager from SD:** select any existing or empty destination slot, open the picker, choose a backup and confirm. The picker enumerates real SD files, including legacy `Vttttss.BAK` and named `.AVB` files of the expected size. Up to 512 files can be listed; LEFT/RIGHT changes pages and Refresh rescans. It validates size, checksum, native record identity and supported template ID/personality before committing; the exact template fingerprint no longer has to match. Duplicate residents are accepted, with native identities disambiguated when needed. Backups from other towns are accepted; the restored record is assigned the current town as its home while retaining its original town identity and saved history except for origin-number disambiguation on duplicate identity conflicts. Existing destination house positions are retained; an empty slot uses the saved house position if available in the same town, or lets the native building planner choose an unoccupied site. Reload the area, and save normally to persist changes.

The per-action player-house, dialogue, actor-loaded, moving and event gates have been removed as requested. The Town Editor itself remains local/offline and requires a valid town save with no loading/saving in progress. There is no direct NAND write. Backups can be restored across towns with the relevant villager template available. Old town/player-specific memories and quest references are retained; full cross-town gameplay compatibility has not been tested. The record does not include town-wide quest structures. The single town sickness record is cleared or reinitialized when replacing/deleting/restoring a sick resident; shared sickness visit progress is not backed up. Changing a resident while its actor or a related event is active may leave stale state until the native area/actor reload; this has not been gameplay tested.

### Villager properties

Select an occupied slot under Town > Villagers; **Villager Properties** is the first row. Up/Down selects and wraps through the fifteen editable rows across three pages. Left/Right changes the selected property or cycles Emotion; A changes the property or opens the Emotion picker. Moving In is editable through native moving-in and boxed-furniture routines. D-pad focus persists until deliberate pointer movement. Place toggles home/outside; Daytime Plan sets the saved day placement; Sleeping toggles the native asleep state; Sick starts/clears the native illness request and town sickness record; Moving Out toggles the native moving flags. Home Stay is also displayed. The native scheduler can update place or sleep again when the scene is loaded or time changes. This is not a permanent schedule override or a live actor teleport. The game permits one sick resident at a time; starting illness will not overwrite an existing quest. Native save checksums are updated.

### Villager teleports

The slot overview offers **Teleport to Villager** and **Teleport to House**. The first finds a currently loaded native resident actor by its exact save-record pointer (including residents visiting another house). If not loaded and the saved schedule indicates home, it uses the villager's native house scene entrance. Unloaded outdoor or visiting actors are not assigned guessed coordinates. The house option enters the selected resident's house through the native room transition, even if the resident is outside, when the game accepts the request. Both require offline, ready gameplay with no active dialogue, save or scene load. The trainer closes on success. No actor is spawned and no resident save data is modified. In-game testing is required.

**Locked Out:** Properties page 2 toggles the native lost-key request. Starting it creates a native key, 12-hour request and town lost-key record, sets the resident outside and queues them for outdoor loading. Native dialogue and fishing use that record; reload the area for actor changes. Only one lost-key quest may exist in a town, and unrelated active quests are not overwritten. Turning it off clears the request and updates the native cooldown and save checksum.

**Emotion:** Properties > Emotion offers Normal, Happy, Angry and Sad. Offline outdoor town only. Uses the native entry timer and the live actor's pending mood handoff, so native dialogue, walking animations, particles and sound effects control the result. Mood duration is adjustable from 1 to 18 minutes (native 16-bit timer limit), default one minute. It may be reset by native schedules and is not a persistent save edit.

**Teleport Villager to Me:** available on each occupied slot overview and moves only that resident to a safe nearby cell. **Teleport All Villagers to Me:** available on both roster pages and moves all eligible residents. Both use the same native placement checks. Uses native free-unit and ground-height checks to assign separate nearby cells to resident actors, including ordinary offscreen wanderers that the native game makes visible. Reports moved/total and queued native spawn requests. Requires outdoor town, no active dialogue or online session. Indoor and sleeping residents can be sent outside by the native action transition or requested through the native NPC constructor when an actor slot is free. The stock five-actor resource pool is retained; busy, sick, moving and unsupported actors may be skipped, and the native scheduler can send residents home again. Runtime tests are pending.


Friendship, moving-out, clothing, wallpaper, flooring and held-item editing remain under **Friendship / Clothing / Items**; replacement, raw memory and SD operations remain under **Villager Actions / Raw Memory**.

### Regional verification and limits

`generate_villager_bindings.py --cf-decomp PATH --usa-dol PATH --pal-dol PATH` regenerates optional bindings from private original binaries and the decompilation maps. Ordinary builds require no original binaries.

**Friendship:** Editing friendship with the selected player now creates a missing native memory record on demand. The game’s own memory allocator can reuse an old nonlocal/departed-player memory when needed; if no slot is available, the edit is refused. The selected player’s name is shown in the UI.

### Additional villager quests and speech

Properties page 2 includes Fleas (live outdoor actor only), Item Request (exact insect, fish, fossil or clothing item from the searchable picker), Hide and Seek, Appointment, Delivery Request, and Nickname. Page 3 includes Greeting. Furniture requests use native category matching rather than exact item matching and are excluded from this picker. Item requests have a one-week deadline and do not overwrite existing quests. Hide and Seek and Delivery queue native dialogue offers; speak to the villager for native initiation, subject to the normal offer eligibility and chance. Appointment supports a later time today (06:00–21:59) at either the player's or villager's house, subject to native availability. Nickname (8 characters) and Greeting (16 characters) edit the selected player's memory record using the trainer's ASCII keyboard; submit empty text to reset. New native bindings are checked before use, and the game retains its quest availability limits. Fleas are not a permanent save flag.
