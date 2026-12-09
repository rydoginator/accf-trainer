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
static int vr_native_ready(void) {
    for (unsigned i = 0; i < sizeof(vr_native_checks) / sizeof(*vr_native_checks); i++) {
        const u32 *c = vr_native_checks[i];
        if (!c[2] || !ptr((void *)c[0], c[1] * 4)) return 0;
        const volatile u32 *code = (const volatile u32 *)c[0];
        u32 h = 2166136261u, members = h;
        /* Verify the relocated pack global, not a region-specific low half. */
        if (c[0] == VR_NATIVE_LIST) {
            u32 pack = ((code[0] & 0xffffu) << 16) + (s16)(code[1] & 0xffffu);
            if (pack != VR_NATIVE_PACK || (u16)code[1] != (u16)code[2]) return 0;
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
static u8 *vr_list(u32 *count) {
    *count = 0;
    if (!ptr((void *)VR_NATIVE_PACK, 4) ||
        !ptr((void *)W((void *)VR_NATIVE_PACK, 0), 0x20 + VR_NPC_COUNT * VR_TEMPLATE_SIZE)) return 0;
    u8 *list = FN(VR_NATIVE_LIST, u8 *(*)(u32 *))(count);
    return *count == VR_NPC_COUNT && ptr(list, *count * VR_TEMPLATE_SIZE) ? list : 0;
}
static int vr_valid_template(u8 *p) {
    /* Only valid resident IDs with one of the six native personality values. */
    return vr_valid_template_fields(H(p, 0), B(p, 0x196));
}
static void vr_name(char *out, u8 *p) {
    /* Slot 1 is North American English in dAnimalTemplate_c::mNames.
     * Keep the existing Trainer's ASCII font and support numeric ID search. */
    int i = 0;
    for (; i < 8; i++) {
        u16 c = H(p, 0x22 + 0x12 + 2*i);
        if (!c) break;
        if (c >= 0xff01 && c <= 0xff5e) c -= 0xfee0;
        out[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    out[i] = 0;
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
    u32 exact = 0;
    int numeric = item_hex_query(q, &exact);
    volatile u8 seen[VR_NPC_COUNT];
    for (int k = 0; k < VR_NPC_COUNT; k++) seen[k] = 0;
    for (u32 i = 0; i < n; i++, p += VR_TEMPLATE_SIZE) {
        if (!vr_valid_template(p)) { replace_count = 0; extra_error("INVALID VILLAGER TEMPLATE"); return; }
        int id = H(p, 0);
        if (seen[id]++) { replace_count = 0; extra_error("DUPLICATE TEMPLATE ID"); return; }
        vr_name(replace_names[id], p);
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
    if (!p) { extra_error("VILLAGER SLOT EMPTY"); return; }
    memcpy(replace_old_identity, p + VR_ID_OFFSET, VR_ID_SIZE);
    replace_id = -1;
    vr_search(empty);
}
static const char *vr_preflight(u8 *t, u8 *p, int id) {
    if (!vr_native_ready()) return "VILLAGER NATIVE SIGNATURE MISMATCH";
    if (!t || !p || villager_slot < 0 || villager_slot >= VR_SLOTS ||
        !vr_same_identity(p + VR_ID_OFFSET, replace_old_identity)) return "VILLAGER CHANGED - SELECT AGAIN";
    if (id < 0 || id >= VR_NPC_COUNT || vr_resident_present(t, id)) return "VILLAGER ALREADY LIVES HERE";
    /* Player-house scenes are unloaded from the outdoor NPC scene. Reject
     * any normal, visiting or city NPC actor that might still own a record. */
    if (!vr_safe_scene(scene()) || !warp_safe(active_player()) || trainer_dialogue_visible())
        return "ENTER YOUR HOUSE AND CLOSE DIALOGUE FIRST";
    for (u16 prof = 0x4c; prof <= 0x54; prof++)
        if (FN(TR_searchBaseByProfName__10fManager_cFUsPC7fBase_c, void *(*)(u16,const void *))(prof, 0))
            return "VILLAGER ACTOR LOADED - TRY AN EMPTY ROOM";
    u8 *block = t + VR_TOWN_ANIMALS;
    if (!FN(VR_NATIVE_HOUSE, int (*)(void *,u32))(t + VR_BUILDING_LIST, villager_slot))
        return "VILLAGER HOUSE HAS NO SAVED LOCATION";
    if (FN(VR_NATIVE_MOVING, int (*)(void *))(p) ||
        (signed char)B(block, 0x1e48f) == villager_slot)
        return "VILLAGER MOVING - TRY ANOTHER RESIDENT";
    if ((signed char)B(block, 0x1e2c6) == villager_slot || /* mSick.mAnimalIdx */
        (signed char)B(block, 0x1e452) == villager_slot || /* mHomeStay.mAnimalIdx */
        FN(VR_NATIVE_QUEST, int (*)(void *,void *,int,int))(block, p + VR_ID_OFFSET, 2, 0) != 21 ||
        FN(VR_NATIVE_ERRAND, void *(*)(void *,void *,int,u32))(t + 0x20, p + VR_ID_OFFSET, 2, 0))
        return "VILLAGER HAS AN ACTIVE QUEST OR EVENT";
    for (int i = 0; i < 4; i++) {
        /* Birthday host is slot-based, not identity-based. Do not silently
         * assign an existing birthday commitment to a different villager. */
        u8 *resident = saved_slot(i);
        if (resident && (signed char)B(resident, 0x5604) == villager_slot)
            return "VILLAGER IS A SAVED BIRTHDAY HOST";
    }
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
        FN(VR_NATIVE_UMBRELLA, int (*)(void *))(draft);
        /* Only the villager's record is replaced. Native building list and
         * field placement are untouched, including their checksums. */
        memcpy(p, draft, VR_RECORD_SIZE);
        u8 *block = t + VR_TOWN_ANIMALS;
        FN(VR_NATIVE_APPEARED, void (*)(void *,u16))(block, id);
        FN(VR_NATIVE_REMOVE_MOVED, void (*)(void *,u16))(block, id);
        FN(VR_NATIVE_OUTDOOR, int (*)(void *,u32))(block, villager_slot);
        FN(VR_NATIVE_CHECKSUM, void (*)(void *))(block);
    }
    FN(TR_MEMFreeToExpHeap, void (*)(void *,void *))(heap, draft);
    return ok ? 0 : "NATIVE VILLAGER INITIALIZATION FAILED";
}
