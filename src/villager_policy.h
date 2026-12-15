#ifndef ACCF_VILLAGER_POLICY_H
#define ACCF_VILLAGER_POLICY_H
/* Native dAnimal.hpp, d_animal_id.hpp, d_save_town.hpp, d_save_building.hpp */
enum {
    VR_GATHER_ALL = -1,
    VR_SLOTS = 10,
    VR_VANILLA_COUNT = 0xd2,
    VR_NPC_COUNT = 0x200, /* Deluxe uses sparse IDs through 0x1d1. */
    VR_TEMPLATE_SIZE = 0x198,
    VR_RECORD_SIZE = 0x3040,
    VR_ID_OFFSET = 0x224c,
    VR_ID_SIZE = 0xc0,
    VR_LAND_ID_SIZE = 0x16,
    VR_NPC_OFFSET = VR_ID_OFFSET + 0xbc,
    VR_TOWN_ANIMALS = 0x21b20,
    VR_BUILDING_LIST = 0x5eb04,
    VR_BACKUP_HEADER = 0x40,
    VR_BACKUP_SIZE = VR_BACKUP_HEADER + VR_RECORD_SIZE
};
/* Only the roster command selects all slots. A slot command cannot
 * select another resident or an out-of-range index. */
static inline int vr_gather_matches(int selected_slot, int candidate) {
    return candidate >= 0 && candidate < VR_SLOTS &&
        (selected_slot == VR_GATHER_ALL || selected_slot == candidate);
}
static inline int vr_pointer_reclaim(float dx, float dy) {
    return dx*dx + dy*dy >= 32.f*32.f;
}
static inline int vr_mood_step(int mood, int direction) {
    if (mood < 0 || mood > 3) return direction < 0 ? 3 : 0;
    return (mood + (direction < 0 ? 3 : 1)) % 4;
}
enum { VR_PROPERTY_ROWS = 15, VR_PROPERTY_EMOTION = 5, VR_PROPERTY_MOVING_IN = 6, VR_PROPERTY_LOCKED_OUT = 7,
    VR_PROPERTY_FLEAS = 8, VR_PROPERTY_REQUEST = 9, VR_PROPERTY_HIDE = 10, VR_PROPERTY_APPOINTMENT = 11,
    VR_PROPERTY_DELIVERY = 12, VR_PROPERTY_NICKNAME = 13, VR_PROPERTY_GREETING = 14 };
static inline int vr_appointment_valid(int now_h,int now_m,int h,int m) {
    return h>=6 && h<22 && m>=0 && m<60 && h*60+m>now_h*60+now_m;
}
/* Lost-key request kind 6; state 2 is resolved/expired. */
static inline int vr_locked_out(unsigned kind, unsigned state) {
    return kind == 6 && state != 2;
}
/* Native timer stores a 16-bit frame count; whole minutes fit through 18. */
enum { VR_MOOD_MINUTES_MAX = 18 };
static inline unsigned vr_mood_frames(unsigned minutes) {
    if (minutes < 1) minutes = 1;
    if (minutes > VR_MOOD_MINUTES_MAX) minutes = VR_MOOD_MINUTES_MAX;
    return minutes * 3600;
}
/* The native identity compares both town IDs and NPC ID. Preserve the
 * origin name and region, changing its numeric ID only for true clones. */
static inline int vr_land_equal(const unsigned char *a, const unsigned char *b) {
    for (unsigned i=0; i<0x15; ++i) if (a[i]!=b[i]) return 0;
    return 1;
}
static inline int vr_identity_equal(const unsigned char *a, const unsigned char *b) {
    return a[0xbc]==b[0xbc] && a[0xbd]==b[0xbd] &&
        vr_land_equal(a,b) && vr_land_equal(a+0x16,b+0x16);
}
static inline void vr_clone_origin(unsigned char *id, unsigned serial) {
    unsigned value=0x8000u | (serial & 0x7fffu);
    id[0x16]=(unsigned char)(value>>8); id[0x17]=(unsigned char)value;
}
/* Circular navigation includes repeated action rows and short final pages. */
static inline int vr_scroll_rows(int page, int entries, int page_size, int fixed_rows) {
    int n = entries - page * page_size;
    if (n < 0) n = 0;
    if (n > page_size) n = page_size;
    n += fixed_rows;
    return n > 0 ? n : 1;
}
static inline void vr_scroll_step(int *page, int *row, int entries, int page_size,
                                  int fixed_rows, int direction) {
    int last = entries > 0 ? (entries - 1) / page_size : 0;
    if (*page < 0) *page = 0;
    if (*page > last) *page = last;
    int rows = vr_scroll_rows(*page, entries, page_size, fixed_rows);
    if (*row < 0) *row = 0;
    if (*row >= rows) *row = rows - 1;
    if (direction > 0) {
        if (*row + 1 < rows) ++*row;
        else { *page = *page < last ? *page + 1 : 0; *row = 0; }
    } else if (direction < 0) {
        if (*row > 0) --*row;
        else {
            *page = *page > 0 ? *page - 1 : last;
            *row = vr_scroll_rows(*page, entries, page_size, fixed_rows) - 1;
        }
    }
}
/* Native fProf::PROFILE_NAME_e and dScene::Scene_e. */
static inline int vr_live_profile(unsigned profile) { return profile >= 0x4c && profile <= 0x54; }
static inline int vr_house_scene(int slot) { return slot >= 0 && slot < VR_SLOTS ? 0x11 + slot : -1; }
static inline int vr_home_place(unsigned place) { return place >= 1 && place <= 4; }
static inline int vr_safe_scene(unsigned scene_id) { return scene_id >= 1 && scene_id <= 0x10; }
/* ASCII-safe FAT filename, preserving native name and separating snapshots. */
enum { VR_FILE_NAME = 64, VR_FILE_LIMIT = 512 };
static inline char vr_upper(char c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }
static inline int vr_filename_equal(const char *a, const char *b) {
    while (*a && *b && vr_upper(*a) == vr_upper(*b)) { ++a; ++b; }
    return !*a && !*b;
}
static inline int vr_filename_valid(const char *s) {
    unsigned n = 0;
    for (; n < VR_FILE_NAME && s[n]; ++n) {
        char c = s[n];
        if (!((c >= '0' && c <= '9') || (vr_upper(c) >= 'A' && vr_upper(c) <= 'Z') ||
              c == '-' || c == '_' || c == ' ' || c == '.' || c == '~')) return 0;
    }
    if (n < 5 || n >= VR_FILE_NAME || s[0] == '.') return 0;
    return vr_filename_equal(s+n-4, ".AVB") || (n == 11 && vr_upper(s[0]) == 'V' && vr_filename_equal(s+n-4, ".BAK"));
}
static inline void vr_make_filename(char *out, const char *name, unsigned id, unsigned number) {
    static const char digits[] = "0123456789ABCDEF";
    unsigned n = 0;
    while (n < 8 && name[n]) {
        char c = name[n];
        out[n++] = ((c >= '0' && c <= '9') || (vr_upper(c) >= 'A' && vr_upper(c) <= 'Z')) ? c : '_';
    }
    if (!n) { out[n++] = 'N'; out[n++] = 'P'; out[n++] = 'C'; }
    out[n++] = '-';
    for (int shift = 12; shift >= 0; shift -= 4) out[n++] = digits[(id >> shift) & 15];
    out[n++] = '-';
    for (unsigned div = 1000; div; div /= 10) out[n++] = '0' + (number / div) % 10;
    out[n++] = '.'; out[n++] = 'A'; out[n++] = 'V'; out[n++] = 'B'; out[n] = 0;
}
static inline const char *vr_place_name(unsigned place) {
    switch (place) { case 0: return "OUTSIDE"; case 1: return "AT HOME"; case 2: return "HOME (SCHEDULED)"; case 3: return "HOME STAY"; case 4: return "ASLEEP"; default: return "UNKNOWN"; }
}
static int vr_valid_template_fields(unsigned id, unsigned traits) {
    return id < VR_NPC_COUNT && (traits >> 4) < 6;
}
static inline int vr_accept_template(volatile unsigned char *seen, unsigned id, unsigned traits) {
    if (!vr_valid_template_fields(id, traits) || seen[id]) return 0;
    seen[id] = 1;
    return 1;
}
static inline unsigned vr_hash_bytes(const unsigned char *p, unsigned n, unsigned h) {
    for (unsigned i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static inline unsigned vr_backup_checksum(const unsigned char *p) {
    return vr_hash_bytes(p + VR_BACKUP_HEADER, VR_RECORD_SIZE, vr_hash_bytes(p, 0x3c, 2166136261u));
}
static inline unsigned vr_read_be32(const unsigned char *p) {
    return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
}
static inline int vr_backup_valid(const unsigned char *p, unsigned size, unsigned slot) {
    return size == VR_BACKUP_SIZE && slot < VR_SLOTS &&
        vr_read_be32(p) == 0x41564231u && vr_read_be32(p + 4) == size &&
        vr_read_be32(p + 8) == slot && vr_read_be32(p + 0x3c) == vr_backup_checksum(p);
}
static inline int vr_backup_valid_any_slot(const unsigned char *p, unsigned size) {
    return size == VR_BACKUP_SIZE && vr_backup_valid(p, size, vr_read_be32(p + 8));
}
/* dAnmPersonalID_c starts with mLand followed by mLand2. The native
 * move-in path copies only mLand; preserve the second ID and other data. */
static inline void vr_rebind_current_town(unsigned char *record, const unsigned char *town) {
    for (unsigned i = 0; i < VR_LAND_ID_SIZE; i++) record[VR_ID_OFFSET + i] = town[i];
}
static int vr_contains_id(const unsigned short *residents, unsigned id) {
    for (int i = 0; i < VR_SLOTS; i++) if (residents[i] == id) return 1;
    return 0;
}
static void vr_rank_insert(unsigned short *ids, short *scores, int *count, int id, int score) {
    if (*count >= VR_NPC_COUNT || score < 0) return;
    int at = (*count)++;
    while (at > 0 && (scores[at-1] < score ||
           (scores[at-1] == score && ids[at-1] > id))) {
        scores[at] = scores[at-1]; ids[at] = ids[at-1]; at--;
    }
    scores[at] = score; ids[at] = id;
}
#endif
