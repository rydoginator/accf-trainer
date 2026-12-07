#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char u8;
typedef unsigned u32;
enum { TOWN_GRID = 1, SHOP_SLOT, TOWN_TILE, TOWN_INFO, TOWN_RESIDENT };
static int keyboard_mode, raw_type, keyboard_back, keyboard_row, cursor;
#define LEFT 1u
#define RIGHT 2u
#define DOWN 4u
#define UP 8u
static int min(int a, int b) {
    return a < b ? a : b;
}
static int max(int a, int b) {
    return a > b ? a : b;
}
#include "../src/keyboard_layout.h"
int main(void) {
    for (int k = 0; k < 3; k++) {
        keyboard_mode = k == 0 ? 1 : k == 1 ? 9 : 3;
        int n = keyboard_total();
        assert(n > 0 && n < 100);
        int visited[100] = {0}, queue[100] = {0}, head = 0, tail = 1;
        visited[0] = 1;
        while (head < tail) {
            int i = queue[head++];
            for (int j = 0; j < 4; j++) {
                cursor = i;
                keyboard_move(1u << j);
                assert(cursor >= 0 && cursor < n);
                if (!visited[cursor]) {
                    visited[cursor] = 1;
                    queue[tail++] = cursor;
                }
            }
        }
        assert(tail == n);
        for (int i = 0; i < n; i++) {
            float x, y, w, h;
            char label[2];
            keyboard_rect(i, &x, &y, &w, &h);
            assert(x >= -263 && x + w <= 263 && y <= 107 && y - h >= -145);
            assert(strlen(keyboard_key_label(i, label)) > 0);
            for (int j = i + 1; j < n; j++) {
                float l, t, a, b;
                keyboard_rect(j, &l, &t, &a, &b);
                assert(x + w <= l || l + a <= x || y - h >= t || t - b >= y);
            }
        }
        if (k == 1) {
            assert(keyboard_cols(0) == 3 && keyboard_cols(1) == 3 && keyboard_cols(2) == 3 &&
                   keyboard_cols(3) == 3);
            assert(!strcmp(keyboard_chars(3), "-0."));
        }
        printf("Layout %d: %d reachable, nonoverlapping keys\n", k, n);
    }
    return 0;
}
