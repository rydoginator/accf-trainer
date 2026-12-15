# Animal Crossing: City Folk Trainer

An in-game trainer for Animal Crossing: City Folk. Edit your player, inventory, town and environment, browse the game's native data, and access debugging tools without leaving the game or using an external memory editor.

The trainer runs through Riivolution and uses the Wii Remote's HOME button to open its menu. It works offline and uses native game routines wherever possible.

**Version 1.0** · [Downloads](../../releases) · [Installation](#installation) · [Controls](#controls) · [Build from source](#build-from-source)

![ACCF Trainer main menu showing player, items, rooms, actors, weather, time and other tools](resources/main-menu.png)

> **Back up your town before using this mod.** Start the game from a fresh boot after changing patches. Do not use save states made with another version of the trainer.

## Features

### Player and inventory

Edit the active player or select another resident's saved record. Change Bells, all 15 pocket slots, all 160 closet slots, appearance, player name, mail, the four emoticon slots and player flags. Movement tools include XYZ coordinates, speed multiplier, horizontal noclip and eight session-only teleport bookmarks.

![Player editor with Bells, inventory, closet, movement, appearance, flags and animation options](resources/player-editor.png)

### Item browser

Search the native item database by name or hexadecimal item ID. Browse matching results and give items directly through the trainer without using in-game chat or memorizing item codes.

| Item database search | Search results for axe |
| :---: | :---: |
| <img src="resources/item-browser.png" alt="Item database search" width="420"> | <img src="resources/item-search-results.png" alt="Search results for axe" width="420"> |

### Rooms and actors

Browse room IDs and warp to locations around town, player houses and other scenes. Inspect native actor profiles and positions, adjust actor movement, request NPC animations and browse player actions and animations. Fish and insect tools allow editing live creatures through their native managers, changing their species or coordinates and teleporting to them.

![Room browser listing town outdoors and player house floors](resources/room-browser.png)

### Town, shops and museum

Edit acres, terrain, ground items, native fruit, town name, residents, town flags and shop stock. Change Nook's store stage, edit the catalog. The museum editor tracks fossil, fish, insect and painting donations. The nightly town editor can replace a resident using the loaded native villager database (210 vanilla or 454 Deluxe villagers), retain their house location, and initialize a fresh resident record. The resident slot opens with Properties, Teleport to Villager, Teleport to House, friendship/items, the actions menu (delete, named SD backups, and restore picker), and Teleport Villager to Me. The roster list offers Teleport All Villagers to Me. Properties includes editable Moving In and the native Normal/Happy/Angry/Sad mood selector with adjustable duration, native lost-key, flea and quest controls, and per-player nickname/greeting editing. Empty slots support spawning, duplicate villagers are allowed, cross-town restores use native house placement when necessary, and friendship edits create missing native memory records. Indoor/sleeping villager summon uses native actor handling within the stock actor pool. See [villager replacement and safety limits](docs/TOWN_EDITOR.md#villager-replacement-11-nightly).

![Museum donations editor showing fossil, fish, insect and painting totals](resources/museum-donations.png)

### Weather, time and sky effects

Change the native game clock offset. Override weather with clear skies, rain or snow at different intensities, change sky effects, or restore the game's normal weather. Reload the world separately when needed.

![Weather override menu with automatic weather, clear skies, rain and snow options](resources/weather-editor.png)

### Music and sound effects

Browse the game's music and sound-effect library by name, native label or hexadecimal ID. Override background music, preview sound effects, play the hourly chime or town tune, and restore normal music. The trainer supports cross-scene sound loading and automatic audio heap cleanup.

![Audio tools showing music browser, sound effects, hourly chime and town tune](resources/audio-tools.png)

### Memory editor and developer tools

The built-in memory editor displays live RAM in hexadecimal using big-endian values. It supports typed reads and edits. The Tools menu includes a command console, movement and teleport tools, fish and insect editors, and world and scene reloading. The main menu also provides game reset and access to Nintendo's original Wii HOME menu.

| Live RAM editor | Tools |
| :---: | :---: |
| <img src="resources/memory-editor.png" alt="Live RAM editor" width="420"> | <img src="resources/developer-tools.png" alt="Tools" width="420"> |

### Input

Use the Wii Remote pointer or D-pad to navigate. The trainer includes on-screen QWERTY, numeric and hexadecimal keyboards, with support for USB keyboard input.

## Current limitations

- The native menu launcher is disabled in this build. Normal in-game services and the trainer catalog editor remain available.
- Noclip does not bypass actor-contact collision or ground-height handling.
- Fish and insects remain subject to native habitat and resource limits.
- Menu text is English; non-ASCII item names may display as question marks in the current renderer.

The screenshots show the trainer interface; they do not establish that every feature or regional build works in gameplay.

## Compatibility

| Game | Revision | Package |
| --- | --- | --- |
| NTSC-U (RUUE01) | 0 | Fully tested |
| NTSC-U (RUUE01) | 1 | Untested |
| PAL (RUUP01) | 0 | Fully tested |
| PAL (RUUP01) | 1 | Untested |
| NTSC-J (RUUJ01) | 1 and 2 | Untested |
| NTSC-K (RUUK01) | 1 | Untested |

The regional builder in the current source release scans the target DOL and REL modules. A package is produced only when all required signatures resolve. The US Rev 0 and PAL Rev 0 original binaries are the current reference targets. The other revisions can be attempted with original binaries and `--experimental`; code addresses alone do not establish that save and object layouts are compatible.

## Installation

Download the appropriate regional ZIP (or the multi-region ZIP) from the [Releases page](../../releases). No modified game ISO is required.

### Dolphin Emulator

1. Extract the release ZIP.
2. Copy the contents of its `riivolution/` directory into Dolphin's `Load/Riivolution/` directory.
3. Right-click Animal Crossing: City Folk in Dolphin and select **Start with Riivolution Patches**.
4. Enable **ACCF Trainer** and launch the game.
5. Press HOME to open the trainer.

### Nintendo Wii

1. Extract the release ZIP and copy its `riivolution/` directory to the root of your SD card.
2. Launch the game through Riivolution with **ACCF Trainer** enabled.
3. Press HOME to open the trainer.

Physical Wii gameplay is untested.

Remove old standalone trainer XMLs before manually installing an update, or use `install.py` to back up and replace them. Trainer XMLs use short names such as `TRE00.xml`; their assets use revision-specific short directories and a per-build ID.

Do not independently enable another mod that injects code at the same addresses (including Outdoor Furniture). Two patches that append to the same original DOL offset or replace the same arena initialization branch can mix incompatible code. Cold-boot with only this trainer enabled; do not load savestates made with a different patch set. The optional legacy merger is for supported US Rev 0 packages only.

## Controls

| Input | Action |
| --- | --- |
| HOME | Open or close the trainer |
| A | Select a row or open the keyboard for an editable field |
| B | Return to the previous menu |
| Left / Right | Change a value or page |
| D-pad / Wii Remote pointer | Move selection |
| USB keyboard | Enter text and numeric values in supported input fields |

Choose a resident before editing their saved record. To open Nintendo's original HOME menu, select **Wii HOME Menu** on the main page.

The game remains paused while the trainer owns the HOME pause. Normal dialogue keeps its movement and HUD restrictions. The trainer does not use in-game chat for input. Use Tools > Console and `help` for the available commands. Audio search accepts either a native label, readable alias or hex ID; Down from the last result continues to the next page's first result. Music intentionally left playing is retained when closing the trainer; Restore Normal Music releases the override.

## Build from Source

### Requirements

- Python 3.10+
- LLVM with PowerPC support
  - clang
  - ld.lld
  - llvm-objcopy
  - llvm-readelf

Original game files are not required to build the trainer.
Regional profiles are included in `src/regions/`.

### Local builds

Build the default NTSC-U revision:

```sh
python build.py
```

Build a specific region:

```sh
python build.py --region RUUP01
```

Build all seven supported disc revisions:

```sh
python build.py --all-regions
```

### Public builds

```sh
python build.py --all-regions --public
```

Build packages are placed in `dist/`.

Local builds include a unique eight-character build ID.
Public builds use the version specified in `VERSION`.

### Installing a local build

```sh
python install.py
```

The installer automatically selects the most recently
modified build package.

### Optional developer verification

Original game binaries can optionally be supplied to verify
the shipped regional profiles:

```sh
python build.py --region RUUE01 --dol /path/to/main.dol --rels /path/to/rels.zip
```

These files are not required for normal compilation and
can be located anywhere.

### Regional address resolution

Regional profiles are stored in `src/regions/`.
The builder generates the native address header for the
selected disc revision during compilation.

Native hook signatures are checked during game startup
for builds using the guarded bootstrap.

### Regional address resolution

`src/native_signatures.json` contains short masked PowerPC byte patterns generated from the original US executable and RELs. The builder finds unique matches for native calls and hook sites, decodes relocated global references from PowerPC operands, finds the REL player action table from its self-relocations, and emits a temporary `native_addresses.h` for the selected target. Branch targets and overwritten instructions must agree with the resolved native routines. The overlay has its own reserved address and the build checks the native stack and memory sections before adding it.

`native_seeds.py` contains the original reference locations used to regenerate the signatures. Those locations are not used as target addresses. The runtime still uses native ABI structure field offsets, item IDs and scene IDs. These require separate layout work if a revision changes them. See [regional development](docs/REGIONS.md).

### Installing a local build

```sh
python install.py
python install.py --package dist/ACCF_Trainer_v1.0_MultiRegion.zip --destination "/path/to/Load/Riivolution"
```

The installer selects the newest package by modification time when no package is provided. It supports `--dry-run`, preserves unrelated mods and backs up the trainer XML before replacing it.

## Testing and Bug Reports

```sh
python build.py --test-only
node qc/server.js
```

Open <http://127.0.0.1:8765/> to record gameplay results by version, build ID, region and platform. The QC portal was help to help the AI with context for research, development and debugging.

Automated tests live in `tests/`. When reporting a bug, include the game region and revision, trainer version, platform and steps to reproduce it.

## References

- [Rooms](docs/ROOM_IDS.md)
- [Town editor](docs/TOWN_EDITOR.md), [town flags](docs/TOWN_FLAGS.md), [player flags](docs/PLAYER_FLAGS.md)
- [Native menu IDs](docs/MENU_IDS.md), [actor profiles](docs/ACTOR_IDS.md), [player animations and actions](docs/PLAYER_ANIMATIONS.md)
- [Audio](docs/AUDIO.md), [audio ID catalog](docs/AUDIO_IDS.csv)
- [Console commands](docs/CONSOLE.md)

Native IDs and field descriptions are based on the US reference; unknown meanings remain marked as unknown.

## Credits

 Thanks to the [ACreTeam cf-decomp project](https://github.com/ACreTeam/cf-decomp), Dolphin and Riivolution contributors, and Nintendo for the original game. No original DOLs, RELs, ROMs or audio assets are distributed.

 ## AI Disclaimer

 AI was used to assist in development and debugging. Codex 6.2 was mainly used to help speed up development and was audited and tested thoroughly.
