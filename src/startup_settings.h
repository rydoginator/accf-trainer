/* Startup preferences live in their own file, never in the town save. */
#include "startup_native_patterns.h"
static int bypass_rover, skip_6am_sequence;
static int settings_loaded, settings_dirty, settings_destination;
static u32 startup_native_addresses[SN_COUNT];
static u8 startup_native_attempted[SN_COUNT];

/* The common main DOL text range contains all of these SDK routines on the
 * seven supported layouts. Only unique byte matches may be called. */
static u32 startup_native(int id) {
    if (startup_native_attempted[id]) return startup_native_addresses[id];
    startup_native_attempted[id] = 1;
    u32 found = 0;
    u32 lo = 0x800075c0, hi = 0x80460000;
    if (id <= SN_pf2_fclose) { lo = 0x80210000; hi = 0x80230000; }
    else if (id <= SN_NANDClose) { lo = 0x803a0000; hi = 0x803c0000; }
    else if (id <= SN_fgMngProc_procDayChange__Fi) { lo = 0x80090000; hi = 0x800b0000; }
    else if (id == SN_offDayChangeWarp__5dDemoFv) { lo = 0x80180000; hi = 0x801a0000; }
    else if (id == SN_isIdle__11dScreenshotFv) { lo = 0x80080000; hi = 0x800a0000; }
    else if (id == SN_canStartDemo__10dPlayerMgrFv) { lo = 0x800f0000; hi = 0x80110000; }
    for (unsigned a = 0; a < 2; a++) {
        const StartupPattern *p = &startup_patterns[id][a];
        if (!p->count) continue;
        for (u32 site = lo; site <= hi - p->count * 4; site += 4) {
            unsigned i = 0;
            for (; i < p->count; i++) {
                if ((W((void *)site, i * 4) & p->pattern[i].mask) != p->pattern[i].value) break;
            }
            if (i != p->count) continue;
            u32 target = site + p->offset;
            if (found && found != target) return 0;
            found = target;
        }
    }
    return startup_native_addresses[id] = found;
}
#define SN(id) startup_native(SN_##id)

/* 32-byte, DMA-aligned record; invalid or incomplete data is ignored. */
static u8 settings_record[32] __attribute__((aligned(32)));
static void settings_pack(void) {
    for (unsigned i = 0; i < sizeof(settings_record); i++) settings_record[i] = 0;
    settings_record[0] = 'A'; settings_record[1] = 'T';
    settings_record[2] = 'S'; settings_record[3] = '1';
    settings_record[4] = 1;
    settings_record[5] = (u8)((bypass_rover ? 1 : 0) | (skip_6am_sequence ? 2 : 0));
    settings_record[6] = (u8)(settings_record[5] ^ 0xff);
}
static int settings_unpack(void) {
    if (settings_record[0] != 'A' || settings_record[1] != 'T' ||
        settings_record[2] != 'S' || settings_record[3] != '1' ||
        settings_record[4] != 1 || settings_record[5] > 3 ||
        (settings_record[5] ^ settings_record[6]) != 0xff) return 0;
    bypass_rover = settings_record[5] & 1;
    skip_6am_sequence = (settings_record[5] >> 1) & 1;
    return 1;
}

/* Use the same native PrFILE2 SD device and cache layout as screenshots.
 * Never format a card; never attach while the photo manager owns the device. */
static u8 settings_sd_pages[0x140] __attribute__((aligned(32)));
static u8 settings_sd_buffers[0x1000] __attribute__((aligned(32)));
static struct { void *pages, *buffers; u16 fat_pages, data_pages; u32 fat_size, data_size; } settings_sd_cache;
static struct { void *partition, *cache; char drive; u8 stat; } settings_sd_drive;
/* Native mount lifecycle shared by single-file operations and directory scans. */
static int settings_sd_mount(void) {
    u32 attach = SN(FAAttach), detach = SN(FADetach), mount = SN(FAMount), unmount = SN(FAUnmount);
    if (!attach || !detach || !mount || !unmount) return -1;
    settings_sd_cache.pages = settings_sd_pages; settings_sd_cache.buffers = settings_sd_buffers;
    settings_sd_cache.fat_pages = settings_sd_cache.data_pages = 4;
    settings_sd_cache.fat_size = settings_sd_cache.data_size = 1;
    settings_sd_drive.partition = 0; settings_sd_drive.cache = &settings_sd_cache;
    settings_sd_drive.drive = 0; settings_sd_drive.stat = 0;
    if (FN(attach, int (*)(u8, const char *, u32, void *))(0, 0, 0, &settings_sd_drive)) return -1;
    char drive = settings_sd_drive.drive;
    if (drive < 'A' || drive > 'Z') return -1;
    if (!(settings_sd_drive.stat & 0x10) || FN(mount, int (*)(char))(drive)) {
        FN(detach, int (*)(char))(drive);
        return -1;
    }
    return drive;
}
static int settings_sd_unmount(char drive) {
    int result = FN(SN(FAUnmount), int (*)(char, u32))(drive, 0);
    return (result == 0 || result == 1) && !FN(SN(FADetach), int (*)(char))(drive);
}
static int settings_sd_mounted_file(int write, char *path, void *record, u32 size) {
    u32 open = SN(pf2_fopen), read = SN(pf2_fread), wr = SN(pf2_fwrite), close = SN(pf2_fclose);
    if (!open || !read || !wr || !close) return -1;
    void *file = FN(open, void *(*)(const char *, const char *))(path, write ? "wb" : "rb");
    if (!file) return 0;
    u32 count = FN(write ? wr : read, u32 (*)(void *, u32, u32, void *))(record, 1, size, file);
    u8 extra;
    int trailing = !write && count == size && FN(read, u32 (*)(void *,u32,u32,void *))(&extra, 1, 1, file) != 0;
    int result = FN(close, int (*)(void *))(file);
    return count == size && !trailing && result == 0;
}
/* -1: unavailable, 0: present but missing/failed, 1: completed. */
static int settings_sd_file(int write, char *path, void *record, u32 size) {
    int drive = settings_sd_mount();
    if (drive < 0) return -1;
    path[0] = (char)drive;
    int ok = settings_sd_mounted_file(write, path, record, size);
    return settings_sd_unmount((char)drive) ? ok : 0;
}

static int settings_sd_io(int write) {
    char path[] = "A:\\ACCFTRN.CFG";
    return settings_sd_file(write, path, settings_record, sizeof(settings_record));
}

static int settings_nand_io(int write) {
    u32 home = SN(NANDGetHomeDir), create = SN(NANDCreate), open = SN(NANDOpen);
    u32 read = SN(NANDRead), wr = SN(NANDWrite), close = SN(NANDClose);
    if (!home || !create || !open || !read || !wr || !close) return 0;
    char path[64];
    for (unsigned i = 0; i < sizeof(path); i++) ((volatile char *)path)[i] = 0;
    if (FN(home, int (*)(char *))(path)) return 0;
    unsigned n = 0;
    while (n < sizeof(path) && path[n]) n++;
    static const char suffix[] = "/trainer.cfg";
    if (!n || n + sizeof(suffix) > sizeof(path)) return 0;
    memcpy(path + n, suffix, sizeof(suffix));
    u8 info[0x8c] __attribute__((aligned(32)));
    for (unsigned i = 0; i < sizeof(info); i++) ((volatile u8 *)info)[i] = 0;
    int opened = FN(open, int (*)(const char *, void *, u8))(path, info, write ? 2 : 1);
    if (write && opened == -12) { /* NAND_RESULT_NOEXISTS */
        int created = FN(create, int (*)(const char *, u8, u8))(path, 0x30, 0);
        if (created && created != -6) return 0; /* NAND_RESULT_EXISTS */
        opened = FN(open, int (*)(const char *, void *, u8))(path, info, 2);
    }
    if (opened) return 0;
    int count = FN(write ? wr : read, int (*)(void *, void *, u32))(info, settings_record, sizeof(settings_record));
    int result = FN(close, int (*)(void *))(info);
    return count == (int)sizeof(settings_record) && result == 0;
}

static void settings_tick(void) {
    if ((settings_loaded && !settings_dirty) || !local_session() || loading() || saving()) return;
    u32 idle = SN(isIdle__11dScreenshotFv);
    if (!idle || !FN(idle, int (*)(void))()) return;
    if (settings_dirty) settings_pack();
    int sd = settings_sd_io(settings_dirty);
    int ok = sd == 1;
    settings_destination = sd >= 0 ? 1 : 2;
    if (sd < 0) ok = settings_nand_io(settings_dirty);
    if (!settings_dirty) {
        if (ok) settings_unpack();
        settings_loaded = 1;
    } else {
        /* Don't hammer either filesystem every frame after an I/O failure. */
        settings_destination = ok ? settings_destination : -1;
        settings_dirty = 0;
        settings_loaded = 1;
    }
}
