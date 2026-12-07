# Town / shops / museum editor (RUUE01 Rev 0)

All edits are made to the live town save buffer, not directly to NAND. Back up your save first. Use the ordinary game's save process to persist changes. While the trainer is open, the world is paused. The new pages require a loaded town with native field creation state 5 or 8 with no active network session. Do not load old emulator states over a new build.

## Town

- Grid: the 7×7 map shows all 49 acre type IDs. Select a row with up/down and column with left/right, then A to edit the acre. X/Z 0–6 selects one of 49 acres. Acre type is a hex value from 00–B7; edits are limited to the same native block kind, preserving river/cliff/facility topology. The low acre flag can be toggled. The 25 inner acres (X/Z 1–5) have 256 tiles each. Select tile X/Z 0–15. Ground item is a hex ID (valid field object 00–E4, canonical inventory item, or FFF1 empty). Grass wear is decimal 0–255; buried/watered are toggles. Edit from the outdoor town only; use Reload Current Scene to rebuild the field. Load Current Position selects the current acre and tile if in the usable town field. Ground item opens a submenu for hex entry or fuzzy search including all 229 field IDs (not available in pocket/shop searches). Grass is clamped to native ground limits.
- Villagers: all ten resident slots; inspect names, edit existing friendship with the selected saved player (-128..127), moving-out state, clothing, wallpaper, carpet and held item, plus jump to the raw RAM editor. Edits to saved attributes may only appear after the actor is recreated. No automatic villager replacement, move-in initialization, building relocation, or name/identity rewriting is implemented.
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

## v0.0.21 additions
Town Grid prompts to select current player tile or choose a grid. Town Name is edited from Town. Shops > Services includes the native Nook stage setter (outdoors), catalog editor and auction inspection. Read TOWN_FLAGS.md and PLAYER_FLAGS.md for named and unidentified flag positions.
