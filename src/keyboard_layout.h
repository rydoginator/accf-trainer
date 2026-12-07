/* Shared geometry for drawing, pointer hit testing and controller navigation.
 * Layouts: QWERTY, decimal (4 rows x 3 columns), and hexadecimal.
 * The on-screen keyboard uses the same input buffer and submit path as USB. */
enum { KEY_SHIFT = 1, KEY_APPLY = 13, KEY_CANCEL = 27, KEY_DELETE = 8 };
static int keyboard_shift;
static int keyboard_kind(void) {
    if (keyboard_mode == 3 || keyboard_mode == 12 || (keyboard_mode == 4 && raw_type != 3)) {
        return 2;
    }
    if (keyboard_mode == 13 || keyboard_mode == 9 || keyboard_mode == 10 ||
        (keyboard_mode == 4 && raw_type == 3)) {
        return 1;
    }
    if (keyboard_mode == 5) {
        if (keyboard_back == TOWN_GRID || keyboard_back == SHOP_SLOT ||
            (keyboard_back == TOWN_TILE && keyboard_row == 2) ||
            (keyboard_back == TOWN_INFO && keyboard_row == 2) ||
            (keyboard_back == TOWN_RESIDENT && keyboard_row >= 2)) {
            return 2;
        }
        return 1;
    }
    return 0;
}
static int keyboard_rows(void) {
    return keyboard_kind() == 1 ? 5 : 7;
}
static const char *keyboard_chars(int row) {
    static const char *const text_rows[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm.,",
                                            "-+/:_'!?",   "\001 \010",  "\015\033"};
    static const char *const num_rows[] = {"123", "456", "789", "-0.", "\010\015\033"};
    static const char *const hex_rows[] = {"123", "456", "789", "0AB", "CDE", "F\010", "\015\033"};
    return keyboard_kind() == 1 ? num_rows[row] : keyboard_kind() == 2 ? hex_rows[row] : text_rows[row];
}
static int keyboard_cols(int row) {
    const char *s = keyboard_chars(row);
    int n = 0;
    while (s[n]) {
        n++;
    }
    return n;
}
static int keyboard_total(void) {
    int n = 0;
    for (int r = 0; r < keyboard_rows(); r++) {
        n += keyboard_cols(r);
    }
    return n;
}
static int keyboard_index(int row, int col) {
    int n = col;
    for (int r = 0; r < row; r++) {
        n += keyboard_cols(r);
    }
    return n;
}
static void keyboard_cell(int i, int *r, int *c) {
    int row = 0;
    while (row < keyboard_rows() - 1 && i >= keyboard_cols(row)) {
        i -= keyboard_cols(row);
        row++;
    }
    *r = row;
    *c = max(0, min(i, keyboard_cols(row) - 1));
}
static void keyboard_rect(int i, float *x, float *y, float *w, float *h) {
    int r, c;
    keyboard_cell(i, &r, &c);
    int n = keyboard_cols(r), k = keyboard_kind();
    float pitch = k == 0 ? (r < 5 ? 51.f : 150.f) : (n == 3 ? 110.f : 140.f);
    float rh = k == 1 ? 45.f : 35.f;
    *w = pitch - 5.f;
    *h = rh - 4.f;
    *x = (c - (float)n / 2.f) * pitch + 2.5f;
    *y = 100.f - r * rh;
}
static int keyboard_code(int i) {
    int r, c;
    keyboard_cell(i, &r, &c);
    int ch = (u8)keyboard_chars(r)[c];
    if (keyboard_shift && ch >= 'a' && ch <= 'z') {
        ch -= 32;
    }
    return ch;
}
static const char *keyboard_key_label(int i, char out[2]) {
    int ch = keyboard_code(i);
    if (ch == KEY_SHIFT) {
        return keyboard_shift ? "SHIFT ON" : "SHIFT";
    }
    if (ch == KEY_APPLY) {
        return "APPLY";
    }
    if (ch == KEY_CANCEL) {
        return "CANCEL";
    }
    if (ch == KEY_DELETE) {
        return "DELETE";
    }
    if (ch == ' ') {
        return "SPACE";
    }
    out[0] = (char)ch;
    out[1] = 0;
    return out;
}
static void keyboard_move(u32 trig) {
    int r, c;
    keyboard_cell(cursor, &r, &c);
    if (trig & LEFT) {
        c = max(0, c - 1);
    } else if (trig & RIGHT) {
        c = min(keyboard_cols(r) - 1, c + 1);
    } else if (trig & (UP | DOWN)) {
        int to = max(0, min(keyboard_rows() - 1, r + ((trig & DOWN) ? 1 : -1)));
        float x, y, w, h;
        keyboard_rect(keyboard_index(r, c), &x, &y, &w, &h);
        float center = x + w / 2, best = 10000.f;
        int k = 0;
        for (int j = 0; j < keyboard_cols(to); j++) {
            keyboard_rect(keyboard_index(to, j), &x, &y, &w, &h);
            float d = x + w / 2 - center;
            if (d < 0) {
                d = -d;
            }
            if (d < best) {
                best = d;
                k = j;
            }
        }
        r = to;
        c = k;
    }
    cursor = keyboard_index(r, c);
}
