# Town flags (RUUE01 Rev 0)

All 64 bits. Named labels from d_save_town.hpp; literal calls are research leads and can include other flag classes.

| Bit | Meaning | Source / candidates |
|---|---|---|
| `0x00` | Unknown | d_animal.cpp:7730, d_animal.cpp:7748, d_animal.cpp:8745, d_animal.cpp:8750, d_animal.cpp:9756, d_animal.cpp:9764, d_animal.cpp:9766, d_home.cpp:474 |
| `0x01` | TURNIPS SPOILED | set when the clock is changed or goes back within the week, cleared each new week (inferred) ; d_animal.cpp:8745, d_home.cpp:475, d_home.cpp:478, d_home.cpp:481, d_npc_talk_harvest.cpp:194, d_npc_talk_harvest.cpp:40, d_npc_talk_quest_q08.cpp:515, d_npc_talk_quest_q08.cpp:537 |
| `0x02` | Unknown | d_home.cpp:476, d_home.cpp:479, d_home.cpp:482, d_npc_talk_quest_q09.cpp:459, d_npc_talk_quest_q09.cpp:498 |
| `0x03` | Unknown | d_field_assessment.cpp:4008, d_npc_talk_quest_q09.cpp:428, d_npc_talk_quest_q09.cpp:459, d_npc_talk_quest_q09.cpp:623, d_wifi.cpp:1122 |
| `0x04` | Unknown | d_field_assessment.cpp:4013 |
| `0x05` | Unknown | d_field_assessment.cpp:4014 |
| `0x06` | Unknown | d_field_assessment.cpp:362, d_field_assessment.cpp:364, d_field_assessment.cpp:3986, d_field_assessment.cpp:4034, d_field_assessment.cpp:4036, d_field_assessment.cpp:5023, d_field_assessment.cpp:5033, d_save_town.cpp:267 |
| `0x07` | BUILD WINDMILL | dSTR::buildPublicWorks builds it (in place of the lighthouse) |
| `0x08` | BUILD LIGHTHOUSE | dSTR::buildPublicWorks builds it (in place of the windmill) |
| `0x09` | BUILD FOUNTAIN | dSTR::buildPublicWorks builds it |
| `0x0A` | PUBLIC WORKS FUNDED | the next public work is paid for; the vote starts on the next day |
| `0x0B` | PUBLIC WORKS VOTE | the vote is on (BBS_office 1 / 4 / 7 / 8) until mPublicWorksDays runs out |
| `0x0C` | LIGHTHOUSE BUILT | setNewConstruction(NEW_CONSTRUCTION_LIGHTHOUSE) only once |
| `0x0D` | WINDMILL BUILT | setNewConstruction(NEW_CONSTRUCTION_WINDMILL) only once |
| `0x0E` | Unknown | d_str.cpp:1560, d_str.cpp:1562 |
| `0x0F` | Unknown | d_field_assessment.cpp:4009 |
| `0x10` | Unknown | d_field_assessment.cpp:4010, d_wifi.cpp:1168 |
| `0x11` | Unknown | d_field_assessment.cpp:1253, d_field_assessment.cpp:1255 |
| `0x12` | Unknown | d_field_assessment.cpp:1217, d_field_assessment.cpp:1220, d_field_assessment.cpp:1223, d_field_assessment.cpp:3997, d_field_assessment.cpp:4193, d_save_visitor_npc.cpp:77 |
| `0x13` | Unknown | d_field_assessment.cpp:1218, d_field_assessment.cpp:1221, d_field_assessment.cpp:1226, d_field_assessment.cpp:3998, d_field_assessment.cpp:4194, d_save_visitor_npc.cpp:77 |
| `0x14` | Unknown | d_field_assessment.cpp:4012 |
| `0x15` | Unknown | d_save_cafe_guest.cpp:21, d_save_shop.cpp:556, d_save_shop.cpp:581, d_save_visitor_npc.cpp:119 |
| `0x16` | Unknown | d_field_assessment.cpp:1229 |
| `0x17` | Unknown | d_npc_talk_town.cpp:178, d_save_shop_grace.cpp:81, d_save_shop_grace.cpp:87 |
| `0x18` | Unknown | Not identified |
| `0x19` | Unknown | d_field_assessment.cpp:1225, d_field_assessment.cpp:3999 |
| `0x1A` | FLAG6 BACKUP | backupFlag6; restored to flag 6 by startFgMngProcThread ; d_field_assessment.cpp:361, d_field_assessment.cpp:5110, d_field_assessment.cpp:5116, d_field_assessment.cpp:5118 |
| `0x1B` | Unknown | Not identified |
| `0x1C` | Unknown | Not identified |
| `0x1D` | Unknown | Not identified |
| `0x1E` | Unknown | Not identified |
| `0x1F` | BUS NET EVENT DONE | set by the player-create NPC REL after its scene on the bus to the city |
| `0x20` | Unknown | Not identified |
| `0x21` | Unknown | Not identified |
| `0x22` | Unknown | Not identified |
| `0x23` | Unknown | Not identified |
| `0x24` | Unknown | Not identified |
| `0x25` | Unknown | Not identified |
| `0x26` | Unknown | Not identified |
| `0x27` | Unknown | Not identified |
| `0x28` | Unknown | Not identified |
| `0x29` | Unknown | Not identified |
| `0x2A` | Unknown | Not identified |
| `0x2B` | Unknown | Not identified |
| `0x2C` | Unknown | Not identified |
| `0x2D` | Unknown | Not identified |
| `0x2E` | Unknown | Not identified |
| `0x2F` | Unknown | Not identified |
| `0x30` | Unknown | Not identified |
| `0x31` | Unknown | Not identified |
| `0x32` | Unknown | Not identified |
| `0x33` | Unknown | Not identified |
| `0x34` | Unknown | Not identified |
| `0x35` | Unknown | Not identified |
| `0x36` | Unknown | Not identified |
| `0x37` | Unknown | Not identified |
| `0x38` | Unknown | Not identified |
| `0x39` | Unknown | Not identified |
| `0x3A` | Unknown | Not identified |
| `0x3B` | Unknown | Not identified |
| `0x3C` | Unknown | Not identified |
| `0x3D` | Unknown | Not identified |
| `0x3E` | Unknown | Not identified |
| `0x3F` | Unknown | Not identified |
