"""Exercise the actual appearance menu with a fake saved player."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent

HARNESS = r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
static u8 resident[0x86c0];
static char rows[9][128];
static int cursor, target_slot, next_login, next_new;
static u8 *priv(void) { return resident; }
static u8 *town_data(void) { return resident; }
#define B(p,o) ((p)[(o)])
#define H(p,o) ((u16)(((p)[(o)] << 8) | (p)[(o)+1]))
#define TR_PLAYER_NAME 0x7eda
#define TR_PLAYER_ID 0x7ec2
#define TR_TOWN_ID 0
#define TR_TOWN_SIZE (int)sizeof(resident)
#define FN(a,t) ((t)0)
enum { TOWN, PLAYER_PROFILE, PLAYER };
static void line(int i, const char *s) { strcpy(rows[i], s); }
static void add(int i, const char *s) { strcat(rows[i], s); }
static void dec(int i, unsigned n) { char s[16]; snprintf(s,sizeof(s),"%u",n); add(i,s); }
static void set_screen(int i) { (void)i; }
static void select_slot(int i) { (void)i; }
static int parse_uint(const char *s, int b, u32 *v) { (void)s;(void)b;(void)v;return 0; }
static void status(const char *s) { (void)s; }
static void notice(int i) { (void)i; }
static void keyboard(int i) { (void)i; }
#include "profile.h"
int main(void) {
    const int limits[] = {15,25,7,15};
    for (int gender = 0; gender < 2; ++gender) {
        resident[0x7eec] = gender;
        for (int row = 0; row < 4; ++row) {
            int off = profile_offsets[row];
            resident[off] = 0;
            for (int i = 1; i <= limits[row]; ++i) {
                assert(profile_step(row,1)); assert(resident[off] == i);
            }
            assert(profile_step(row,1)); assert(resident[off] == 0);
            for (int i = limits[row]; i >= 0; --i) {
                assert(profile_step(row,-1)); assert(resident[off] == i);
            }
            resident[off] = 255;
            assert(profile_step(row,1)); assert(resident[off] == 0);
            resident[off] = 255;
            assert(profile_step(row,-1)); assert(resident[off] == limits[row]);
            assert(!profile_step(row,0)); assert(resident[off] == limits[row]);
            assert(resident[0x7eec] == gender);
        }
        resident[profile_offsets[0]] = 7;
        resident[profile_offsets[1]] = 12;
        profile_render();
        assert(strstr(rows[1],"BOY") && strstr(rows[2],"BOY BEDHEAD"));
        cursor = 0; profile_activate();
        cursor = 1; profile_activate();
        profile_render();
        assert(strstr(rows[1],"8 / 15") && strstr(rows[1],"GIRL"));
        assert(strstr(rows[2],"13 / 25") && strstr(rows[2],"GIRL"));
        assert(resident[0x7eec] == gender);
    }
    return 0;
}
'''

class AppearanceTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'), 'Requires host C compiler')
    def test_all_options_both_genders(self):
        with tempfile.TemporaryDirectory() as d:
            source = pathlib.Path(d) / 'appearance.c'
            exe = pathlib.Path(d) / 'appearance'
            source.write_text(HARNESS)
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-Wno-unused-function', '-I', str(ROOT / 'src'),
                            str(source), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)
