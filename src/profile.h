/* Local save identity edits. Exact existing identity matches only; no external saves. */
static int profile_row;
static const u16 profile_offsets[] = {0x83ea, 0x83eb, 0x83ec, 0x83f8};
/* Native IDs, independent of the resident's gender:
 * dAcNpcSpPlayerCreate_c::talk_c::setPlayerLook: face 0..7 / 8..15.
 * dAcPlayer_c::getHairNo: hair 0..12 / 13..25 (including bedhead).
 * getFaceNo adds 0x10 for bee stings; those are not base face IDs.
 * getSkinColorNo / updateTan: hair color 0..7, saved tan 0..15. */
static const int profile_max[] = {15, 25, 7, 15};
static const char *profile_names[] = {"FACE", "HAIR STYLE", "HAIR COLOR", "TAN"};
static int bytes_eq(const u8 *a, const u8 *b, int n) {
    for (int i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}
static void display_name(int row, const u8 *p) {
    char n[9];
    int i = 0;
    for (; i < 8 && H(p, i * 2); i++) {
        u16 c = H(p, i * 2);
        n[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    n[i] = 0;
    add(row, n);
}
static void clear_player_mail(void) {
    u8 *p = priv();
    if (!p) {
        return;
    }
    for (int i = 0; i < 10; i++) {
        FN(TR_clear__7dMail_cFv, void (*)(void *))(p + 0x56ca + i * 0x390);
    }
}
static void profile_render(void) {
    u8 *p = priv();
    line(0, "PLAYER PROFILE / RELOAD TO SEE CHANGES");
    if (!p) {
        line(1, "NO SAVED PLAYER");
        return;
    }
    for (int i = 0; i < 4; i++) {
        line(i + 1, profile_names[i]);
        add(i + 1, " < ");
        int value = B(p, profile_offsets[i]);
        dec(i + 1, value);
        add(i + 1, " / ");
        dec(i + 1, profile_max[i]);
        add(i + 1, " >");
        if (value > profile_max[i]) {
            add(i + 1, " INVALID");
        } else if (i == 0) {
            add(i + 1, value < 8 ? " BOY" : " GIRL");
        } else if (i == 1) {
            add(i + 1, value < 13 ? " BOY" : " GIRL");
            if (value == 12 || value == 25) {
                add(i + 1, " BEDHEAD");
            }
        }
    }
    line(5, "GENDER ");
    add(5, B(p, 0x7eec) == 0 ? "MALE" : B(p, 0x7eec) == 1 ? "FEMALE" : "OTHER");
    line(6, "PLAYER NAME ");
    display_name(6, p + TR_PLAYER_NAME);
    line(8, cursor < 4    ? "LEFT / RIGHT CHANGE   A NEXT"
            : cursor == 4 ? "A TOGGLE   LEFT MALE / RIGHT FEMALE"
                          : "A EDIT VIA USB KEYBOARD");
}
static int profile_submit(const char *s) {
    u8 *p = priv(), *t = town_data();
    int r = profile_row;
    set_screen(r == 6 ? TOWN : PLAYER_PROFILE);
    cursor = r;
    if (!t || (r != 6 && !p)) {
        return 0;
    }
    u32 v;
    if (r < 4) {
        return 0; /* Numeric appearance fields use selectors only. */
    }
    u8 old[0x2c], replacement[0x2c];
    int n;
    u8 *identity;
    if (r == 6) {
        identity = t + TR_TOWN_ID;
        n = 0x15;
    } else {
        identity = p + TR_PLAYER_ID;
        n = 0x2b;
    }
    memcpy(old, identity, n);
    memcpy(replacement, identity, n);
    if (r == 4) {
        if (!parse_uint(s, 10, &v) || v > 1) {
            return 0;
        }
        replacement[0x2a] = v;
    } else {
        int len = 0;
        while (s[len]) {
            if (len >= 8 || s[len] < 32 || s[len] > 126) {
                return 0;
            }
            len++;
        }
        if (!len) {
            return 0;
        }
        int off = r == 6 ? 2 : 0x18;
        for (int i = 0; i < 9; i++) {
            replacement[off + i * 2] = 0;
            replacement[off + i * 2 + 1] = i < len ? (u8)s[i] : 0;
        }
    }
    /* Match the complete old identity except the padding byte. This includes local
     * copies in mail, memories, house ownership and design records, not foreign IDs. */
    for (int i = 0; i <= TR_TOWN_SIZE - n; i += 2) {
        if (bytes_eq(t + i, old, n)) {
            memcpy(t + i, replacement, n);
            i += n - 1;
        }
    }
    select_slot(target_slot);
    next_login = -1;
    next_new = 0;
    return 1;
}

/* Gender uses a two-value selector rather than opening the USB text field.
 * Reuse the identity update path so saved references remain consistent. */
static int profile_gender(int female) {
    u8 *p = priv();
    if (!p || !town_data() || female < 0 || female > 1) {
        return 0;
    }
    if (B(p, 0x7eec) == female) {
        return 1;
    }
    profile_row = 4;
    return profile_submit(female ? "1" : "0");
}
/* Cycle the full native range, regardless of gender.
 * Recover from an out-of-range saved value without indexing any tables. */
static int profile_step(int row, int direction) {
    u8 *p = priv();
    if (!p || row < 0 || row >= 4 || direction == 0) {
        return 0;
    }
    int limit = profile_max[row], value = B(p, profile_offsets[row]);
    if (direction > 0) {
        value = (value >= limit) ? 0 : value + 1;
    } else {
        value = (value == 0 || value > limit) ? limit : value - 1;
    }
    B(p, profile_offsets[row]) = (u8)value;
    return 1;
}
static void profile_activate(void) {
    u8 *p = priv();
    if (!p) {
        status("NO SAVED PLAYER");
        notice(PLAYER);
        return;
    }
    if (cursor < 4) {
        profile_step(cursor, 1);
        return;
    }
    if (cursor == 4) {
        if (!profile_gender(B(p, 0x7eec) == 0)) {
            status("GENDER CHANGE UNAVAILABLE");
            notice(PLAYER_PROFILE);
        }
        return;
    }
    profile_row = cursor;
    keyboard(8);
}
