/* Native menu manager profile table, reference DOL table. */
static const char *const native_menu_names[122] = {
    "d_menu_item00",   "d_menu_item00",   "d_menu_friend",   "d_menu_insc",     "d_menu_insc",
    "d_menu_chat",     "d_menu_map00",    "d_menu_paper",    "d_menu_paper",    "d_menu_paper",
    "d_menu_paper",    "d_menu_debug00",  "d_menu_keytest",  "d_menu_desi00",   "d_menu_desi00",
    "d_menu_edit",     "d_menu_edit",     "d_menu_edit",     "d_menu_han",      "d_menu_han",
    "d_menu_han",      "d_menu_han",      "d_menu_han",      "d_menu_han",      "d_menu_han",
    "d_menu_han",      "d_menu_han",      "d_menu_han",      "d_menu_han",      "d_menu_han",
    "d_menu_han",      "d_menu_han",      "d_menu_han",      "d_menu_han",      "d_menu_han",
    "d_menu_han",      "d_menu_han",      "d_menu_item03",   "d_menu_item03",   "d_menu_item03",
    "d_menu_item03",   "d_menu_item02",   "d_menu_item02",   "d_menu_item02",   "d_menu_item02",
    "d_menu_item02",   "d_menu_item02",   "d_menu_item02",   "d_menu_item02",   "d_menu_item02",
    "d_menu_item02",   "d_menu_item02",   "d_menu_item02",   "d_menu_map01",    "d_menu_map02",
    "d_menu_map03",    "d_menu_photo",    "d_menu_photo01",  "d_menu_catalog",  "d_menu_number00",
    "d_menu_museum",   "d_menu_time00",   "d_menu_time00",   "d_menu_time00",   "d_menu_time00",
    "d_menu_write",    "d_menu_write",    "d_menu_write",    "d_menu_write",    "d_menu_kabu",
    "d_menu_kabu",     "d_menu_kabu",     "d_menu_kabu",     "d_menu_kabu",     "d_menu_bank",
    "d_menu_bank",     "d_menu_bank",     "d_menu_mslct",    "d_menu_mslct",    "d_menu_mslct",
    "d_menu_mii",      "d_menu_friend01", "d_menu_friend01", "d_menu_friend02", "d_menu_friend02",
    "d_menu_friend03", "d_menu_friend03", "d_menu_friend04", "d_menu_friend05", "d_menu_friend06",
    "d_menu_friend07", "d_menu_friend08", "d_menu_friend08", "d_menu_music",    "d_menu_item04",
    "d_menu_item05",   "d_menu_item05",   "d_menu_post00",   "d_menu_post00",   "d_menu_post01",
    "d_menu_post01",   "d_menu_desi01",   "d_menu_desi03",   "d_menu_desi01",   "d_menu_desi01",
    "d_menu_desi01",   "d_menu_desi01",   "d_menu_desi03",   "d_menu_desi02",   "d_menu_notice",
    "d_menu_notice00", "d_menu_notice00", "d_menu_notice01", "d_menu_melody",   "d_menu_star00",
    "d_menu_star00",   "d_menu_star01",   "d_menu_point",    "d_menu_haniwa",   "d_menu_item02",
    "d_menu_item02",   "UNASSIGNED",
};
static const char *native_menu_title(int n) {
    switch (n) {
    case 0:
        return "POCKETS";
    case 3:
        return "ENCYCLOPEDIA";
    case 6:
        return "TOWN MAP";
    case 13:
        return "DESIGNS";
    case 58:
        return "NOOK CATALOG";
    case 94:
        return "CLOSET";
    default:
        return native_menu_names[n];
    }
}
static int native_menu_allowed(int n) {
    return n == 0 || n == 3 || n == 6 || n == 13 || n == 58 || n == 94;
}
