# Console

Open Tools > Console. Enter a command using the on-screen keyboard or USB keyboard. Do not type commands into the game's chat.

| Command | Action |
| --- | --- |
| `help` | List commands |
| `where` | Player position, room and wallet |
| `rooms [page]` | Room list |
| `warp 37` | Request a native room transition |
| `item golden axe` | Item name search |
| `give 1` | Give first search result |
| `id CEC0` | Give a canonical pocket item by hex ID |
| `pos 240.5 0 180.25` | Set live player XYZ |
| `bells 99999` | Set the selected resident's wallet |
| `actors [page]` | List loaded actors |
| `actor 12345678` | Select a live actor by ID |
| `aset 240 0 180` | Move selected actor |
| `yaw 4000` | Set selected actor rotation |
| `peek 64` | Read an aligned actor word |
| `poke 88 41200000` | Write a motion field |
| `weather auto` | Restore native weather |
| `weather 3` | Force a weather variant |
| `time 18 30` | Set the game clock |

Positions are finite and bounded. Warp requests can be refused by the native scene manager. The raw memory editor is separate from the restricted actor poke command. Back up your town before editing saves or memory.
