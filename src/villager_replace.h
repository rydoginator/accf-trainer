/* Replace a resident in its existing save slot, never its house building slot.
 * dNpcSetup::getList supplies the native template table. dAnimal_c::init
 * initializes identity, memories, default clothing, furniture and wishes.
 * The next native NPC resource load supplies the per-animal setup/texture. */
#include "villager_bindings.h"
#include "villager_policy.h"

static int replace_count, replace_page, replace_id = -1;
static u16 replace_ids[VR_NPC_COUNT];
static s16 replace_scores[VR_NPC_COUNT];
static char replace_names[VR_NPC_COUNT][9];
static u32 replace_roster_count;
static char replace_query[34];
static u8 replace_old_identity[VR_ID_SIZE];
static int trainer_dialogue_visible(void);
static void extra_error(const char *s);

/* Optional service checks must not prevent the rest of the Trainer loading.
 * Same relocation normalization as the guarded Trainer startup. A second
 * digest includes actual structure-member operands. */
static u32 vr_normalize(u32 word) {
    u32 op = word >> 26, base = (word >> 16) & 31;
    if (op == 18) return word & 0xfc000003;
    if (op == 16) return word & 0xffff0003;
    if (op == 15 && base == 0 && (u16)word >= 0x8000 && (u16)word <= 0x9400)
        return word & 0xffff0000;
    if (op == 14 || op == 24 || op == 25 || (op >= 32 && op <= 55 && base != 0 && base != 1))
        return word & 0xffff0000;
    return word;
}
static int vr_check_table(const u32 (*checks)[4], unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        const u32 *c = checks[i];
        if (!c[2] || !ptr((void *)c[0], c[1] * 4)) return 0;
        const volatile u32 *code = (const volatile u32 *)c[0];
        u32 h = 2166136261u, members = h;
        /* Verify the relocated pack global, not a region-specific low half. */
        if (c[0] == VR_NATIVE_LIST) {
            u32 pack = ((code[0] & 0xffffu) << 16) + (s16)(code[1] & 0xffffu);
            if (pack != VR_NATIVE_PACK) return 0;
        }
        for (u32 j = 0; j < c[1]; j++) {
            u32 w = code[j], op = w >> 26, base = (w >> 16) & 31;
            h = (h ^ vr_normalize(w)) * 16777619u;
            if (op >= 32 && op <= 55 && base != 0 && base != 1 && base != 2 && base != 13)
                members = (members ^ ((c[0] == VR_NATIVE_LIST && j == 1) ? w & 0xffff0000u : w)) * 16777619u;
        }
        if (h != c[2] || members != c[3]) return 0;
    }
    return 1;
}
static int vr_native_ready(void) {
    return vr_check_table(vr_native_checks, sizeof(vr_native_checks) / sizeof(*vr_native_checks));
}
static int vr_actions_ready(void) {
    return vr_native_ready() && vr_check_table(vr_action_checks, sizeof(vr_action_checks) / sizeof(*vr_action_checks));
}
static int vr_valid_template(u8 *p) {
    return vr_valid_template_fields(H(p, 0), B(p, 0x196));
}
static u8 *vr_list(u32 *count) {
    *count = 0;
    if (!ptr((void *)VR_NATIVE_PACK, 4)) return 0;
    u8 *pack = (u8 *)W((void *)VR_NATIVE_PACK, 0);
    if (!ptr(pack, 0x20)) return 0;
    u32 n = W(pack, 0);
    /* Detect the loaded pack, not a mod filename or hardcoded count. Deluxe
     * provides 454 templates and IDs are sparse. Reject corrupt packs. */
    if (!n || n > VR_NPC_COUNT || !ptr(pack, 0x20 + n * VR_TEMPLATE_SIZE)) return 0;
    u8 *list = FN(VR_NATIVE_LIST, u8 *(*)(u32 *))(count);
    if (*count != n || list != pack + 0x20) return 0;
    volatile u8 seen[VR_NPC_COUNT];
    for (u32 i = 0; i < VR_NPC_COUNT; i++) seen[i] = 0;
    for (u32 i = 0; i < n; i++) {
        u8 *p = list + i * VR_TEMPLATE_SIZE;
        if (!vr_accept_template(seen, H(p, 0), B(p, 0x196))) return 0;
    }
    return list;
}
static int vr_ascii_name(char *out, const u16 *name) {
    int i = 0, supported = 1;
    if (!name) { out[0] = 0; return 0; }
    for (; i < 8 && name[i]; i++) {
        u16 c = name[i];
        if (c >= 0xff01 && c <= 0xff5e) c -= 0xfee0;
        if (c < 32 || c >= 127) supported = 0;
        out[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    out[i] = 0;
    return i && supported;
}
static void vr_name(char *out, u8 *p, u8 *town) {
    /* Construct only the native identity, not a resident (init changes RNG).
     * getName handles regional name selection, including the Korean override. */
    u8 identity[VR_ID_SIZE] __attribute__((aligned(4)));
    for (u32 i = 0; i < VR_ID_SIZE; i++) ((volatile u8 *)identity)[i] = 0;
    memcpy(identity, town + TR_TOWN_ID, 0x16);
    memcpy(identity + 0x16, town + TR_TOWN_ID, 0x16);
    memcpy(identity + 0x2c, p + 0x22, 0x90);
    H(identity, 0xbc) = H(p, 0);
    B(identity, 0xbe) = B(p, 0x196) >> 4;
    const u16 *(*native_name)(void *, int) = FN(TR_getName__16dAnmPersonalID_cFi, const u16 *(*)(void *,int));
    int lang = FN(TR_getLanguage__Fv, int (*)(void))();
    /* The Trainer font is ASCII. Use the engine's English name when the
     * current-language name cannot be rendered; hex ID search always works. */
    if (!vr_ascii_name(out, native_name(identity, lang)))
        vr_ascii_name(out, native_name(identity, 1));
}
static u8 *vr_template(int id) {
    u32 n;
    u8 *p = vr_list(&n), *found = 0;
    if (!p) return 0;
    for (u32 i = 0; i < n; i++, p += VR_TEMPLATE_SIZE) {
        if (vr_valid_template(p) && H(p, 0) == id) {
            if (found) return 0; /* refuse ambiguous pack entries */
            found = p;
        }
    }
    return found;
}
static int vr_resident_present(u8 *t, int id) {
    u16 residents[VR_SLOTS];
    for (int i = 0; i < VR_SLOTS; i++) {
        u8 *p = animal_at(t, i);
        residents[i] = p ? H(p, VR_NPC_OFFSET) : 0xffff;
    }
    return vr_contains_id(residents, id);
}
static int vr_same_identity(const u8 *a, const u8 *b) {
    for (int i = 0; i < VR_ID_SIZE; i++) if (a[i] != b[i]) return 0;
    return 1;
}
static void vr_search(const char *q) {
    replace_count = replace_page = 0;
    memcpy(replace_query, q, sizeof(replace_query));
    u8 *t = town_data();
    if (!t || !vr_native_ready()) { extra_error("VILLAGER NATIVE SIGNATURE MISMATCH"); return; }
    u32 n;
    u8 *p = vr_list(&n);
    if (!p) { extra_error("VILLAGER TEMPLATE PACK NOT READY"); return; }
    replace_roster_count = n;
    u32 exact = 0;
    int numeric = item_hex_query(q, &exact);
    volatile u8 seen[VR_NPC_COUNT];
    for (int k = 0; k < VR_NPC_COUNT; k++) seen[k] = 0;
    for (u32 i = 0; i < n; i++, p += VR_TEMPLATE_SIZE) {
        if (!vr_valid_template(p)) { replace_count = 0; extra_error("INVALID VILLAGER TEMPLATE"); return; }
        int id = H(p, 0);
        if (seen[id]++) { replace_count = 0; extra_error("DUPLICATE TEMPLATE ID"); return; }
        vr_name(replace_names[id], p, t);
        if (!replace_names[id][0]) {
            replace_names[id][0] = '?'; replace_names[id][1] = 0;
        }
        int score = !*q ? 0 : numeric && exact == (u32)id ? 2000 :
                    explicit_hex(q) ? -1 : rank(q, replace_names[id]);
        if (score < 0) continue;
        vr_rank_insert(replace_ids, replace_scores, &replace_count, id, score);
    }
    set_screen(TOWN_REPLACE_LIST);
}
static void vr_open(void) {
    static const char empty[34] = {0};
    u8 *t = town_data();
    u8 *p = t ? town_animal(t) : 0;
    if (!t || villager_slot < 0 || villager_slot >= VR_SLOTS) { extra_error("INVALID VILLAGER SLOT"); return; }
    (void)p;
    memcpy(replace_old_identity, t + VR_TOWN_ANIMALS + villager_slot * VR_RECORD_SIZE + VR_ID_OFFSET, VR_ID_SIZE);
    replace_id = -1;
    vr_search(empty);
}
static const char *vr_context(u8 *t, u8 *p) {
    (void)p;
    if (!vr_native_ready()) return "VILLAGER NATIVE SIGNATURE MISMATCH";
    if (!t || villager_slot < 0 || villager_slot >= VR_SLOTS) return "INVALID VILLAGER SLOT";
    u8 *raw = t + VR_TOWN_ANIMALS + villager_slot * VR_RECORD_SIZE;
    if (!vr_same_identity(raw + VR_ID_OFFSET, replace_old_identity)) return "VILLAGER CHANGED - SELECT AGAIN";
    if (saving() || loading()) return "WAIT FOR GAME TO FINISH";
    return 0;
}
/* Native resident place is a scheduler result, not the position of an actor.
 * Change the saved plan and result; never dereference an unloaded actor. */
/* The SDK first/next wrappers have identical normalized bodies. Verify
 * the actual relative branch destination as well, so they cannot alias. */
static int vr_extra_branches_ready(int sd) {
    for (unsigned i=0;i<sizeof(vr_extra_branch_checks)/sizeof(*vr_extra_branch_checks);i++) {
        const u32 *row=vr_extra_branch_checks[i];
        if (row[2] != (u32)sd) continue;
        if (!ptr((void *)row[0],4)) return 0;
        u32 w=W((void *)row[0],0);
        if ((w>>26)!=18 || (w&2)) return 0;
        u32 d=w&0x03fffffcu;
        if (d&0x02000000u) d|=0xfc000000u;
        if (row[0]+d!=row[1]) return 0;
    }
    return 1;
}
static int vr_properties_ready(void) {
    return vr_extra_branches_ready(0) && vr_check_table(vr_properties_checks, sizeof(vr_properties_checks)/sizeof(*vr_properties_checks));
}
static int vr_is_sick(u8 *t) {
    if (!vr_properties_ready()) return -1;
    return FN(VR_NATIVE_SICK_IDX,int (*)(void *))(t+VR_TOWN_ANIMALS)==villager_slot;
}
static const char *vr_set_place(u8 *t, u8 *p, int place) {
    if (!p || !vr_properties_ready() || !vr_native_ready()) return "VILLAGER PROPERTY SIGNATURE MISMATCH";
    if (place != 0 && place != 1 && place != 4) return "INVALID PLACE";
    if (place != 1 && vr_is_sick(t)>0) return "CURE SICKNESS BEFORE CHANGING PLACE";
    if (place != 4) B(p,0x3033)=place;
    B(p,0x3034)=place;
    FN(VR_NATIVE_CLEAR_PLACE_TIME,void (*)(void *))(p);
    if (place==0) FN(VR_NATIVE_OUTDOOR,int (*)(void *,u32))(t+VR_TOWN_ANIMALS,villager_slot);
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(t+VR_TOWN_ANIMALS);
    return 0;
}
static const char *vr_toggle_sick(u8 *t, u8 *p) {
    if (!p || !vr_properties_ready() || !vr_native_ready()) return "VILLAGER PROPERTY SIGNATURE MISMATCH";
    u8 *block=t+VR_TOWN_ANIMALS, *quest=p+0x2be6, *sick=block+0x1e284;
    int idx=FN(VR_NATIVE_SICK_IDX,int (*)(void *))(block);
    if (idx==villager_slot) {
        FN(VR_NATIVE_QUEST_CLEAR,void (*)(void *))(quest);
        if ((signed char)B(sick,0x42)==villager_slot) FN(VR_NATIVE_SICK_CLEAR,void (*)(void *))(sick);
    } else {
        /* Native town illness is singular. Do not steal another resident's
         * request or replace an unrelated quest to manufacture illness. */
        if (idx>=0) return "ANOTHER VILLAGER IS ALREADY SICK";
        if (B(quest,0x0a)!=21 || FN(VR_NATIVE_MOVING,int (*)(void *))(p) ||
            FN(VR_NATIVE_QUEST,int (*)(void *,void *,int,int))(block,p+VR_ID_OFFSET,2,1)!=21)
            return "VILLAGER HAS AN ACTIVE QUEST OR MOVE";
        void *now=FN(TR_getCurrent__7dTime_cFv,void *(*)(void))();
        if (!now) return "GAME CLOCK NOT READY";
        /* dQuestSick::getMedicine uses a hidden result pointer (r3), as
         * verified by its native tail call to dItem::Item(int). */
        u16 medicine __attribute__((aligned(4)))=0;
        FN(VR_NATIVE_MEDICINE,void (*)(u16 *))(&medicine);
        FN(VR_NATIVE_QUEST_START,int (*)(void *,int,const void *,const u16 *,void *,u8,u8))
            (quest,5,0,&medicine,now,5,0);
        if (B(quest,0x0a)!=5) return "NATIVE ILLNESS INIT FAILED";
        FN(VR_NATIVE_SICK_START,void (*)(void *,int))(sick,villager_slot);
        B(quest,0x7e)=1;
        B(p,0x3033)=B(p,0x3034)=1;
        FN(VR_NATIVE_CLEAR_PLACE_TIME,void (*)(void *))(p);
    }
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(block);
    return 0;
}
/* The native lost-key request is town-wide (dAnimalBlock::tryStartLostItem).
 * Start it for the selected slot instead of selecting a random resident.
 * The regular NPC scheduler, talk and fishing systems consume this request. */
static int vr_lock_ready(void) {
    return vr_properties_ready() && vr_native_ready() &&
        vr_check_table(vr_lock_checks, sizeof(vr_lock_checks)/sizeof(*vr_lock_checks));
}
static int vr_is_locked_out(u8 *p) {
    return vr_locked_out(B(p,0x2bf0), B(p,0x2bf1));
}
static const char *vr_toggle_lock(u8 *t, u8 *p) {
    if (!p || !vr_lock_ready()) return "LOST KEY SIGNATURE MISMATCH";
    if (trainer_dialogue_visible() || saving() || loading()) return "WAIT FOR GAME TO FINISH";
    u8 *block=t+VR_TOWN_ANIMALS, *quest=p+0x2be6, *lost=block+0x1e2ca;
    int idx=FN(VR_NATIVE_LOCK_IDX,int (*)(void *))(block);
    void *now=FN(TR_getCurrent__7dTime_cFv,void *(*)(void))();
    if (!now) return "GAME CLOCK NOT READY";
    if (vr_is_locked_out(p)) {
        if (idx!=villager_slot) return "LOST KEY RECORD CONFLICT";
        /* Same town cooldown update and native clear used by completed requests. */
        FN(VR_NATIVE_LOCK_TIME,void (*)(void *,const void *))(lost,now);
        FN(VR_NATIVE_QUEST_CLEAR,void (*)(void *))(quest);
    } else {
        if (idx>=0) return "LOST KEY QUEST ALREADY ACTIVE";
        if (B(quest,0x0a)!=21 || FN(VR_NATIVE_MOVING,int (*)(void *))(p) ||
            FN(VR_NATIVE_QUEST,int (*)(void *,void *,int,int))(block,p+VR_ID_OFFSET,2,1)!=21)
            return "VILLAGER HAS AN ACTIVE QUEST OR MOVE";
        /* Hidden Item result pointer r3, dLostQuest this in r4. */
        u16 key __attribute__((aligned(4)))=0;
        FN(VR_NATIVE_LOCK_KEY,void (*)(u16 *,void *))(&key,lost);
        FN(VR_NATIVE_QUEST_START,int (*)(void *,int,const void *,const u16 *,void *,u8,u8))
            (quest,6,0,&key,now,4,0); /* native 12-hour deadline */
        if (!vr_is_locked_out(p)) return "NATIVE LOST KEY INIT FAILED";
        FN(VR_NATIVE_LOCK_SET,void (*)(void *,const void *,int,const u16 *))(lost,now,villager_slot,&key);
        B(p,0x3033)=B(p,0x3034)=0;
        FN(VR_NATIVE_CLEAR_PLACE_TIME,void (*)(void *))(p);
        FN(VR_NATIVE_OUTDOOR,int (*)(void *,u32))(block,villager_slot);
    }
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(block);
    return 0;
}
/* Illness is split between the resident's request and one town-level
 * sickness record. Reconcile it when replacing/deleting/restoring a slot. */
static int vr_record_sick(u8 *p) { return p && B(p,0x2bf0)==5; }
static const char *vr_sick_transfer_check(u8 *t, u8 *old, u8 *draft) {
    u8 *block=t+VR_TOWN_ANIMALS;
    if (!vr_record_sick(old) && !vr_record_sick(draft) && (signed char)B(block,0x1e2c6)!=villager_slot) return 0;
    if (!vr_properties_ready()) return "ILLNESS SIGNATURE MISMATCH";
    int idx=FN(VR_NATIVE_SICK_IDX,int (*)(void *))(block);
    if (vr_record_sick(draft) && idx>=0 && idx!=villager_slot) return "ANOTHER VILLAGER IS ALREADY SICK";
    return 0;
}
static void vr_sick_transfer_commit(u8 *t, int restoring_sick) {
    u8 *sick=t+VR_TOWN_ANIMALS+0x1e284;
    if ((signed char)B(sick,0x42)==villager_slot) FN(VR_NATIVE_SICK_CLEAR,void (*)(void *))(sick);
    if (restoring_sick) FN(VR_NATIVE_SICK_START,void (*)(void *,int))(sick,villager_slot);
}
static int vr_edit_ready(void) {
    return vr_check_table(vr_edit_checks, sizeof(vr_edit_checks)/sizeof(*vr_edit_checks));
}
static int vr_house_pos(u8 *t, int *x, int *z);
/* Existing houses are always retained. For an empty slot use the native
 * reserve-site planner if the preferred backup coordinate cannot be used. */
static const char *vr_ensure_house(u8 *t, int x, int z) {
    int hx,hz;
    if (!vr_actions_ready() || !vr_edit_ready()) return "HOUSE SIGNATURE MISMATCH";
    if (vr_house_pos(t,&hx,&hz)) return 0;
    if (scene()!=0) return "GO OUTSIDE TO PLACE NEW HOUSE";
    u16 house=0xd009+villager_slot;
    if (x>0 && x<112 && z>0 && z<112 &&
        FN(VR_NATIVE_EDIT_SITE,int (*)(void *,int,int))(t+VR_BUILDING_LIST,x,z) &&
        FN(VR_NATIVE_SET_HOUSE_POS,int (*)(void *,int,int,const u16 *))(t+VR_BUILDING_LIST,x,z,&house)) return 0;
    if (FN(VR_NATIVE_EDIT_HOUSE,int (*)(void *,u32))(t+VR_BUILDING_LIST,villager_slot)) return 0;
    return "NO FREE NATIVE HOUSE SITE";
}
static int vr_origin_conflicts(u8 *t, u8 *draft) {
    for (int i=0;i<VR_SLOTS;i++) {
        u8 *other=animal_at(t,i);
        if (i!=villager_slot && other && vr_identity_equal(other+VR_ID_OFFSET,draft+VR_ID_OFFSET)) return 1;
    }
    return 0;
}
static void vr_unique_identity(u8 *t,u8 *draft) {
    if (!vr_origin_conflicts(t,draft)) return;
    /* Native ID equality has no per-slot discriminator. Assign a distinct
     * origin number to a clone, rather than aliasing quests and mood entries. */
    for (unsigned serial=1;serial<0x7fff;serial++) {
        vr_clone_origin(draft+VR_ID_OFFSET,serial);
        if (!vr_origin_conflicts(t,draft)) return;
    }
}
static const char *vr_preflight(u8 *t, u8 *p, int id) {
    const char *error = vr_context(t, p);
    if (error) return error;
    if (id < 0 || id >= VR_NPC_COUNT) return "INVALID VILLAGER ID";
    if (!vr_actions_ready() || !vr_edit_ready()) return "VILLAGER EDIT SIGNATURE MISMATCH";
    return 0;
}
static const char *vr_replace(u8 *t, int id) {
    u8 *p = t ? town_animal(t) : 0;
    const char *error = vr_preflight(t, p, id);
    if (error) return error;
    u8 *tmpl = vr_template(id);
    if (!tmpl) return "NATIVE VILLAGER TEMPLATE UNAVAILABLE";
    void *heap = session_heap;
    if (!heap || FN(TR_MEMGetAllocatableSizeForExpHeapEx, u32 (*)(void *, int))(heap, 32) < VR_RECORD_SIZE)
        return "NOT ENOUGH GAME HEAP FOR REPLACEMENT";
    u8 *draft = FN(TR_MEMAllocFromExpHeapEx, u8 *(*)(void *,u32,int))(heap, VR_RECORD_SIZE, 32);
    if (!draft) return "VILLAGER ALLOCATION FAILED";
    /* init() calls native clear() first; it does not depend on prior contents.
     * JoinType 1 is a newly moved-in resident. Set home/day place as in
     * moveInNewAnimal, without the moving-in/boxed-furniture flag. */
    FN(VR_NATIVE_INIT, void (*)(void *,u16,u8,const void *,const void *))(draft, id, 1, t + TR_TOWN_ID, tmpl);
    B(draft, 0x3033) = 1;
    B(draft, 0x3034) = 1;
    int ok = FN(TR_isValid__16dAnmPersonalID_cCFv, int (*)(void *))(draft + VR_ID_OFFSET) &&
             H(draft, VR_NPC_OFFSET) == id && !B(draft, 0x3035) &&
             !FN(VR_NATIVE_MOVING, int (*)(void *))(draft);
    if (ok) {
        const char *sick_error=vr_sick_transfer_check(t,p,draft);
        if (sick_error) {
            FN(TR_MEMFreeToExpHeap, void (*)(void *,void *))(heap,draft);
            return sick_error;
        }
        const char *house_error=vr_ensure_house(t,0,0);
        if (house_error) { FN(TR_MEMFreeToExpHeap, void (*)(void *,void *))(heap,draft); return house_error; }
        vr_unique_identity(t,draft);
        vr_sick_transfer_commit(t,0);
        FN(VR_NATIVE_UMBRELLA, int (*)(void *))(draft);
        /* Only the villager's record is replaced. Native building list and
         * field placement are untouched, including their checksums. */
        memcpy(t + VR_TOWN_ANIMALS + villager_slot * VR_RECORD_SIZE, draft, VR_RECORD_SIZE);
        u8 *block = t + VR_TOWN_ANIMALS;
        FN(VR_NATIVE_APPEARED, void (*)(void *,u16))(block, id);
        FN(VR_NATIVE_REMOVE_MOVED, void (*)(void *,u16))(block, id);
        FN(VR_NATIVE_OUTDOOR, int (*)(void *,u32))(block, villager_slot);
        FN(VR_NATIVE_CHECKSUM, void (*)(void *))(block);
    }
    FN(TR_MEMFreeToExpHeap, void (*)(void *,void *))(heap, draft);
    return ok ? 0 : "NATIVE VILLAGER INITIALIZATION FAILED";
}

/* Separate, versioned SD backup. Header retains source town and slot,
 * but the restore picker permits any destination resident slot in that town. The native record is self-contained; no actor pointers or
 * heap pointers are stored. No direct writes to the game's NAND save. */
static u8 vr_backup_file[VR_BACKUP_SIZE] __attribute__((aligned(32)));
static int vr_action;
static void vr_capture_slot(u8 *t) {
    memcpy(replace_old_identity, t + VR_TOWN_ANIMALS + villager_slot * VR_RECORD_SIZE + VR_ID_OFFSET, VR_ID_SIZE);
}
/* Actual FAT directory enumeration, not a slot-number index. The SDK's
 * PF_DTA includes the OEM and wide name buffers (0x870 bytes). */
static u8 vr_sd_dta[0x870] __attribute__((aligned(32)));
static char vr_files[VR_FILE_LIMIT][VR_FILE_NAME];
static int vr_file_count, vr_file_page, vr_file_selected = -1;
static int vr_sd_ready(void) {
    u32 idle = SN(isIdle__11dScreenshotFv);
    return idle && FN(idle, int (*)(void))() && vr_extra_branches_ready(1) &&
        vr_check_table(vr_sd_directory_checks, sizeof(vr_sd_directory_checks)/sizeof(*vr_sd_directory_checks));
}
static void vr_path(char *path, char drive, const char *name) {
    path[0] = drive; path[1] = ':'; path[2] = '\\';
    unsigned i = 0;
    while (name[i] && i < VR_FILE_NAME-1) { path[i+3] = name[i]; i++; }
    path[i+3] = 0;
}
static int vr_sd_find(char *path) {
    for (unsigned i=0;i<sizeof(vr_sd_dta);i++) ((volatile u8 *)vr_sd_dta)[i]=0;
    return FN(VR_NATIVE_SD_FIRST, int (*)(const char *,u32,void *))(path, 0x7f, vr_sd_dta);
}
static int vr_sd_errno(void) { return FN(VR_NATIVE_SD_ERR, int (*)(void))(); }
static const char *vr_scan_files(void) {
    vr_file_count = vr_file_page = 0; vr_file_selected = -1;
    if (!vr_sd_ready()) return "SD DIRECTORY SERVICE NOT READY";
    int drive = settings_sd_mount();
    if (drive < 0) return "SD CARD NOT READY";
    char path[VR_FILE_NAME+3]; vr_path(path, drive, "*.*");
    int result = vr_sd_find(path), overflow = 0;
    while (!result) {
        if (!(B(vr_sd_dta,0x22c) & 0x18) && W(vr_sd_dta,0x228)==VR_BACKUP_SIZE) {
            const char *name = (const char *)vr_sd_dta+0x23a;
            if (!vr_filename_valid(name)) name=(const char *)vr_sd_dta+0x22d;
            if (vr_filename_valid(name)) {
                if (vr_file_count == VR_FILE_LIMIT) { overflow=1; break; }
                int n=0; while(name[n]) { vr_files[vr_file_count][n]=name[n]; n++; }
                vr_files[vr_file_count++][n]=0;
            }
        }
        result=FN(VR_NATIVE_SD_NEXT,int (*)(void *))(vr_sd_dta);
    }
    int err = overflow ? 0 : vr_sd_errno();
    int ok=settings_sd_unmount((char)drive);
    if (!ok || (!overflow && err != 2)) { vr_file_count=0; return "SD DIRECTORY READ FAILED"; }
    if (overflow) { vr_file_count=0; return "TOO MANY BACKUPS - LIMIT 512"; }
    return 0;
}
static void vr_open_restore(u8 *t) {
    vr_capture_slot(t);
    const char *error=vr_scan_files();
    if (error) { extra_error(error); return; }
    set_screen(TOWN_RESTORE_LIST);
}
static int vr_sd_backup_new(u8 *p) {
    if (!vr_sd_ready()) return 0;
    char name[9], filename[VR_FILE_NAME], path[VR_FILE_NAME+3];
    const u16 *(*native_name)(void *,int)=FN(TR_getName__16dAnmPersonalID_cFi,const u16 *(*)(void *,int));
    int lang=FN(TR_getLanguage__Fv,int (*)(void))();
    if (!vr_ascii_name(name,native_name(p+VR_ID_OFFSET,lang))) vr_ascii_name(name,native_name(p+VR_ID_OFFSET,1));
    int drive=settings_sd_mount();
    if (drive<0) return 0;
    int ok=0;
    u32 expected=W(vr_backup_file,0x3c);
    for(unsigned i=1;i<10000;i++) {
        vr_make_filename(filename,name,H(p,VR_NPC_OFFSET),i);
        vr_path(path,drive,filename);
        if (!vr_sd_find(path)) continue;
        if (vr_sd_errno()!=2) break; /* Only create on confirmed not-found. */
        ok=settings_sd_mounted_file(1,path,vr_backup_file,sizeof(vr_backup_file))==1 &&
           settings_sd_mounted_file(0,path,vr_backup_file,sizeof(vr_backup_file))==1 &&
           W(vr_backup_file,0x3c)==expected && expected==vr_backup_checksum(vr_backup_file);
        break;
    }
    return settings_sd_unmount((char)drive) && ok;
}
static int vr_house_pos(u8 *t, int *x, int *z) {
    return FN(VR_NATIVE_HOUSE_POS, int (*)(void *,int *,int *,u32))(t + VR_BUILDING_LIST, x, z, villager_slot);
}
static const char *vr_backup(u8 *t, u8 *p) {
    const char *error = vr_context(t, p);
    if (error) return error;
    if (!p) return "VILLAGER SLOT EMPTY";
    if (!vr_actions_ready()) return "VILLAGER ACTION SIGNATURE MISMATCH";
    int x, z;
    if (!vr_house_pos(t, &x, &z)) return "VILLAGER HOUSE HAS NO SAVED LOCATION";
    u16 id = H(p, VR_NPC_OFFSET);
    u8 *tmpl = vr_template(id);
    if (!tmpl) return "NATIVE VILLAGER TEMPLATE UNAVAILABLE";
    for (u32 i = 0; i < VR_BACKUP_HEADER; i++) ((volatile u8 *)vr_backup_file)[i] = 0;
    W(vr_backup_file, 0) = 0x41564231u; /* AVB1 */
    W(vr_backup_file, 4) = VR_BACKUP_SIZE;
    W(vr_backup_file, 8) = villager_slot;
    W(vr_backup_file, 12) = x;
    W(vr_backup_file, 16) = z;
    W(vr_backup_file, 20) = vr_hash_bytes(tmpl, VR_TEMPLATE_SIZE, 2166136261u);
    memcpy(vr_backup_file + 24, t + TR_TOWN_ID, 0x15);
    memcpy(vr_backup_file + VR_BACKUP_HEADER, p, VR_RECORD_SIZE);
    W(vr_backup_file, 0x3c) = vr_backup_checksum(vr_backup_file);
    if (!vr_sd_backup_new(p)) return "SD BACKUP FAILED - CHECK SD CARD";
    return 0;
}
static const char *vr_delete(u8 *t, u8 *p) {
    const char *error = vr_context(t, p);
    if (error) return error;
    if (!p) return "VILLAGER SLOT EMPTY";
    if (!vr_actions_ready()) return "VILLAGER ACTION SIGNATURE MISMATCH";
    error=vr_sick_transfer_check(t,p,0);
    if (error) return error;
    if (!FN(VR_NATIVE_REMOVE_HOUSE, int (*)(void *,u32))(t + VR_BUILDING_LIST, villager_slot))
        return "NATIVE HOUSE REMOVAL FAILED";
    u8 *block = t + VR_TOWN_ANIMALS;
    vr_sick_transfer_commit(t,0);
    FN(VR_NATIVE_PUSH_MOVED, void (*)(void *,u16))(block, H(p, VR_NPC_OFFSET));
    FN(VR_NATIVE_CLEAR, void (*)(void *))(p);
    /* The last move-in marker is a slot reference; never leave it pointing
     * to a vacant slot after deletion. It is not an active move-in flag. */
    if ((signed char)B(block, 0x1e490) == villager_slot) B(block, 0x1e490) = 0xff;
    FN(VR_NATIVE_COMPACT, void (*)(void *))(block);
    FN(VR_NATIVE_CHECKSUM, void (*)(void *))(block);
    return 0;
}
static const char *vr_restore(u8 *t, u8 *p) {
    const char *error = vr_context(t, p);
    if (error) return error;
    if (!vr_actions_ready()) return "VILLAGER ACTION SIGNATURE MISMATCH";
    if (vr_file_selected < 0 || vr_file_selected >= vr_file_count || !vr_sd_ready()) return "SELECT A VALID BACKUP FILE";
    char path[VR_FILE_NAME+3]; vr_path(path,'A',vr_files[vr_file_selected]);
    if (settings_sd_file(0, path, vr_backup_file, sizeof(vr_backup_file)) != 1) return "BACKUP FILE NOT READABLE";
    if (!vr_backup_valid_any_slot(vr_backup_file, sizeof(vr_backup_file)))
        return "INVALID OR CORRUPT VILLAGER BACKUP";
    u8 *draft = vr_backup_file + VR_BACKUP_HEADER;
    u16 id = H(draft, VR_NPC_OFFSET);
    if (!FN(TR_isValid__16dAnmPersonalID_cCFv, int (*)(void *))(draft + VR_ID_OFFSET))
        return "INVALID BACKUP VILLAGER IDENTITY";
    u8 *tmpl = vr_template(id);
    if (!tmpl || !vr_valid_template_fields(id,B(draft,VR_ID_OFFSET+0xbe)<<4))
        return "BACKUP VILLAGER NOT IN CURRENT TEMPLATE PACK";
    /* AVB1 size/checksum and a valid local ID remain required. The template
     * hash is informational; different regional/mod defaults are allowed. */
    error=vr_sick_transfer_check(t,p,draft);
    if (error) return error;
    int x = (int)W(vr_backup_file, 12), z = (int)W(vr_backup_file, 16);
    /* Cross-town coordinates may point to incompatible terrain. Use the
     * current town's native house-site planner instead. */
    int same_town=1;
    for (int i=0;i<0x15;i++) if (B(vr_backup_file,24+i)!=B(t,TR_TOWN_ID+i)) same_town=0;
    error=vr_ensure_house(t,same_town?x:0,same_town?z:0);
    if (error) return error;
    /* All failure checks precede the commit. Native save updates its CRC. */
    u8 *block = t + VR_TOWN_ANIMALS;
    vr_sick_transfer_commit(t,vr_record_sick(draft));
    u8 *resident = block + villager_slot * VR_RECORD_SIZE;
    memcpy(resident, draft, VR_RECORD_SIZE);
    /* Native dAnimalBlock_c::moveInAnimal updates mID.mLand to the
     * destination, preserving mLand2 (origin) and the resident's history. */
    vr_rebind_current_town(resident, t + TR_TOWN_ID);
    vr_unique_identity(t,resident);
    FN(VR_NATIVE_APPEARED, void (*)(void *,u16))(block, id);
    FN(VR_NATIVE_REMOVE_MOVED, void (*)(void *,u16))(block, id);
    FN(VR_NATIVE_OUTDOOR, int (*)(void *,u32))(block, villager_slot);
    FN(VR_NATIVE_CHECKSUM, void (*)(void *))(block);
    return 0;
}
