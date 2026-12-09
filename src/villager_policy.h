#ifndef ACCF_VILLAGER_POLICY_H
#define ACCF_VILLAGER_POLICY_H
/* Native dAnimal.hpp, d_animal_id.hpp, d_save_town.hpp, d_save_building.hpp */
enum {
    VR_SLOTS = 10,
    VR_VANILLA_COUNT = 0xd2,
    VR_NPC_COUNT = 0x200, /* Deluxe uses sparse IDs through 0x1d1. */
    VR_TEMPLATE_SIZE = 0x198,
    VR_RECORD_SIZE = 0x3040,
    VR_ID_OFFSET = 0x224c,
    VR_ID_SIZE = 0xc0,
    VR_NPC_OFFSET = VR_ID_OFFSET + 0xbc,
    VR_TOWN_ANIMALS = 0x21b20,
    VR_BUILDING_LIST = 0x5eb04,
    VR_BACKUP_HEADER = 0x40,
    VR_BACKUP_SIZE = VR_BACKUP_HEADER + VR_RECORD_SIZE
};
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
static inline int vr_backup_same_town(const unsigned char *p, const unsigned char *town) {
    for (unsigned i = 0; i < 0x15; i++) if (p[24+i] != town[i]) return 0;
    return 1;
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
