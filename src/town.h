#include "fg_names.h"
/* Save-backed editor. Offsets from RUUE01_00 dSaveTown_c and its members.
 * No retained save pointers across frames, no direct NAND writes. */
static int acre_x = 1, acre_z = 1, tile_x, tile_z, town_flag_page, villager_page, villager_slot, shop_kind,
           shop_page, shop_slot, auction_page, museum_kind, museum_page, turnip_page;
static int edit_page, edit_row;
static int villager_mood_minutes = 1;
static int villager_property_page;
static const int museum_sizes[] = {58, 64, 64, 23};
static const u32 museum_offsets[] = {0, 0x1e, 0x3f, 0x60};
static const int museum_first[] = {0x917, 0x1d2, 0x192, 0x951};
static const char *museum_names[] = {"FOSSILS", "FISH", "INSECTS", "PAINTINGS"};
static const char *shop_names[] = {"NOOK'S",      "ABLE SISTERS",         "CRAZY REDD",
                                   "GRACIEGRACE", "JOAN / TURNIP MARKET"};
static const int shop_sizes[] = {36, 14, 3, 23};
static const u32 shop_offsets[] = {0x4448, 0x4400, 0x450c, 0x4520};
/* Native resetCreate() changes DONE (8) back to FIELD_DONE (5).
 * Existing towns can retain step 5 indefinitely. Require a valid loaded save
 * header, not a new-town creation step of exactly 8. */
static const char *town_block_reason;
static int town_field_ready(u8 step) {
    return step == 5 || step == 8;
}
static u8 *town_data(void) {
    town_block_reason = 0;
    if (loading()) {
        town_block_reason = "SCENE LOADING";
        return 0;
    }
    if (saving()) {
        town_block_reason = "SAVE IN PROGRESS";
        return 0;
    }
    if (!local_session()) {
        town_block_reason = "NETWORK SESSION ACTIVE";
        return 0;
    }
    u8 *t = FN(TR_getRaw__11dSaveData_cFv, u8 * (*)(void))();
    if (!ptr(t, TR_TOWN_SIZE)) {
        town_block_reason = "SAVE BUFFER NOT AVAILABLE";
        return 0;
    }
    if (!FN(TR_isHeaderVersionOK__11dSaveTown_cFv, int (*)(void *))(t) ||
        !FN(TR_isHeaderState2__11dSaveTown_cFv, int (*)(void *))(t)) {
        town_block_reason = "TOWN SAVE NOT INITIALIZED";
        return 0;
    }
    if (!town_field_ready(B(t, 0x68414 + 0x51a2))) {
        town_block_reason = "TOWN FIELD INITIALIZING";
        return 0;
    }
    return t;
}
static u8 *town_animal(u8 *t) {
    if (!t || villager_slot < 0 || villager_slot >= 10) return 0;
    u8 *v = t + 0x21b20 + villager_slot * 0x3040;
    return FN(TR_isValid__16dAnmPersonalID_cCFv, int (*)(void *))(v + 0x224c) ? v : 0;
}
static u8 *animal_at(u8 *t, int i) {
    u8 *v = t + 0x21b20 + i * 0x3040;
    return FN(TR_isValid__16dAnmPersonalID_cCFv, int (*)(void *))(v + 0x224c) ? v : 0;
}
static int vr_ascii_name(char *out, const u16 *name);
static void animal_name(int r, u8 *v) {
    if (!v) { add(r, "EMPTY"); return; }
    char name[9];
    const u16 *(*native_name)(void *,int) = FN(TR_getName__16dAnmPersonalID_cFi, const u16 *(*)(void *,int));
    int lang = FN(TR_getLanguage__Fv, int (*)(void))();
    if (!vr_ascii_name(name, native_name(v + 0x224c, lang)))
        vr_ascii_name(name, native_name(v + 0x224c, 1));
    add(r, name[0] ? name : "RESIDENT");
}
#include "villager_replace.h"
/* Native dAcNpcNml_c::setAnimal binds mpAnimal (+0x1f94) to the
 * dAnimal_c save record. Profiles 0x4c..0x54 derive from that class.
 * Resolve on selection; never cache a live actor across frames/scenes. */
static u8 *villager_live_actor(u8 *record) {
    if (!record || !local_session() || loading() || saving() || scene() > 0x37) return 0;
    Node **lists = (Node **)TR_m_searchManage__10fManager_c;
    for (int i = 0; i < 8; ++i) {
        Node *n = lists[2 * i];
        for (int j = 0; j < 1024 && ptr(n, sizeof(*n)); ++j, n = n->next) {
            u8 *actor = n->actor;
            if (!ready(actor)) continue;
            u16 profile = H(actor, 8);
            if (vr_live_profile(profile) && ptr(actor, 0x1f98) &&
                (u8 *)W(actor, 0x1f94) == record && lookup(W(actor, 0)) == actor)
                return actor;
        }
    }
    return 0;
}
static const char *villager_house_warp(u8 *t, u8 *record, u8 *player_actor) {
    int room = vr_house_scene(villager_slot), x, z;
    if (!record || room < 0) return "EMPTY VILLAGER SLOT";
    if (!vr_actions_ready() || !vr_house_pos(t, &x, &z))
        return "VILLAGER HOUSE NOT AVAILABLE";
    if ((int)scene() == room) return "ALREADY IN VILLAGER HOUSE";
    if (room_risky(room)) return "NO NATIVE HOUSE SPAWN";
    if (!risky_warp(player_actor, room)) return "NATIVE HOUSE CHANGE REFUSED";
    close_session();
    return 0;
}
static const char *villager_teleport(u8 *t, u8 *record, int house) {
    u8 *a = active_player();
    if (!record) return "EMPTY VILLAGER SLOT";
    if (!warp_safe(a) || trainer_dialogue_visible()) return "TELEPORT UNAVAILABLE IN THIS STATE";
    if (house) return villager_house_warp(t, record, a);
    u8 *target = villager_live_actor(record);
    if (target) {
        /* Use the same position update as Actor > Teleport to Actor. */
        if (!teleport(a, POS(target))) return "VILLAGER POSITION UNAVAILABLE";
        close_session();
        return 0;
    }
    /* A resident scheduled to be at home can be reached via the real room
     * entrance. Do not guess an unloaded outdoor or visiting actor's position. */
    if (vr_home_place(B(record, 0x3034)) && (int)scene() != vr_house_scene(villager_slot))
        return villager_house_warp(t, record, a);
    return "VILLAGER NOT LOADED IN THIS AREA";
}
/* Native mood timer lives in the resident's town entry, not the save record.
 * Loaded actors use the same pending-timer handoff as native outdoor dialogue.
 * One native unit is 3600 frames (about one minute at 60 fps). */
static int villager_mood_ready(void) {
    return scene() == 0 && vr_check_table(vr_mood_checks, sizeof(vr_mood_checks)/sizeof(*vr_mood_checks));
}
static u8 *villager_mood_entry(u8 *record) {
    if (!record || !villager_mood_ready()) return 0;
    u8 *entry = FN(VR_NATIVE_MOOD_ENTRY, u8 *(*)(const void *))(record + VR_ID_OFFSET);
    return ptr(entry, 0x290) ? entry : 0;
}
static int villager_mood_value(u8 *record) {
    u8 *entry = villager_mood_entry(record);
    if (!entry) return -1;
    u32 mood = W(entry, 0x258);
    u8 *actor = villager_live_actor(record);
    if (actor && ptr(actor, 0x2190) && (u8 *)W(actor, 0x1f98) == entry && B(actor, 0x218c))
        mood = W(actor, 0x1fc8);
    return (int)mood;
}
static const char *villager_mood_name(u8 *record) {
    int mood = villager_mood_value(record);
    if (mood < 0) return "UNAVAILABLE";
    return mood == 1 ? "HAPPY" : mood == 2 ? "ANGRY" : mood == 3 ? "SAD" : mood == 4 ? "UPSET" : "NORMAL";
}
static const char *villager_set_mood(u8 *record, int mood) {
    if (mood < 0 || mood > 3 || trainer_dialogue_visible()) return "MOOD CHANGE UNAVAILABLE";
    u8 *entry = villager_mood_entry(record);
    if (!entry) return "NATIVE MOOD UNAVAILABLE OUTSIDE TOWN";
    u8 *actor = villager_live_actor(record);
    if (actor) {
        if (!ptr(actor, 0x219a) || (u8 *)W(actor, 0x1f98) != entry || B(actor, 0x218f))
            return "VILLAGER MOOD DISABLED";
        FN(VR_NATIVE_MOOD_START, void (*)(void *,int,int))(actor + 0x1fb0, 0, 0);
        FN(VR_NATIVE_MOOD_START, void (*)(void *,int,int))(actor + 0x1fb0, mood, mood ? villager_mood_minutes : 0);
        B(actor, 0x218c) = 1;
    } else {
        FN(VR_NATIVE_MOOD_SET, void (*)(void *,int,u16))(entry + 0x250, 0, 0);
        FN(VR_NATIVE_MOOD_SET, void (*)(void *,int,u16))(entry + 0x250, mood, mood ? vr_mood_frames(villager_mood_minutes) : 0);
    }
    return 0;
}
/* Only normal outdoor actors are safe to move with the existing
 * actor-position helper. Native field placement rejects blocked units and
 * native ground sampling supplies Y; do not spawn duplicate resident actors. */
static int villager_gather_pos(Vec *out, Vec origin, int x, int z) {
    if (x < 1 || x >= 111 || z < 1 || z >= 111) return 0;
    u16 empty = 0xfff1;
    if (!FN(VR_NATIVE_GATHER_FREE, int (*)(int,int,const u16 *,void *,u8,int,int))(x,z,&empty,0,0,0,1)) return 0;
    *out = origin;
    FN(VR_NATIVE_GATHER_CENTER, void (*)(Vec *,int,int))(out,x,z);
    out->y = FN(VR_NATIVE_GATHER_GROUND, float (*)(const Vec *,int))(out,0);
    return finite(out->x) && finite(out->y) && finite(out->z) && out->y-origin.y < 24.f && origin.y-out->y < 24.f;
}
/* Resolve the linked NPC-out REL, not a fixed RAM address. The pattern is
 * the retail action_c::setAction body (PAL original REL .text 0x53AC;
 * all seven symbol maps agree). Only the relocated action-table operands
 * are masked; check that the table is the live actor's own dispatch table. */
static u32 villager_wake_action(u8 *actor) {
    static const u32 pattern[]={
        0x9421fff0,0x7c0802a6,0x28050034,0x90010014,0x40800030,
        0x1ce50018,0x3cc00000,0x38000000,0x90a30008,0x38c60000,
        0x7d863a15,0x98030040,0x91830000,0x4182000c,0x4bffac75,
        0x60000000,0x80010014,0x7c0803a6,0x38210010,0x4e800020
    };
    /* OSModuleQueue at the SDK's fixed low-memory address. */
    u8 *module=*(u8 *volatile *)0x800030c8u;
    for (int m=0;m<256 && ptr(module,0x20);m++,module=(u8 *)W(module,4)) {
        if (W(module,0)!=22 || W(module,0xc)<2 || W(module,0xc)>64) continue;
        u8 *sections=(u8 *)W(module,0x10);
        if (!ptr(sections,W(module,0xc)*8)) continue;
        u32 start=W(sections,8)&~3u,size=W(sections,12);
        if (!(W(sections,8)&1) || size<sizeof(pattern) || size>0x40000 || !ptr((void *)start,size)) continue;
        const volatile u32 *text=(const volatile u32 *)start;
        u32 match=0;
        for (u32 i=0;i<=size/4-sizeof(pattern)/4;i++) {
            if (text[i]!=pattern[0]) continue;
            unsigned j;
            for (j=1;j<sizeof(pattern)/4;j++) {
                u32 mask=(j==6 || j==9)?0xffff0000u:0xffffffffu;
                if ((text[i+j]&mask)!=(pattern[j]&mask)) break;
            }
            if (j!=sizeof(pattern)/4) continue;
            if (match) return 0;
            match=start+i*4;
        }
        if (!match) continue;
        const volatile u32 *code=(const volatile u32 *)match;
        u32 table=((code[6]&0xffffu)<<16)+(s16)(code[9]&0xffffu);
        if (!ptr((void *)table,52*24) || W(actor,0x21b8)!=31 || W(actor,0x21b0)!=table+31*24) return 0;
        /* CodeWarrior nonvirtual member pointer: delta, -1, entry address. */
        if (W((void *)table,0)!=0 || W((void *)table,4)!=0xffffffffu ||
            W((void *)table,8)!=match+0x7a0u) return 0;
        return match;
    }
    return 0;
}
/* Count allocated/creating normal villager actors, not just visible ones.
 * The stock dNpcList normal actor/face pool has exactly five entries. */
static int villager_actor_reservation(int slot, int *count) {
    Node **lists=(Node **)TR_m_searchManage__10fManager_c;
    int found=0; *count=0;
    for (int i=0;i<8;i++) {
        Node *n=lists[2*i];
        for(int j=0;j<1024 && ptr(n,sizeof(*n));j++,n=n->next) {
            u8 *a=n->actor;
            if (!ptr(a,0x10) || !vr_live_profile(H(a,8))) continue;
            ++*count;
            if ((W(a,4)&0xffffu)==(u32)(0xe000+slot)) found=1;
        }
    }
    return found;
}
static void villager_commit_outside(u8 *t,u8 *record,int slot) {
    B(record,0x3033)=B(record,0x3034)=0;
    FN(VR_NATIVE_CLEAR_PLACE_TIME,void (*)(void *))(record);
    FN(VR_NATIVE_OUTDOOR,int (*)(void *,u32))(t+VR_TOWN_ANIMALS,slot);
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(t+VR_TOWN_ANIMALS);
}
static void villager_gather(u8 *t, int selected_slot) {
    if (selected_slot != VR_GATHER_ALL && (selected_slot < 0 || selected_slot >= VR_SLOTS || !animal_at(t, selected_slot))) {
        extra_error("EMPTY OR INVALID VILLAGER SLOT"); return;
    }
    int single = selected_slot != VR_GATHER_ALL;
    u8 *player_actor = active_player();
    if (scene() != 0 || !warp_safe(player_actor) || trainer_dialogue_visible()) {
        extra_error("GATHER AVAILABLE IN OUTDOOR TOWN ONLY"); return;
    }
    if (!vr_native_ready() || !vr_properties_ready() || !vr_check_table(vr_gather_checks, sizeof(vr_gather_checks)/sizeof(*vr_gather_checks))) {
        extra_error("GATHER NATIVE SIGNATURE MISMATCH"); return;
    }
    Vec origin = POS(player_actor);
    if (!finite(origin.x) || !finite(origin.y) || !finite(origin.z) || origin.x < 0.f || origin.x >= 3584.f || origin.z < 0.f || origin.z >= 3584.f) {
        extra_error("PLAYER POSITION UNAVAILABLE"); return;
    }
    int cx = (int)origin.x >> 5, cz = (int)origin.z >> 5;
    int moved = 0, queued = 0, total = 0, next = 0, pool_full=0;
    Vec spots[VR_SLOTS]; int spot_count = 0;
    int spot_limit = single ? 1 : VR_SLOTS;
    /* Enumerate distinct nearby cells before moving actors, so the collision
     * query never needs the actor manager to rebuild its occupancy mid-frame. */
    for (int ring=1; ring<=4 && spot_count<spot_limit; ++ring)
        for (int dz=-ring; dz<=ring && spot_count<spot_limit; ++dz)
            for (int dx=-ring; dx<=ring && spot_count<spot_limit; ++dx) {
                if (dx != -ring && dx != ring && dz != -ring && dz != ring) continue;
                if (villager_gather_pos(&spots[spot_count],origin,cx+dx,cz+dz)) ++spot_count;
            }
    for (int slot=0; slot<VR_SLOTS; ++slot) {
        if (!vr_gather_matches(selected_slot, slot)) continue;
        u8 *record = animal_at(t,slot);
        if (!record) continue;
        ++total;
        if (next>=spot_count) continue;
        u8 *actor=villager_live_actor(record);
        if (vr_record_sick(record) || FN(VR_NATIVE_MOVING,int (*)(void *))(record)) continue;
        if (!actor) {
            int count;
            if (villager_actor_reservation(slot,&count)) continue;
            if (count>=5) { pool_full=1; continue; }
            u8 *manager=FN(TR_searchBaseByProfName__10fManager_cFUsPC7fBase_c,u8 *(*)(u16,const void *))(0xad,0);
            if (!ptr(manager,0x10) || H(manager,8)!=0xad || B(manager,0xa)!=1 || B(manager,0xb)) continue;
            u8 old_day=B(record,0x3033),old_place=B(record,0x3034);
            B(record,0x3033)=B(record,0x3034)=0;
            s16 angle[4]={0,0,0,0};
            /* Same parent, profile and slot-key as createVillagers(). */
            void *created=FN(VR_NATIVE_GATHER_CONSTRUCT,void *(*)(u16,void *,u32,const Vec *,const void *))
                (0x4c,manager,0xe000+slot,&spots[next],angle);
            if (!created) { B(record,0x3033)=old_day; B(record,0x3034)=old_place; continue; }
            villager_commit_outside(t,record,slot);
            ++queued; ++next;
            continue;
        }
        if (H(actor,8)!=0x4c || !ptr(actor,0x21c8)) continue;
        u32 action=W(actor,0x21b8);
        if (action==31 && vr_home_place(B(record,0x3034))) {
            u32 wake=villager_wake_action(actor);
            if (!wake) continue;
            /* enterWander restores active/draw/ground/collision/interaction
             * state and clears the in-house daub; never fake these flags. */
            villager_commit_outside(t,record,slot);
            FN(wake,void (*)(void *,void *,u32))(actor+0x21b0,actor,0);
            if (teleport(actor,spots[next])) { ++moved; ++next; }
            continue;
        }
        if (B(actor,0x2198) || B(record,0x3034)!=0) continue;
        /* Native offscreen update restores the saved wander action. */
        if (action==0) {
            if (!B(actor,0x1c38) || !B(actor,0x1c39)) continue;
        } else if (action!=1 || W(actor,0x21c4)!=0) continue;
        if (teleport(actor,spots[next])) { ++moved; ++next; }
    }
    if (single && !moved && !queued) {
        extra_error(pool_full?"NATIVE VILLAGER ACTOR POOL FULL (5)":spot_count?"VILLAGER BUSY OR NATIVE WAKE UNAVAILABLE":"NO SAFE SPACE NEAR PLAYER");
        return;
    }
    int back = screen;
    if (single) {
        status(queued?"SUMMONING ":"TELEPORTED "); animal_name(0, animal_at(t, selected_slot)); add(0, " TO YOU");
        line(1,"B BACK - CLOSE TRAINER TO RESUME");
        notice(back);
        return;
    }
    status("VILLAGERS TELEPORTED: "); dec(0,moved); add(0," / "); dec(0,total);
    line(1,"NATIVE SPAWN REQUESTS: "); dec(1,queued);
    if (pool_full) line(3,"NATIVE ACTOR POOL FULL (5)");
    line(2,"B BACK - CLOSE TRAINER TO RESUME");
    notice(back);
}
static u8 *friend_record(u8 *v, int create) {
    u8 *p = priv();
    if (!p || !v) {
        return 0;
    }
    int i = FN(TR_getMemoryIdx__9dAnimal_cFPC13dPersonalID_c, int (*)(void *, void *))(v, p + TR_PLAYER_ID);
    if (i>=0 && i<16) return v+0x2324+i*0x8c;
    if (!create || !vr_edit_ready() || !vr_native_ready()) return 0;
    u8 *t=town_data();
    if (!t) return 0;
    u32 slot=FN(VR_NATIVE_EDIT_NEW_MEMORY,u32 (*)(void *))(v);
    if (slot>=16) return 0;
    u8 *m=v+0x2324+slot*0x8c;
    if (!FN(VR_NATIVE_EDIT_INIT_MEMORY,int (*)(void *,const void *,const void *,const void *))
        (m,p+TR_PLAYER_ID,t+TR_TOWN_ID,0)) return 0;
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(t+VR_TOWN_ANIMALS);
    return m;
}
#include "villager_quests.h"
static void item_label(int r, u16 id) {
    hex(r, id, 4);
    if (id < 0xe5 && fg_names[id]) {
        add(r, " ");
        add(r, fg_names[id]);
        return;
    }
    if (id == 0xfff1) {
        add(r, " EMPTY");
        return;
    }
    u8 *b = bank();
    if (!b || id < 0x9000 || id >= 0xd000) {
        return;
    }
    u16 idx = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id);
    if (idx >= 0xb15) {
        return;
    }
    u8 *q = FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, idx);
    if (!is_item(q)) {
        return;
    }
    char n[18];
    name_ascii(n, FN(TR_getName__Q25dItem4BITMCFv, const u16 *(*)(void *))(q));
    add(r, " ");
    add(r, n);
}
static int valid_item(u32 id) {
    if (id == 0xfff1) {
        return 1;
    }
    u8 *b = bank();
    if (!b || id < 0x9000 || id >= 0xd000 || (id & 3)) {
        return 0;
    }
    u16 i = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, id);
    u8 *q = i < 0xb15 ? FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, i) : 0;
    return is_item(q) && id == 0x9000u + ((u32)H(q, 8) << 2);
}
static void ground_search(const char *q) {
    search_filtered(q, 0, 1);
    u32 exact = 0;
    int has_hex = item_hex_query(q, &exact);
    for (int i = 0; i < 0xe5; i++) {
        const char *n = fg_names[i];
        if (n) {
            item_result(i, n, has_hex && exact == (u32)i ? 2000 : explicit_hex(q) ? -1 : rank(q, n));
        }
    }
}
static int edit_item_category(void) {
    if (edit_page==TOWN_VILLAGER_PROPERTIES) return 257;
    if (edit_page == TOWN_INFO) {
        return 256;
    }
    if (edit_page == TOWN_RESIDENT && edit_row >= 2 && edit_row <= 4) {
        return edit_row == 2 ? 4 : edit_row == 3 ? 1 : 2;
    }
    return 0;
}
static const char *edit_item_title(void) {
    if (edit_page==TOWN_VILLAGER_PROPERTIES) return "REQUEST ITEM NAME OR HEX ID";
    if (edit_page == PLAYER_INVENTORY) {
        return "POCKET ITEM";
    }
    if (edit_page == PLAYER_CLOSET) {
        return "CLOSET ITEM";
    }
    if (edit_page == TOWN_TILE) {
        return "GROUND ITEM / FIELD OBJECT";
    }
    if (edit_page == TOWN_INFO) {
        return "NATIVE FRUIT";
    }
    if (edit_page == TOWN_RESIDENT) {
        return edit_row == 2   ? "VILLAGER CLOTHING"
               : edit_row == 3 ? "VILLAGER WALLPAPER"
               : edit_row == 4 ? "VILLAGER FLOORING"
                               : "VILLAGER HELD ITEM";
    }
    return "SHOP STOCK ITEM";
}
static void edit_item_keyboard(int page, int row) {
    edit_page = page;
    edit_row = row;
    keyboard(6);
}
static void edit_item_search(const char *s) {
    if (edit_page == TOWN_TILE) {
        ground_search(s);
        set_screen(GROUND_SEARCH);
    } else {
        int cat = edit_item_category();
        search_filtered(s, cat, !cat);
        set_screen(SHOP_SEARCH);
    }
}
static int extra_submit(const char *s);
static void edit_item_commit(void) {
    int j = item_page * 7 + cursor;
    int k = edit_page, r = edit_row;
    if (j < 0 || j >= result_count) {
        set_screen(k);
        cursor = r;
        return;
    }
    u16 v = results[j].id;
    if (k==TOWN_VILLAGER_PROPERTIES) {
        u8 *t=town_data(); const char *error=t?vr_request_item(t,town_animal(t),v):"TOWN UNAVAILABLE";
        set_screen(k); cursor=r; if (error) extra_error(error);
        return;
    }
    if (k == PLAYER_INVENTORY || k == PLAYER_CLOSET) {
        if (storage_commit(k, r, v)) {
            set_screen(k);
            cursor = r;
        } else {
            status("ITEM REJECTED / PROTECTED SLOT");
            notice(k);
        }
        return;
    }
    char code[5];
    for (int i = 3; i >= 0; i--) {
        code[i] = "0123456789ABCDEF"[v & 15];
        v >>= 4;
    }
    code[4] = 0;
    if (!extra_submit(code)) {
        status("ITEM REJECTED - CHECK TYPE OR SCENE");
        notice(k);
    }
}
static int jump_current_tile(void) {
    u8 *a = active_player();
    if (scene() != 0 || !ready(a)) {
        return 0;
    }
    Vec pos = POS(a);
    if (!finite(pos.x) || !finite(pos.z) || pos.x < 0 || pos.z < 0 || pos.x >= 3584 || pos.z >= 3584) {
        return 0;
    }
    int bx, bz, ux, uz;
    FN(TR_posToBlockUnit__9dFdBase_cFPiPiPiPiPCQ34nw4r4math4VEC3,
       void (*)(int *, int *, int *, int *, const Vec *))(&bx, &bz, &ux, &uz, &pos);
    if (bx < 1 || bx > 5 || bz < 1 || bz > 5) {
        return 0;
    }
    acre_x = bx;
    acre_z = bz;
    tile_x = ux;
    tile_z = uz;
    return 1;
}
static void museum_item_label(int r, int i) {
    u8 *b = bank();
    if (!b) {
        return;
    }
    u8 *q =
        FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, museum_first[museum_kind] + i);
    if (is_item(q)) {
        item_label(r, 0x9000 + (H(q, 8) << 2));
    }
}
static int donor(u8 *t, int k, int i) {
    return (B(t, 0x7352a + museum_offsets[k] + (i >> 1)) >> ((i & 1) * 4)) & 15;
}
static void set_donor(u8 *t, int k, int i, int d) {
    u8 *p = t + 0x7352a + museum_offsets[k] + (i >> 1);
    int sh = (i & 1) * 4;
    *p = (*p & ~(15 << sh)) | (d << sh);
}
static void museum_timestamp(u8 *t) {
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < museum_sizes[k]; i++) {
            if (!donor(t, k, i)) {
                FN(TR_reset__12dTimeStamp_cFv, void (*)(void *))(t + 0x7352a + 0x6c);
                return;
            }
        }
    }
    if (FN(TR_isNone__12dTimeStamp_cFv, int (*)(void *))(t + 0x7352a + 0x6c)) {
        FN(TR_setNow__12dTimeStamp_cFv, void (*)(void *))(t + 0x7352a + 0x6c);
    }
}
static int fill_donor(void) {
    return priv() ? target_slot + 1 : 5;
}
static u8 *stock(u8 *t, int i) {
    return t + 0x5ec80 + shop_offsets[shop_kind] + i * 4;
}
static u8 *field(u8 *t) {
    return t + 0x68414;
}
static int unit_idx(void) {
    return tile_z * 16 + tile_x;
}
static int block_idx(void) {
    return (acre_z - 1) * 5 + acre_x - 1;
}
static int interior_acre(void) {
    return acre_x >= 1 && acre_x <= 5 && acre_z >= 1 && acre_z <= 5;
}
static u16 *unit_item(u8 *t) {
    return (u16 *)(field(t) + 0x62 + block_idx() * 0x200 + unit_idx() * 2);
}
static u8 *unit_grass(u8 *t) {
    return field(t) + 0x38a2 + block_idx() * 0x100 + unit_idx();
}
static u8 *unit_flags(u8 *t, int water) {
    return field(t) + (water ? 0x3582 : 0x3262) + block_idx() * 0x20 + tile_z * 2;
}
static const char *town_flag_name(int i) {
    switch (i) {
    case 1:
        return "TURNIPS SPOILED";
    case 7:
        return "BUILD WINDMILL";
    case 8:
        return "BUILD LIGHTHOUSE";
    case 9:
        return "BUILD FOUNTAIN";
    case 10:
        return "PUBLIC WORKS FUNDED";
    case 11:
        return "PUBLIC WORKS VOTE";
    case 12:
        return "LIGHTHOUSE BUILT";
    case 13:
        return "WINDMILL BUILT";
    case 26:
        return "FLAG6 BACKUP";
    case 31:
        return "BUS NET EVENT DONE";
    default:
        return "UNNAMED";
    }
}
static int extra_count(void) {
    if (!town_data()) {
        return 1;
    }
    switch (screen) {
    case TOWN:
        return 7;
    case TOWN_GRID_START:
        return 2;
    case TOWN_ACRES:
        return 7;
    case TOWN_GRID:
        return 7;
    case TOWN_TILE:
        return 7;
    case GROUND_ITEM:
        return 2;
    case TOWN_FLAGS:
        return min(7, 64 - town_flag_page * 7);
    case TOWN_VILLAGERS:
        return vr_scroll_rows(villager_page, VR_SLOTS, 6, 1);
    case TOWN_RESIDENT_OVERVIEW:
        return 6;
    case TOWN_RESIDENT:
        return 6;
    case TOWN_RESIDENT_ACTIONS:
        return 5;
    case TOWN_VILLAGER_PROPERTIES:
        return vr_scroll_rows(villager_property_page, VR_PROPERTY_ROWS, 7, 0);
    case TOWN_VILLAGER_MOOD:
        return 5;
    case TOWN_VILLAGER_APPOINTMENT:
        return 4;
    case TOWN_RESTORE_LIST:
        return vr_scroll_rows(vr_file_page, vr_file_count, 6, 1);
    case TOWN_VILLAGER_CONFIRM:
    case TOWN_REPLACE_CONFIRM:
        return 2;
    case TOWN_REPLACE_LIST:
        return vr_scroll_rows(replace_page, replace_count, 6, 1);
    case TOWN_INFO:
        return 7;
    case SHOPS:
        return 6;
    case NOOK_MENU:
        return 3;
    case SHOP_AUCTION:
        return min(7, 9 - auction_page * 7);
    case SHOP_STOCK:
        return min(7, shop_sizes[shop_kind] - shop_page * 7);
    case SHOP_SLOT:
        return 2;
    case SHOP_TURNIPS:
        return min(7, 15 - turnip_page * 7);
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        return max(1, min(7, result_count - item_page * 7));
    case MUSEUM:
        return 4;
    case MUSEUM_SECTION:
        return 7;
    case MUSEUM_ITEMS:
        return min(7, museum_sizes[museum_kind] - museum_page * 7);
    default:
        return 1;
    }
}
/* Keep the existing Left/Right page and value controls independent. */
static int villager_scroll(int direction) {
    int *page = 0, entries = 0, page_size = 6, fixed_rows = 1;
    switch (screen) {
    case TOWN_VILLAGERS: page = &villager_page; entries = VR_SLOTS; break;
    case TOWN_REPLACE_LIST: page = &replace_page; entries = replace_count; break;
    case TOWN_RESTORE_LIST: page = &vr_file_page; entries = vr_file_count; break;
    case SHOP_SEARCH:
        if (edit_page != TOWN_RESIDENT && edit_page != TOWN_VILLAGER_PROPERTIES) return 0;
        page = &item_page; entries = result_count; page_size = 7; fixed_rows = 0;
        break;
    case TOWN_VILLAGER_PROPERTIES: page = &villager_property_page; entries = VR_PROPERTY_ROWS; page_size = 7; fixed_rows = 0; break;
    case TOWN_RESIDENT_OVERVIEW:
    case TOWN_RESIDENT:
    case TOWN_RESIDENT_ACTIONS:
    case TOWN_VILLAGER_MOOD:
    case TOWN_VILLAGER_APPOINTMENT:
    case TOWN_VILLAGER_CONFIRM:
    case TOWN_REPLACE_CONFIRM:
        break;
    default:
        return 0;
    }
    if (!town_data()) { cursor = 0; return 1; }
    if (page) vr_scroll_step(page, &cursor, entries, page_size, fixed_rows, direction);
    else {
        int single_page = 0;
        vr_scroll_step(&single_page, &cursor, extra_count(), 7, 0, direction);
    }
    return 1;
}
static void extra_render(void) {
    u8 *t = town_data();
    if (!t) {
        line(0, town_block_reason ? town_block_reason : "TOWN DATA UNAVAILABLE");
        line(1, "BACK");
        return;
    }
    int i, j;
    u8 *p;
    switch (screen) {
    case TOWN:
        line(0, "TOWN SAVE EDITOR");
        line(1, "TOWN GRID / ACRES / GROUND TILES");
        line(2, "VILLAGERS");
        line(3, "TOWN FLAGS (64)");
        line(4, "TOWN FUND / PUBLIC WORKS / SETTINGS");
        line(5, "SHOPS");
        line(6, "MUSEUM");
        line(7, "EDIT TOWN NAME");
        break;
    case TOWN_GRID_START:
        line(0, "TOWN GRID / SELECT START");
        line(1, "LOAD CURRENT POSITION");
        line(2, "CHOOSE GRID / ACRES");
        break;
    case TOWN_ACRES:
        line(0, "TOWN ACRE MAP / HEX TYPE");
        for (i = 0; i < 7; i++) {
            line(i + 1, "Z");
            dec(i + 1, i);
            add(i + 1, "  ");
            for (j = 0; j < 7; j++) {
                add(i + 1, j == acre_x ? "[" : " ");
                hex(i + 1, H(field(t), (i * 7 + j) * 2) >> 1, 2);
                add(i + 1, j == acre_x ? "]" : " ");
            }
        }
        line(8, "UP/DOWN ROW   LEFT/RIGHT COLUMN   A EDIT ACRE");
        break;
    case TOWN_GRID:
        line(0, "7 X 7 ACRE GRID - SELECT X/Z");
        line(1, "ACRE X ");
        dec(1, acre_x);
        line(2, "ACRE Z ");
        dec(2, acre_z);
        line(3, "ACRE TYPE 0x");
        hex(3, H(field(t), (acre_z * 7 + acre_x) * 2) >> 1, 2);
        line(4, "ACRE FLAG ");
        dec(4, H(field(t), (acre_z * 7 + acre_x) * 2) & 1);
        line(5, "EDIT 16 X 16 GROUND TILES");
        line(6, "RELOAD CURRENT SCENE");
        line(7, scene() == 0 && ready(active_player()) ? "LOAD CURRENT POSITION"
                                                       : "CURRENT POSITION UNAVAILABLE");
        line(8, "LEFT/RIGHT COORDINATE   A EDIT   OUTDOORS ONLY");
        break;
    case TOWN_TILE:
        line(0, "ACRE ");
        dec(0, acre_x);
        add(0, ",");
        dec(0, acre_z);
        line(1, "TILE X ");
        dec(1, tile_x);
        line(2, "TILE Z ");
        dec(2, tile_z);
        line(3, "GROUND ITEM 0x");
        item_label(3, *unit_item(t));
        line(4, "GRASS WEAR ");
        dec(4, *unit_grass(t));
        line(5, "BURIED ");
        dec(5, !!(H(unit_flags(t, 0), 0) & (1u << tile_x)));
        line(6, "WATERED ");
        dec(6, !!(H(unit_flags(t, 1), 0) & (1u << tile_x)));
        line(7, scene() == 0 && ready(active_player()) ? "LOAD CURRENT POSITION"
                                                       : "CURRENT POSITION UNAVAILABLE");
        line(8, "A EDIT / TOGGLE   LEFT/RIGHT COORDINATE");
        break;
    case GROUND_ITEM:
        line(0, "GROUND ITEM 0x");
        item_label(0, *unit_item(t));
        line(1, "SEARCH NAME OR HEX ID");
        line(2, "SEARCH FIELD OBJECTS");
        break;
    case TOWN_FLAGS:
        line(0, "TOWN FLAGS / PAGE ");
        dec(0, town_flag_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = town_flag_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, j, 2);
            add(i + 1, " ");
            add(i + 1, town_flag_name(j));
            add(i + 1, FN(TR_isFlag__11dSaveTown_cCFi, int (*)(void *, int))(t, j) ? " [ON]" : " [OFF]");
        }
        line(8, "A TOGGLE   LEFT/RIGHT PAGE");
        break;
    case TOWN_VILLAGERS:
        line(0, "VILLAGERS / PAGE ");
        dec(0, villager_page + 1);
        for (i = 0; i < extra_count()-1; i++) {
            j = villager_page * 6 + i;
            line(i + 1, "SLOT ");
            dec(i + 1, j);
            add(i + 1, " ");
            animal_name(i + 1, animal_at(t, j));
        }
        line(i+1, "TELEPORT ALL VILLAGERS TO ME");
        line(8, "A SELECT   UP/DOWN SCROLL   LEFT/RIGHT PAGE");
        break;
    case TOWN_RESIDENT_OVERVIEW:
        p = town_animal(t);
        line(0, "VILLAGER "); animal_name(0, p);
        if (!p) { line(1, "EMPTY SLOT"); break; }
        line(1, "VILLAGER PROPERTIES");
        line(2, "TELEPORT TO VILLAGER");
        line(3, "TELEPORT TO HOUSE");
        line(4, "FRIENDSHIP / CLOTHING / ITEMS");
        line(5, "VILLAGER ACTIONS / RAW MEMORY");
        line(6, "TELEPORT VILLAGER TO ME");
        line(8, "A SELECT   B BACK");
        break;
    case TOWN_RESIDENT:
        p = town_animal(t);
        line(0, "EDIT VILLAGER ");
        animal_name(0, p);
        if (!p) {
            break;
        }
        line(1, "FRIENDSHIP WITH ");
        if (priv()) player_name(1,priv()); else add(1,"NO PLAYER");
        add(1, ": ");
        {
            u8 *m = friend_record(p, 0);
            if (m) {
                number(1, (float)(signed char)B(m, 0x88));
            } else {
                add(1, "NEW - A OR LEFT/RIGHT");
            }
        }
        line(2, "MOVING OUT ");
        add(2, FN(TR_isMovingOut__9dAnimal_cFv, int (*)(void *))(p) ? "YES" : "NO");
        line(3, "CLOTHING 0x");
        item_label(3, H(p, 0x2ffa));
        line(4, "WALL 0x");
        item_label(4, H(p, 0x3004));
        line(5, "CARPET 0x");
        item_label(5, H(p, 0x3006));
        line(6, "HELD ITEM 0x");
        item_label(6, H(p, 0x3008));
        line(8, "A EDIT   FRIENDSHIP LEFT/RIGHT   B BACK");
        break;
    case TOWN_RESIDENT_ACTIONS:
        line(0, "VILLAGER ACTIONS");
        line(1, town_animal(t)?"REPLACE VILLAGER":"SPAWN VILLAGER");
        line(2, "VILLAGER RAW MEMORY");
        line(3, "DELETE VILLAGER");
        line(4, "BACKUP VILLAGER TO SD");
        line(5, "RESTORE VILLAGER FROM SD");
        line(8, "A SELECT   B BACK");
        break;
    case TOWN_VILLAGER_CONFIRM:
        line(0, vr_action == 2 ? "DELETE VILLAGER" : vr_action == 3 ? "BACKUP VILLAGER" : "RESTORE VILLAGER");
        add(0, " ");
        if (vr_action == 4 && vr_file_selected >= 0 && vr_file_selected < vr_file_count) add(0, vr_files[vr_file_selected]);
        else animal_name(0, town_animal(t));
        line(1, vr_action == 2 ? "CONFIRM - REMOVE RESIDENT AND HOUSE" : vr_action == 3 ? "CONFIRM - CREATE NEW NAMED BACKUP" : "CONFIRM - RESTORE INTO SELECTED SLOT");
        line(2, "CANCEL");
        line(8, vr_action == 3 ? "SD CARD REQUIRED" : "RELOAD AREA AFTER CHANGES");
        break;
    case TOWN_RESTORE_LIST:
        line(0, "SD BACKUPS / PAGE "); dec(0,vr_file_page+1); add(0," OF "); dec(0,max(1,(vr_file_count+5)/6));
        line(1,"REFRESH SD FILES ("); dec(1,vr_file_count); add(1,")");
        for(i=1;i<extra_count();i++) line(i+1,vr_files[vr_file_page*6+i-1]);
        line(8,vr_file_count?"A SELECT   UP/DOWN SCROLL   LEFT/RIGHT PAGE":"NO BACKUPS FOUND - A REFRESH");
        break;
    case TOWN_VILLAGER_PROPERTIES:
        p=town_animal(t);
        line(0,"PROPERTIES: "); animal_name(0,p); add(0," "); dec(0,villager_property_page+1); add(0,"/"); dec(0,(VR_PROPERTY_ROWS+6)/7);
        if (!p) { line(1,"EMPTY SLOT"); break; }
        if (villager_property_page==1) {
            line(1,"LOCKED OUT: "); add(1,vr_is_locked_out(p)?"YES":"NO");
            u8 *a=vr_flea_actor(p); line(2,"FLEAS: "); add(2,!a?"UNAVAILABLE":W(a,0x2a54)==0?"YES":"NO");
            line(3,"ITEM REQUEST: "); if (B(p,0x2bf0)<5) item_label(3,H(p,0x2bee)); else add(3,"SELECT ITEM");
            line(4,"HIDE AND SEEK: "); add(4,vr_pending_kind(p)==20?"OFFER QUEUED":"QUEUE OFFER");
            line(5,"APPOINTMENT: "); if ((signed char)B(t+VR_TOWN_ANIMALS,0x1e2fa)==villager_slot && B(t+VR_TOWN_ANIMALS,0x1e2f4)>=17 && B(t+VR_TOWN_ANIMALS,0x1e2f4)<=18) add(5,"SCHEDULED"); else add(5,"SET TIME / PLACE");
            line(6,"DELIVERY REQUEST: "); add(6,vr_pending_kind(p)==7?"OFFER QUEUED":"QUEUE OFFER");
            char speech[17]; vr_speech_read(p,0,speech); line(7,"NICKNAME: "); add(7,speech[0]?speech:"DEFAULT");
            line(8,"A SELECT / TOGGLE   UP/DOWN SCROLL"); break;
        }
        if (villager_property_page==2) {
            char speech[17]; vr_speech_read(p,1,speech); line(1,"GREETING: "); add(1,speech[0]?speech:"DEFAULT");
            line(8,"A EDIT   UP/DOWN SCROLL"); break;
        }
        line(1,"PLACE: "); add(1,vr_place_name(B(p,0x3034)));
        line(2,"DAYTIME PLAN: "); add(2,vr_place_name(B(p,0x3033)));
        line(3,"SLEEPING: "); add(3,B(p,0x3034)==4?"YES":"NO");
        line(4,"SICK: "); j=vr_is_sick(t); add(4,j<0?"UNAVAILABLE":j?"YES":"NO");
        line(5,"MOVING OUT: "); add(5,FN(TR_isMovingOut__9dAnimal_cFv,int (*)(void *))(p)?"YES":"NO");
        line(6,"EMOTION: "); add(6,villager_mood_name(p));
        line(7,"MOVING IN: "); add(7,(H(p,0x3030)&0xc000)==0xc000?"YES":"NO"); add(7,B(p,0x3034)==3?" / HOME STAY":"");
        line(8,"UP/DOWN SELECT   LEFT/RIGHT CHANGE   A SELECT");
        break;
    case TOWN_VILLAGER_APPOINTMENT:
        line(0,"APPOINTMENT: "); animal_name(0,town_animal(t));
        line(1,"HOUR: "); dec(1,vr_appointment_hour);
        line(2,"MINUTE: "); dec(2,vr_appointment_minute);
        line(3,"WHERE: "); add(3,vr_appointment_kind==17?"VILLAGER'S HOUSE":"PLAYER'S HOUSE");
        line(4,"SCHEDULE FOR "); if (priv()) player_name(4,priv());
        line(8,"LEFT/RIGHT CHANGE   A SCHEDULE   B BACK"); break;
    case TOWN_VILLAGER_MOOD:
        p=town_animal(t);
        line(0,"EMOTION: "); animal_name(0,p);
        line(1,"NORMAL"); line(2,"HAPPY"); line(3,"ANGRY"); line(4,"SAD");
        line(5,"DURATION: "); dec(5,villager_mood_minutes); add(5," MIN");
        line(8,"A APPLY / LEFT-RIGHT DURATION   B BACK");
        break;
    case TOWN_REPLACE_LIST:
        line(0, "REPLACE / PAGE ");
        dec(0, replace_page + 1);
        add(0, " OF ");
        dec(0, max(1, (replace_count + 5) / 6));
        line(1, "SEARCH: ");
        add(1, replace_query[0] ? replace_query : "ALL VILLAGERS");
        if (!replace_query[0]) { add(1, " ("); dec(1, replace_roster_count); add(1, ")"); }
        for (i = 1; i < extra_count(); i++) {
            j = replace_ids[replace_page * 6 + i - 1];
            line(i + 1, "0x");
            hex(i + 1, j, 4);
            add(i + 1, " ");
            add(i + 1, replace_names[j]);
            if (vr_resident_present(t, j)) add(i + 1, " [IN TOWN]");
        }
        line(8, replace_count ? "A SELECT   UP/DOWN SCROLL   LEFT/RIGHT PAGE" : "NO MATCHES - SEARCH AGAIN");
        break;
    case TOWN_REPLACE_CONFIRM:
        line(0, town_animal(t)?"REPLACE ":"SPAWN ");
        if (town_animal(t)) { animal_name(0,town_animal(t)); add(0," WITH "); }
        if (replace_id >= 0 && replace_id < VR_NPC_COUNT) add(0, replace_names[replace_id]);
        line(1, "CONFIRM - RESET VILLAGER DATA");
        line(2, "CANCEL");
        line(8, "HOUSE AUTO-PLACED IF NEEDED / RELOAD AREA");
        break;
    case TOWN_INFO:
        line(0, "TOWN FUND AND SETTINGS");
        line(1, "PUBLIC WORKS BELLS ");
        dec(1, W(t, 0x5ec7c));
        line(2, "PERFECT DAYS ");
        number(2, (float)(signed char)B(t, 0x683c6));
        line(3, "NATIVE FRUIT 0x");
        item_label(3, H(t, 0x683c2));
        line(4, "GRASS SHAPE ");
        dec(4, B(field(t), 0x51a3));
        line(5, "GATE STYLE ");
        dec(5, B(t, 0x5eae0));
        line(6, "VILLAGER HOUSE STYLE ");
        dec(6, B(t, 0x5eb00));
        line(7, "PUBLIC WORKS VOTE DAYS ");
        dec(7, B(t, 0x735cb));
        line(8, "A EDIT VIA USB KEYBOARD");
        break;
    case SHOPS:
        line(0, "SHOPS / STOCK");
        for (i = 0; i < 5; i++) {
            line(i + 1, shop_names[i]);
        }
        line(6, "AUCTION HOUSE");
        break;
    case NOOK_MENU:
        line(0, "NOOK'S / STORE AND CATALOG");
        line(1, "RETAIL STOCK");
        line(2, "STORE STAGE < ");
        add(2, (const char *[]){"CRANNY", "NOOK N GO", "NOOKWAY", "NOOKINGTONS"}[min(3, W(t, 0x630c0))]);
        add(2, " >");
        line(3, "CATALOG EDITOR");
        line(8, "A SELECT / LEFT RIGHT CHANGE STAGE OUTDOORS");
        break;
    case SHOP_STOCK:
        line(0, shop_names[shop_kind]);
        add(0, " / PAGE ");
        dec(0, shop_page + 1);
        if (shop_kind == 0) {
            add(0, " STAGE ");
            dec(0, W(t, 0x630c0));
        }
        for (i = 0; i < extra_count(); i++) {
            j = shop_page * 7 + i;
            p = stock(t, j);
            line(i + 1, "#");
            dec(i + 1, j);
            add(i + 1, " 0x");
            item_label(i + 1, H(p, 0));
            add(i + 1, B(p, 2) ? " [SOLD]" : " [IN STOCK]");
        }
        line(8, "A SLOT   LEFT/RIGHT PAGE");
        break;
    case SHOP_SLOT:
        p = stock(t, shop_slot);
        line(0, shop_names[shop_kind]);
        add(0, " SLOT ");
        dec(0, shop_slot);
        line(1, "ITEM 0x");
        item_label(1, H(p, 0));
        line(2, "SOLD OUT ");
        add(2, B(p, 2) ? "YES" : "NO");
        line(8, "A ITEM SEARCH / TOGGLE - REENTER TO REFRESH");
        break;
    case SHOP_TURNIPS:
        line(0, "TURNIP PRICES / PAGE ");
        dec(0, turnip_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = turnip_page * 7 + i;
            line(i + 1, j == 0 ? "JOAN BUY PRICE " : "NOOK PRICE SLOT ");
            if (j) {
                dec(i + 1, j - 1);
                add(i + 1, " ");
            }
            dec(i + 1, W(t, 0x63200 + j * 4));
        }
        line(8, "A EDIT BELLS   LEFT/RIGHT PAGE");
        break;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        line(0, edit_item_title());
        add(0, " / PAGE ");
        dec(0, item_page + 1);
        if (!result_count) {
            line(1, "NO MATCHES - BACK");
            break;
        }
        for (i = 0; i < extra_count(); i++) {
            j = item_page * 7 + i;
            line(i + 1, "0x");
            hex(i + 1, results[j].id, 4);
            add(i + 1, " ");
            add(i + 1, screen == GROUND_SEARCH && results[j].id < 0xe5 ? fg_names[results[j].id]
                                                                       : results[j].name);
        }
        line(8, "A APPLY ITEM   LEFT/RIGHT PAGE   B BACK");
        break;
    case SHOP_AUCTION:
        line(0, "AUCTION LISTINGS (READ ONLY) / PAGE ");
        dec(0, auction_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = auction_page * 7 + i;
            p = t + 0x63c40 + j * 0x78;
            line(i + 1, "#");
            dec(i + 1, j);
            add(i + 1, " ");
            if (!FN(TR_isValid__12dSvAucItem_cCFv, int (*)(void *))(p)) {
                add(i + 1, "EMPTY");
                continue;
            }
            item_label(i + 1, H(p, 0));
            add(i + 1, B(p, 2) ? " SOLD " : " MIN ");
            dec(i + 1, W(p, 0x30));
        }
        line(8, "LEFT/RIGHT PAGE   B BACK   NO SETTLEMENT EDIT");
        break;
    case MUSEUM:
        line(0, "MUSEUM DONATIONS");
        for (i = 0; i < 4; i++) {
            int n = 0;
            for (j = 0; j < museum_sizes[i]; j++) {
                n += !!donor(t, i, j);
            }
            line(i + 1, museum_names[i]);
            add(i + 1, " ");
            dec(i + 1, n);
            add(i + 1, " / ");
            dec(i + 1, museum_sizes[i]);
        }
        break;
    case MUSEUM_SECTION:
        line(0, museum_names[museum_kind]);
        line(1, "EDIT INDIVIDUAL DONATIONS");
        line(2, "FILL SECTION (KEEP EXISTING DONORS)");
        line(3, "CLEAR SECTION");
        line(4, "FILL ALL MUSEUM SECTIONS");
        line(5, "CLEAR ALL MUSEUM SECTIONS");
        line(6, "FILL DONOR ");
        dec(6, fill_donor());
        line(7, "RETURN TO MUSEUM");
        line(8, warp_confirm >= 1 && warp_confirm <= 4 ? "PRESS A AGAIN TO CONFIRM"
                                                       : "A TWICE TO CONFIRM BULK EDITS");
        break;
    case MUSEUM_ITEMS:
        line(0, museum_names[museum_kind]);
        add(0, " / PAGE ");
        dec(0, museum_page + 1);
        for (i = 0; i < extra_count(); i++) {
            j = museum_page * 7 + i;
            line(i + 1, "#");
            dec(i + 1, j);
            add(i + 1, " ");
            museum_item_label(i + 1, j);
            add(i + 1, " DONOR ");
            dec(i + 1, donor(t, museum_kind, j));
        }
        line(8, "A TOGGLE   +/- DONOR   LEFT/RIGHT PAGE");
        break;
    }
}
static int shop_edit_safe(void) {
    u32 r = scene();
    return !(r >= 0x27 && r <= 0x2c) && !(r >= 0x2e && r <= 0x37);
}
static int extra_allowed(int s) {
    if (s == TOWN_GRID || s == TOWN_TILE || s == GROUND_ITEM || s == GROUND_SEARCH) {
        return scene() == 0;
    }
    if (s == SHOP_SLOT || s == SHOP_STOCK) {
        return shop_edit_safe();
    }
    if (s == MUSEUM_SECTION || s == MUSEUM_ITEMS) {
        return !(scene() >= 0x1e && scene() <= 0x26);
    }
    return 1;
}
static void extra_error(const char *s) {
    status(s);
    notice(screen);
}
static int extra_back(void) {
    switch (screen) {
    case TOWN_GRID_START:
    case TOWN_FLAGS:
    case TOWN_VILLAGERS:
    case TOWN_INFO:
        set_screen(TOWN);
        return 1;
    case TOWN_ACRES:
        set_screen(TOWN_GRID_START);
        return 1;
    case TOWN_GRID:
        set_screen(TOWN_ACRES);
        cursor = acre_z;
        return 1;
    case TOWN_TILE:
        set_screen(TOWN_GRID);
        return 1;
    case GROUND_ITEM:
        set_screen(TOWN_TILE);
        return 1;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        set_screen(edit_page);
        cursor = edit_row;
        return 1;
    case TOWN_VILLAGER_CONFIRM:
        set_screen(vr_action == 4 ? TOWN_RESTORE_LIST : TOWN_RESIDENT_ACTIONS);
        return 1;
    case TOWN_RESTORE_LIST:
        set_screen(TOWN_RESIDENT_ACTIONS);
        return 1;
    case TOWN_VILLAGER_APPOINTMENT:
        villager_property_page=VR_PROPERTY_APPOINTMENT/7; set_screen(TOWN_VILLAGER_PROPERTIES); cursor=VR_PROPERTY_APPOINTMENT%7; return 1;
    case TOWN_VILLAGER_MOOD:
        villager_property_page=0; set_screen(TOWN_VILLAGER_PROPERTIES); cursor=5;
        return 1;
    case TOWN_VILLAGER_PROPERTIES:
        set_screen(TOWN_RESIDENT_OVERVIEW);
        return 1;
    case TOWN_REPLACE_CONFIRM:
        set_screen(TOWN_REPLACE_LIST);
        return 1;
    case TOWN_REPLACE_LIST:
        set_screen(TOWN_RESIDENT_ACTIONS);
        return 1;
    case TOWN_RESIDENT_ACTIONS:
        { u8 *current = town_data();
        if (current && town_animal(current)) { set_screen(TOWN_RESIDENT_OVERVIEW); cursor = 4; }
        else set_screen(TOWN_VILLAGERS); }
        return 1;
    case TOWN_RESIDENT:
        set_screen(TOWN_RESIDENT_OVERVIEW); cursor = 3;
        return 1;
    case TOWN_RESIDENT_OVERVIEW:
        set_screen(TOWN_VILLAGERS); cursor = villager_slot % 6;
        return 1;
    case SHOP_SLOT:
        set_screen(SHOP_STOCK);
        return 1;
    case NOOK_MENU:
        set_screen(SHOPS);
        return 1;
    case SHOP_STOCK:
        if (shop_kind == 0) {
            set_screen(NOOK_MENU);
            return 1;
        }
        set_screen(SHOPS);
        return 1;
    case SHOP_TURNIPS:
    case SHOP_AUCTION:
        set_screen(SHOPS);
        return 1;
    case MUSEUM_ITEMS:
        set_screen(MUSEUM_SECTION);
        return 1;
    case MUSEUM_SECTION:
        set_screen(MUSEUM);
        return 1;
    default:
        return 0;
    }
}
/* Shared native update path for A and Left/Right. */
static void villager_property_change(u8 *t, int i, int direction) {
        u8 *p=town_animal(t);
        if (!p || i<0 || i>=VR_PROPERTY_ROWS) return;
        { const char *error=0;
        if (i==0) error=vr_set_place(t,p,B(p,0x3034)==0?1:0);
        else if (i==1) error=vr_set_place(t,p,B(p,0x3033)==0?1:0);
        else if (i==2) error=vr_set_place(t,p,B(p,0x3034)==4?1:4);
        else if (i==3) error=vr_toggle_sick(t,p);
        else if (i==4) {
            FN(FN(TR_isMovingOut__9dAnimal_cFv,int (*)(void *))(p)?TR_clearMoving__9dAnimal_cFv:TR_setMovingOut__9dAnimal_cFv,void (*)(void *))(p);
            FN(TR_updateChecksum__13dAnimalSave_cFv,void (*)(void *))(t+VR_TOWN_ANIMALS);
        }
        else if (i==VR_PROPERTY_MOVING_IN) {
            if (!vr_edit_ready() || !vr_properties_ready() || !vr_native_ready()) error="MOVING IN SIGNATURE MISMATCH";
            else {
                if ((H(p,0x3030)&0xc000)==0xc000) {
                    FN(TR_clearMoving__9dAnimal_cFv,void (*)(void *))(p);
                    H(p,0x300a)=0;
                } else {
                    FN(VR_NATIVE_EDIT_MOVING_IN,void (*)(void *))(p);
                    FN(VR_NATIVE_EDIT_BOX_FTR,void (*)(void *))(p);
                    B(p,0x3033)=B(p,0x3034)=1;
                    FN(VR_NATIVE_CLEAR_PLACE_TIME,void (*)(void *))(p);
                }
                FN(VR_NATIVE_CHECKSUM,void (*)(void *))(t+VR_TOWN_ANIMALS);
            }
        }
        else if (i==VR_PROPERTY_LOCKED_OUT) error=vr_toggle_lock(t,p);
        else if (i==VR_PROPERTY_FLEAS) error=vr_toggle_flea(p);
        else if (i==VR_PROPERTY_REQUEST && !direction) {
            if (!vr_capture_quest(p)) error="SELECT A PLAYER FIRST";
            else edit_item_keyboard(TOWN_VILLAGER_PROPERTIES,cursor);
        }
        else if (i==VR_PROPERTY_HIDE && !direction) error=vr_offer(t,p,20);
        else if (i==VR_PROPERTY_DELIVERY && !direction) error=vr_offer(t,p,7);
        else if (i==VR_PROPERTY_APPOINTMENT && !direction) {
            if (!vr_capture_quest(p)) error="SELECT A PLAYER FIRST";
            else { Calendar *now=current_time(); if (now && valid_time(now)) { int minutes=min(21*60+59,max(6*60,now->hour*60+now->min+30)); vr_appointment_hour=minutes/60; vr_appointment_minute=minutes%60; } set_screen(TOWN_VILLAGER_APPOINTMENT); }
        }
        else if ((i==VR_PROPERTY_NICKNAME || i==VR_PROPERTY_GREETING) && !direction) {
            if (!vr_capture_quest(p)) error="SELECT A PLAYER FIRST";
            else { int greeting=i==VR_PROPERTY_GREETING; keyboard(greeting?16:15); vr_speech_read(p,greeting,session->entry); }
        }
        else if (i==VR_PROPERTY_EMOTION) {
            if (!direction) set_screen(TOWN_VILLAGER_MOOD);
            else {
                int mood=villager_mood_value(p);
                error=mood<0?"NATIVE MOOD UNAVAILABLE OUTSIDE TOWN":villager_set_mood(p,vr_mood_step(mood,direction));
            }
        }
        if (error) extra_error(error); }
}
static int extra_adjust(int d, int big) {
    u8 *t = town_data();
    if (!t) {
        return 1;
    }
    switch (screen) {
    case TOWN_VILLAGER_APPOINTMENT:
        if (cursor==0) vr_appointment_hour=6+(vr_appointment_hour-6+d+16)%16;
        else if (cursor==1) vr_appointment_minute=(vr_appointment_minute+d+60)%60;
        else if (cursor==2) vr_appointment_kind=vr_appointment_kind==17?18:17;
        return 1;
    case TOWN_VILLAGER_MOOD:
        if (cursor==4) villager_mood_minutes=max(1,min(VR_MOOD_MINUTES_MAX,villager_mood_minutes+d));
        return 1;
    case TOWN_VILLAGER_PROPERTIES:
        villager_property_change(t, villager_property_page*7+cursor, d);
        return 1;
    case NOOK_MENU:
        if (cursor == 1 && scene() == 0 && ready(active_player())) {
            int n = (int)W(t, 0x630c0);
            if (n >= 0 && n <= 3) {
                FN(TR_setStage__11dSaveShop_cFi, void (*)(void *, int))(t + 0x630c0, (n + d + 4) % 4);
            }
        }
        return 1;
    case TOWN_ACRES:
        acre_x = max(0, min(6, acre_x + d));
        return 1;
    case SHOP_AUCTION:
        auction_page = max(0, min(1, auction_page + d));
        cursor = 0;
        return 1;
    case TOWN_GRID:
        if (cursor == 0) {
            acre_x = max(0, min(6, acre_x + d));
        } else if (cursor == 1) {
            acre_z = max(0, min(6, acre_z + d));
        }
        return 1;
    case TOWN_TILE:
        if (cursor == 0) {
            tile_x = max(0, min(15, tile_x + d));
        } else if (cursor == 1) {
            tile_z = max(0, min(15, tile_z + d));
        }
        return 1;
    case TOWN_FLAGS:
        town_flag_page = max(0, min(9, town_flag_page + d));
        cursor = 0;
        return 1;
    case TOWN_VILLAGERS:
        villager_page = max(0, min(1, villager_page + d));
        cursor = 0;
        return 1;
    case TOWN_RESTORE_LIST:
        vr_file_page=max(0,min(max(0,(vr_file_count-1)/6),vr_file_page+d)); cursor=0; return 1;
    case TOWN_REPLACE_LIST:
        replace_page = max(0, min(max(0, (replace_count - 1) / 6), replace_page + d));
        cursor = 0;
        return 1;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        item_page = max(0, min(max(0, (result_count - 1) / 7), item_page + d));
        cursor = 0;
        return 1;
    case SHOP_STOCK:
        shop_page = max(0, min((shop_sizes[shop_kind] - 1) / 7, shop_page + d));
        cursor = 0;
        return 1;
    case SHOP_TURNIPS:
        turnip_page = max(0, min(2, turnip_page + d));
        cursor = 0;
        return 1;
    case MUSEUM_ITEMS:
        if (big && extra_allowed(screen)) {
            int j = museum_page * 7 + cursor;
            int n = donor(t, museum_kind, j);
            n = max(0, min(5, n + d));
            while (n > 0 && n < 5 && !saved_slot(n - 1)) {
                n += d;
            }
            set_donor(t, museum_kind, j, max(0, min(5, n)));
            museum_timestamp(t);
        } else {
            museum_page = max(0, min((museum_sizes[museum_kind] - 1) / 7, museum_page + d));
            cursor = 0;
        }
        return 1;
    case TOWN_RESIDENT:
        if (cursor == 0 && extra_allowed(screen)) {
            u8 *m = friend_record(town_animal(t), 1);
            if (m) {
                int n = (signed char)B(m, 0x88);
                B(m, 0x88) = (u8)max(-128, min(127, n + d * (big ? 10 : 1)));
                FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
            } else extra_error("NO PLAYER OR FREE FRIENDSHIP RECORD");
        }
        return 1;
    default:
        return 1;
    }
}
static void extra_edit(void) {
    edit_page = screen;
    edit_row = cursor;
    keyboard(5);
}
static void extra_activate(void) {
    u8 *t = town_data();
    if (!t) {
        if (!extra_back()) {
            set_screen(MAIN);
        }
        return;
    }
    int i = cursor, j;
    u8 *p;
    switch (screen) {
    case TOWN:
        if (i == 6) {
            open_town_name();
        } else {
            set_screen((int[]){TOWN_GRID_START, TOWN_VILLAGERS, TOWN_FLAGS, TOWN_INFO, SHOPS, MUSEUM}[i]);
        }
        break;
    case TOWN_GRID_START:
        if (i == 0) {
            if (jump_current_tile()) {
                set_screen(TOWN_TILE);
            } else {
                extra_error("NO CURRENT OUTDOOR TOWN TILE");
            }
        } else {
            set_screen(TOWN_ACRES);
            cursor = acre_z;
        }
        break;
    case TOWN_ACRES:
        acre_z = i;
        set_screen(TOWN_GRID);
        break;
    case TOWN_GRID:
        if (i == 6) {
            if (jump_current_tile()) {
                set_screen(TOWN_TILE);
            } else {
                extra_error("NO CURRENT OUTDOOR TOWN TILE");
            }
        } else if (i == 4) {
            if (!extra_allowed(screen)) {
                extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
                break;
            }
            if (interior_acre()) {
                set_screen(TOWN_TILE);
            } else {
                extra_error("BORDER ACRE HAS NO SAVED TILES");
            }
        } else if (i == 5) {
            if (request_clock_reload()) {
                close_session();
            } else {
                extra_error("SCENE RELOAD UNAVAILABLE");
            }
        } else if (i >= 2) {
            if (!extra_allowed(screen)) {
                extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
            } else if (i == 3) {
                H(field(t), (acre_z * 7 + acre_x) * 2) ^= 1;
            } else {
                extra_edit();
            }
        }
        break;
    case TOWN_TILE:
        if (i == 6) {
            if (!jump_current_tile()) {
                extra_error("NO CURRENT OUTDOOR TOWN TILE");
            }
            break;
        }
        if (i < 2) {
            break;
        }
        if (!extra_allowed(screen)) {
            extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
            break;
        }
        if (i >= 4) {
            H(unit_flags(t, i == 5), 0) ^= 1u << tile_x;
        } else if (i == 2) {
            edit_item_keyboard(TOWN_TILE, 2);
        } else {
            extra_edit();
        }
        break;
    case GROUND_ITEM:
        if (!extra_allowed(screen)) {
            extra_error("EDIT TERRAIN OUTSIDE IN TOWN");
            break;
        }
        edit_item_keyboard(TOWN_TILE, 2);
        break;
    case GROUND_SEARCH:
    case SHOP_SEARCH:
        edit_item_commit();
        break;
    case TOWN_FLAGS:
        j = town_flag_page * 7 + i;
        FN(FN(TR_isFlag__11dSaveTown_cCFi, int (*)(void *, int))(t, j) ? TR_clearFlag__11dSaveTown_cFi
                                                                       : TR_setFlag__11dSaveTown_cFi,
           void (*)(void *, int))(t, j);
        break;
    case TOWN_VILLAGERS:
        if (i == extra_count()-1) { villager_gather(t, VR_GATHER_ALL); break; }
        villager_slot = villager_page * 6 + i;
        if (town_animal(t)) {
            set_screen(TOWN_RESIDENT_OVERVIEW);
        } else {
            set_screen(TOWN_RESIDENT_ACTIONS); cursor = 0;
        }
        break;
    case TOWN_RESIDENT_OVERVIEW:
        p = town_animal(t);
        if (!p) { set_screen(TOWN_VILLAGERS); break; }
        if (i == 0) { villager_property_page=0; set_screen(TOWN_VILLAGER_PROPERTIES); }
        else if (i == 1 || i == 2) {
            const char *error = villager_teleport(t, p, i == 2);
            if (error) extra_error(error);
        } else if (i == 3) set_screen(TOWN_RESIDENT);
        else if (i == 4) set_screen(TOWN_RESIDENT_ACTIONS);
        else if (i == 5) villager_gather(t, villager_slot);
        break;
    case TOWN_RESIDENT:
        p = town_animal(t);
        if (!p) {
            break;
        }
        if (i == 1) {
            FN(FN(TR_isMovingOut__9dAnimal_cFv, int (*)(void *))(p) ? TR_clearMoving__9dAnimal_cFv
                                                                    : TR_setMovingOut__9dAnimal_cFv,
               void (*)(void *))(p);
            FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
        } else if (i >= 2 && i <= 5) {
            edit_item_keyboard(TOWN_RESIDENT, i);
        } else {
            extra_edit();
        }
        break;
    case TOWN_RESIDENT_ACTIONS:
        p = town_animal(t);
        if (!p && i != 0 && i != 4) { extra_error("EMPTY SLOT - SPAWN OR RESTORE AVAILABLE"); break; }
        if (i == 0) vr_open();
        else if (i == 1) {
            raw_addr = (u32)p;
            raw_type = 2;
            set_screen(RAW_MEMORY);
        } else if (i == 4) vr_open_restore(t);
        else {
            vr_capture_slot(t); vr_action = i;
            set_screen(TOWN_VILLAGER_CONFIRM); cursor = 1;
        }
        break;
    case TOWN_RESTORE_LIST:
        if (i == 0) vr_open_restore(t);
        else if (vr_file_page*6+i-1 < vr_file_count) {
            vr_file_selected=vr_file_page*6+i-1; vr_action=4;
            set_screen(TOWN_VILLAGER_CONFIRM); cursor=1;
        }
        break;
    case TOWN_VILLAGER_PROPERTIES:
        villager_property_change(t, villager_property_page*7+i, 0);
        break;
    case TOWN_VILLAGER_APPOINTMENT:
        if (i<3) extra_adjust(1,0);
        else { const char *error=vr_appointment(t,town_animal(t));
            if (error) extra_error(error);
            else { villager_property_page=VR_PROPERTY_APPOINTMENT/7; set_screen(TOWN_VILLAGER_PROPERTIES); cursor=VR_PROPERTY_APPOINTMENT%7; extra_error("APPOINTMENT SCHEDULED"); }
        } break;
    case TOWN_VILLAGER_MOOD:
        if (i==4) { villager_mood_minutes=villager_mood_minutes%VR_MOOD_MINUTES_MAX+1; break; }
        { const char *error=villager_set_mood(town_animal(t),i);
        if (error) extra_error(error);
        else { villager_property_page=0; set_screen(TOWN_VILLAGER_PROPERTIES); cursor=5; } }
        break;
    case TOWN_VILLAGER_CONFIRM:
        if (i == 1) set_screen(vr_action == 4 ? TOWN_RESTORE_LIST : TOWN_RESIDENT_ACTIONS);
        else {
            p = town_animal(t);
            const char *error = vr_action == 2 ? vr_delete(t, p) : vr_action == 3 ? vr_backup(t, p) : vr_restore(t, p);
            if (error) extra_error(error);
            else {
                set_screen(vr_action == 2 ? TOWN_VILLAGERS : TOWN_RESIDENT_ACTIONS);
                extra_error(vr_action == 2 ? "VILLAGER DELETED - RELOAD AREA" : vr_action == 3 ? "SD BACKUP VERIFIED" : "VILLAGER RESTORED - RELOAD AREA");
            }
        }
        break;
    case TOWN_REPLACE_LIST:
        if (i == 0) keyboard(14);
        else if (replace_page * 6 + i - 1 < replace_count) {
            replace_id = replace_ids[replace_page * 6 + i - 1];
            set_screen(TOWN_REPLACE_CONFIRM); cursor = 1;
        }
        break;
    case TOWN_REPLACE_CONFIRM:
        if (i == 1) set_screen(TOWN_REPLACE_LIST);
        else {
            const char *error = vr_replace(t, replace_id);
            if (error) extra_error(error);
            else {
                set_screen(TOWN_RESIDENT_OVERVIEW);
                extra_error("VILLAGER REPLACED - RELOAD AREA");
            }
        }
        break;
    case TOWN_INFO:
        if (i == 2) {
            edit_item_keyboard(TOWN_INFO, 2);
        } else {
            extra_edit();
        }
        break;
    case SHOPS:
        if (i == 0) {
            set_screen(NOOK_MENU);
        } else if (i < 4) {
            shop_kind = i;
            shop_page = 0;
            set_screen(SHOP_STOCK);
        } else if (i == 4) {
            turnip_page = 0;
            set_screen(SHOP_TURNIPS);
        } else if (i == 5) {
            auction_page = 0;
            set_screen(SHOP_AUCTION);
        }
        break;
    case NOOK_MENU:
        if (i == 0) {
            shop_kind = 0;
            shop_page = 0;
            set_screen(SHOP_STOCK);
        } else if (i == 1) {
            if (scene() == 0 && ready(active_player())) {
                extra_adjust(1, 0);
            } else {
                extra_error("CHANGE NOOK STAGE OUTDOORS");
            }
        } else if (i == 2) {
            open_catalog(NOOK_MENU);
        }
        break;
    case SHOP_STOCK:
        shop_slot = shop_page * 7 + i;
        set_screen(SHOP_SLOT);
        break;
    case SHOP_SLOT:
        if (!extra_allowed(screen)) {
            extra_error("LEAVE SHOP BEFORE EDITING STOCK");
            break;
        }
        if (i == 1) {
            B(stock(t, shop_slot), 2) = !B(stock(t, shop_slot), 2);
        } else {
            edit_item_keyboard(SHOP_SLOT, 0);
        }
        break;
    case SHOP_TURNIPS:
        extra_edit();
        break;
    case SHOP_AUCTION:
        break;
    case MUSEUM:
        museum_kind = i;
        set_screen(MUSEUM_SECTION);
        break;
    case MUSEUM_SECTION:
        if (i == 0) {
            museum_page = 0;
            set_screen(MUSEUM_ITEMS);
            break;
        }
        if (i == 6) {
            extra_back();
            break;
        }
        if (i == 5) {
            break;
        }
        if (!extra_allowed(screen)) {
            extra_error("LEAVE MUSEUM BEFORE EDITING");
            break;
        }
        if (warp_confirm != i) {
            warp_confirm = i;
            line(8, "PRESS A AGAIN TO CONFIRM");
            break;
        }
        for (int k = 0; k < 4; k++) {
            if (i >= 3 || k == museum_kind) {
                for (j = 0; j < museum_sizes[k]; j++) {
                    if (i == 2 || i == 4) {
                        set_donor(t, k, j, 0);
                    } else if (!donor(t, k, j)) {
                        set_donor(t, k, j, fill_donor());
                    }
                }
            }
        }
        museum_timestamp(t);
        warp_confirm = -1;
        break;
    case MUSEUM_ITEMS:
        if (!extra_allowed(screen)) {
            extra_error("LEAVE MUSEUM BEFORE EDITING");
            break;
        }
        j = museum_page * 7 + i;
        set_donor(t, museum_kind, j, donor(t, museum_kind, j) ? 0 : fill_donor());
        museum_timestamp(t);
        break;
    }
}
static int extra_submit(const char *s) {
    u8 *t = town_data();
    u32 v;
    int r = edit_row, k = edit_page;
    u8 *p;
    int base = 10;
    if (k == TOWN_GRID || k == SHOP_SLOT || (k == TOWN_TILE && r == 2) || (k == TOWN_INFO && r == 2) ||
        (k == TOWN_RESIDENT && r >= 2)) {
        base = 16;
    }
    set_screen(k);
    cursor = r;
    if (!t || !extra_allowed(k)) {
        return 0;
    }
    if (k == TOWN_RESIDENT && r == 0) {
        float f;
        if (!parse_float(s, &f) || f < -128 || f > 127) return 0;
        u8 *m = friend_record(town_animal(t), 1);
        if (!m) return 0;
        B(m, 0x88) = (u8)(signed char)f;
        FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
        return 1;
    }
    if (!parse_uint(s, base, &v)) {
        return 0;
    }
    switch (k) {
    case TOWN_GRID:
        if (v >= 0xb8) {
            return 0;
        }
        {
            u16 *a = (u16 *)(field(t) +
                             (acre_z * 7 + acre_x) * 2); /* Keep topology and facility kind consistent. */
            if (FN(TR_fn_800812C8, int (*)(int))(*a >> 1) != FN(TR_fn_800812C8, int (*)(int))(v)) {
                return 0;
            }
            *a = (v << 1) | (*a & 1);
        }
        break;
    case TOWN_TILE:
        if (r == 2) { /* Accept only actual field object IDs or validated pocket IDs. */
            if (!interior_acre() || !(v < 0xe5 || valid_item(v))) {
                return 0;
            }
            *unit_item(t) = (u16)v;
        } else {
            if (v > 255) {
                return 0;
            }
            void *g = FN(TR_getEditor__9dFootmarkFv, void *(*)(void))();
            if (!ptr(g, 0x50a0)) {
                return 0;
            }
            FN(TR_setUnit__Q29dFootmark8Editor_cFiiii,
               void (*)(void *, int, int, int, int))(g, acre_x * 16 + tile_x, acre_z * 16 + tile_z, v, 1);
        }
        break;
    case TOWN_INFO:
        switch (r) {
        case 0:
            if (v > 999999999) {
                return 0;
            }
            W(t, 0x5ec7c) = v;
            break;
        case 1:
            if (v > 127) {
                return 0;
            }
            B(t, 0x683c6) = v;
            break;
        case 2:
            if (v < 0x9000 || v > 0x9010 || (v & 3)) {
                return 0;
            }
            H(t, 0x683c2) = v;
            break;
        case 3:
            if (v > 2 || scene() != 0) {
                return 0;
            }
            B(field(t), 0x51a3) = v;
            break;
        case 4:
            if (v > 2 || scene() != 0) {
                return 0;
            }
            B(t, 0x5eae0) = v;
            break;
        case 5:
            if (v > 4 || scene() != 0) {
                return 0;
            }
            B(t, 0x5eb00) = v;
            break;
        case 6:
            if (v > 255) {
                return 0;
            }
            B(t, 0x735cb) = v;
            break;
        }
        break;
    case TOWN_RESIDENT:
        p = town_animal(t);
        if (!p || !valid_item(v) || r < 2 || r > 5) {
            return 0;
        }
        if (r >= 2 && r <= 4) {
            u8 *b = bank();
            if (!b || v == 0xfff1) {
                return 0;
            }
            u16 ix = FN(TR_getIndexFromItemId__Q25dItem10infoBank_cCFUs, u16 (*)(void *, u16))(b, v);
            u8 *q = ix < 0xb15 ? FN(TR_getBITM__Q25dItem10infoBank_cCFUs, u8 * (*)(void *, u16))(b, ix) : 0;
            if (!is_item(q) || B(q, 0x166) != (r == 2 ? 4 : r == 3 ? 1 : 2)) {
                return 0;
            }
        }
        H(p, ((u16[]){0, 0, 0x2ffa, 0x3004, 0x3006, 0x3008})[r]) = v;
        FN(TR_updateChecksum__13dAnimalSave_cFv, void (*)(void *))(t + 0x21b20);
        break;
    case SHOP_SLOT:
        if (!valid_item(v)) {
            return 0;
        }
        H(stock(t, shop_slot), 0) = v;
        break;
    case SHOP_TURNIPS:
        if (v > 999999999) {
            return 0;
        }
        FN(TR_set__12dSaveMoney_cFi, void (*)(void *, int))(t + 0x63200 + (turnip_page * 7 + r) * 4, v);
        break;
    default:
        return 0;
    }
    return 1;
}
