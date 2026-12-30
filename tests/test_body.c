/* The sliders in a made-up game with Lucia, Jason and someone else. Every read has to be of something the game gave out,
 * and every write has to be to a body value of Lucia or Jason, over what is there.
 * "test_body serve PORT" keeps going with the web page, to try that in a browser. */
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "body.h"
#include "platform.h"
#include "presets.h"
#include "web.h"

#define BODY_TYPE 0x2DEEFADDu
#define BASE 0x35484000ull
#define HEAP 0x1118380000ull
#define MEM 0x100000
#define N 181
#define BREAST 2
#define CLEAVAGE 6
#define BUTT 19
#define FULL_BUST 8                                      /* breast size 60 */
static uint8_t g_heap[MEM], g_code[92], g_tables[0x238 * 32];
static uint64_t g_next, g_ped, g_clock = 1000000;
static int g_real_clock, g_writes, g_outside, g_verbose, g_disk_full, g_half_made;
static char g_file[20000];
static long g_file_len = -1;
static int g_aside;
typedef struct { uint64_t ped, director, store, values, archetype; } Ped;
static Ped g_p[3];                                       /* Lucia, Jason, someone else */
static const uint64_t MODEL[3] = {0x6B13B6B43F959856ull, 0xFBF1DAE41545B75Dull, 0x1234567890ABCDEFull};
static const char CODE[] = "b811050000488d0dd477370ec4e278f7c74869d0380200008b440a1485c0743c4801d10fb6513881faff000000742d81e7ffff0100488b71200faff801d70fb7047e483dffff00007412488b4930c1e204480faf44110848030411c3";

static uint64_t take(size_t n) { uint64_t at = HEAP + g_next; g_next = (g_next + n + 31) & ~15ull; assert(g_next < MEM); return at; }
static void put(uint64_t at, const void *p, size_t n) { memcpy(g_heap + (at - HEAP), p, n); }
static void p8(uint64_t at, uint8_t v) { put(at, &v, 1); }
static void p16(uint64_t at, uint16_t v) { put(at, &v, 2); }
static void p32(uint64_t at, uint32_t v) { put(at, &v, 4); }
static void p64(uint64_t at, uint64_t v) { put(at, &v, 8); }
static void pf(uint64_t at, float v) { put(at, &v, 4); }

int target_read(uint64_t at, void *buf, size_t n) {
  assert((at & 0xFFF) + n <= 0x1000);
  if (at == BASE + 0xDBF8000) return memcpy(buf, &g_ped, 8), 0;
  if (at >= BASE + 0x314640 && at + n <= BASE + 0x314640 + sizeof(g_code)) return memcpy(buf, g_code + (at - BASE - 0x314640), n), 0;
  if (at >= BASE + 0xE68BE20 && at + n <= BASE + 0xE68BE20 + sizeof(g_tables)) return memcpy(buf, g_tables + (at - BASE - 0xE68BE20), n), 0;
  if (at >= HEAP && at + n <= HEAP + g_next) return memcpy(buf, g_heap + (at - HEAP), n), 0;
  g_outside++;
  return -1;
}
int target_swap4(uint64_t at, uint32_t expected, uint32_t v) {
  int who = g_ped == g_p[0].ped ? 0 : 1;
  assert(g_ped == g_p[who].ped && at >= g_p[who].values && at < g_p[who].values + 4 * N);
  assert((at - g_p[who].values) / 4 >= 100);              /* a body value, not one of the others */
  float f; memcpy(&f, &v, 4); assert(f >= -0.5f && f <= 1.5f);
  if (memcmp(g_heap + (at - HEAP), &expected, 4)) return -1;
  g_writes++;
  return p32(at, v), 0;
}
uint64_t clock_ms(void) {
  if (g_real_clock) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }
  return g_clock;
}
void log_text(const char *fmt, ...) {
  if (!g_verbose) return;
  va_list ap; va_start(ap, fmt); vprintf(fmt, ap); va_end(ap); puts("");
}
int settings_write(const char *t, size_t n) { if (g_disk_full) return -1; assert(n < sizeof(g_file)); memcpy(g_file, t, n); g_file_len = (long)n; return 0; }
long settings_read(char *t, size_t cap) { if (g_file_len < 0) return -1; assert((size_t)g_file_len <= cap); memcpy(t, g_file, (size_t)g_file_len); return g_file_len; }
static char g_presets[20000];
static long g_presets_len = -1;
static int g_presets_aside;
int presets_write(const char *t, size_t n) { if (g_disk_full) return -1; assert(n < sizeof(g_presets)); memcpy(g_presets, t, n); g_presets_len = (long)n; return 0; }
long presets_read(char *t, size_t cap) { if (g_presets_len < 0) return -1; assert((size_t)g_presets_len <= cap); memcpy(t, g_presets, (size_t)g_presets_len); return g_presets_len; }
void presets_set_aside(void) { g_presets_aside = 1; g_presets_len = -1; }
static int g_mark;
void menu_mark(int on) { g_mark = on; }
void settings_set_aside(void) { g_aside = 1; g_file_len = -1; }

/* own value of input i (more of control k: 2k, less: 2k+1) */
static float own_of(int who, int k, int less) { return who == 0 && k == BREAST && !less ? 0.7f : who == 0 && k == BUTT && !less ? 0.08f : (float)((k * 7 + less * 3 + who) % 9) * 0.05f; }
static int slot_of(int k, int less) { return 100 + 2 * k + less; }
static void own_values(int who) {
  for (int i = 0; i < N; i++) pf(g_p[who].values + 4 * i, 0.3f);
  for (int k = 0; k < CONTROL_COUNT; k++) { pf(g_p[who].values + 4 * slot_of(k, 0), g_half_made ? 0 : own_of(who, k, 0)); pf(g_p[who].values + 4 * slot_of(k, 1), g_half_made ? 0 : own_of(who, k, 1)); }
}
/* The game makes a character anew, somewhere else, as after a load. */
static void make(int who, int row) {
  Ped *p = &g_p[who];
  uint8_t *t = g_tables + 0x238 * 3;
  uint64_t places, columns, first;
  memcpy(&places, t + 0x20, 8); memcpy(&columns, t + 0x30, 8); memcpy(&first, g_heap + (columns + 16 * 5 - HEAP), 8);
  p->ped = take(0x400); p->archetype = take(0x300); p->director = take(0x200);
  p32(p->ped + 0x9C, (3u << 17) | (uint32_t)row); p64(p->ped + 0x20, p->archetype); p64(p->archetype + 0x60, MODEL[who]);
  p16(places + 2 * (uint64_t)(row * 40 + 5), (uint16_t)row); p64(first + (uint64_t)row * 0x40 + 0x30, p->director);
  p32(p->director + 0x190, 6);
  for (int i = 0; i < 22 * 6; i++) p8(p->director + 0x18 + (uint64_t)i, 0x1E);
  uint64_t c = take(0x100), h = take(0x140), list = take(12 * N);
  p->store = take(0x200); p->values = take(4 * N + 400);
  for (uint32_t i = 0; i < N; i++) { p32(list + 12 * i, i * 7919 + 3); p32(list + 12 * i + 4, 0x9F1C2B3A); p16(list + 12 * i + 10, (uint16_t)i); }
  for (int k = 0; k < CONTROL_COUNT; k++) for (int less = 0; less < 2; less++) {
    uint32_t id = less ? CONTROLS[k].less : CONTROLS[k].more;
    uint64_t e = list + 12 * (uint64_t)slot_of(k, less);
    if (!id || k == CLEAVAGE) continue;                   /* one is missing, as on the console */
    p32(e, id); p32(e + 4, BODY_TYPE);
  }
  p8(p->director + 0x18 + 6, 1); p64(p->director + 0xA0 + 8, c); p64(c + 0x18, h);
  memset(g_heap + (h + 0xC0 - HEAP), 0xFF, 0x40); p8(h + 0xC0 + 12, 8); p64(h + 0x10 + 8 * 8, p->store);
  p64(p->store + 0x20, list); p32(p->store + 0x50, N); p64(p->store + 0x68, p->values);
  own_values(who);
}
static void game(void) {
  memset(g_heap, 0, sizeof(g_heap)); memset(g_tables, 0, sizeof(g_tables)); g_next = 0;
  for (size_t i = 0; i < sizeof(g_code); i++) { unsigned v; sscanf(CODE + 2 * i, "%2x", &v); g_code[i] = (uint8_t)v; }
  uint8_t *t = g_tables + 0x238 * 3;
  uint64_t places = take(2 * 40 * 64), columns = take(16 * 40), parts = take(0x40 * 64);
  uint32_t w = 40; memcpy(t + 0x14, &w, 4); t[0x38] = 5; memcpy(t + 0x20, &places, 8); memcpy(t + 0x30, &columns, 8);
  p64(columns + 16 * 5, parts); p64(columns + 16 * 5 + 8, 0x40);
  for (int i = 0; i < 3; i++) make(i, i + 1);
  g_ped = g_p[0].ped; g_writes = 0;
}
static float val(int who, int k, int less) { float v; memcpy(&v, g_heap + (g_p[who].values + 4 * (uint64_t)slot_of(k, less) - HEAP), 4); return v; }
static void run(unsigned ms) { for (unsigned t = 0; t < ms; t += 100) { g_clock += 100; body_tick(); body_save_due(0); } }
static int is_own(int who) { for (int k = 0; k < CONTROL_COUNT; k++) if (val(who, k, 0) != own_of(who, k, 0) || val(who, k, 1) != own_of(who, k, 1)) return 0; return 1; }
static void fresh(void) { g_file_len = -1; g_aside = 0; g_disk_full = 0; g_half_made = 0; game(); body_load(); assert(body_world_ready(BASE) && body_enter(BASE) == 0); }
static void restart(void) { body_save_due(1); body_leave(); body_load(); assert(body_enter(BASE) == 0); }

static void own_presets(void) {
  const char *said;
  fresh(); presets_load(); assert(!g_own_count[0] && !g_own_count[1]);
  assert(presets_save(LUCIA, "Beach", &said) == 1 && strstr(said, "Move one")); assert(g_presets_len < 0);
  body_set(LUCIA, BUTT, 60); body_set(LUCIA, BREAST, -35); body_set(JASON, 0, 20);
  assert(presets_save(LUCIA, "  Beach day ", &said) == 0 && !strcmp(said, "Saved as Lucia's preset Beach day."));
  assert(presets_save(JASON, "Beach day", &said) == 0 && g_own_count[0] == 1 && g_own_count[1] == 1);
  int id = g_own[0][0].id, his = g_own[1][0].id;
  assert(id >= PRESET_COUNT && id != his && !presets_find(1, id) && !presets_find(2, id) && !presets_find(-1, id));
  body_reset(LUCIA); assert(body_preset(LUCIA, his) == -1 && body_preset(JASON, id) == -1 && body_preset(LUCIA, id) == 0);
  assert(g_settings.set[0][BUTT].slider == 60 && g_settings.set[0][BREAST].slider == -35); run(5000); assert(!is_own(0)); body_reset(LUCIA); run(500); assert(is_own(0));
  /* again after a restart */
  presets_load(); assert(g_own_count[0] == 1 && !strcmp(g_own[0][0].name, "Beach day") && g_own[0][0].slider[BUTT] == 60 && g_own[1][0].slider[0] == 20); id = g_own[0][0].id;
  /* names */
  body_set(LUCIA, BUTT, 40);
  assert(presets_save(LUCIA, "bombshell", &said) == 1 && presets_save(LUCIA, "   ", &said) == 1 && presets_save(LUCIA, "1234567890123456789012345", &said) == 1 && presets_save(LUCIA, "caf\xc3\xa9", &said) == 1 && presets_save(LUCIA, "a\tb", &said) == 1 && presets_save(2, "x", &said) == 1);
  assert(presets_save(LUCIA, "BEACH DAY", &said) == 0 && g_own_count[0] == 1 && g_own[0][0].id == id && g_own[0][0].slider[BUTT] == 40 && strstr(said, "replaced"));
  assert(presets_save(LUCIA, "", &said) == 0 && !strcmp(g_own[0][1].name, "My preset 1") && presets_save(LUCIA, "", &said) == 0 && !strcmp(g_own[0][2].name, "My preset 2"));
  assert(presets_rename(LUCIA, id, "My preset 2", &said) == 1 && presets_rename(LUCIA, id, "Curvy", &said) == 1 && presets_rename(LUCIA, id, "", &said) == 1 && presets_rename(JASON, id, "x", &said) == 1);
  assert(presets_rename(LUCIA, id, "Beach Day", &said) == 0 && presets_rename(LUCIA, id, "\"A\" <b> & \\", &said) == 0 && !strcmp(g_own[0][0].name, "\"A\" <b> & \\"));
  /* full, and a disk that is full */
  g_settings.plain[0] = 1; assert(presets_save(LUCIA, "", &said) == 0); g_settings.plain[0] = 0;
  while (g_own_count[0] < OWN_MOST) assert(presets_save(LUCIA, "", &said) == 0);
  assert(presets_save(LUCIA, "one more", &said) == 1 && g_own_count[0] == OWN_MOST);
  { static OwnPreset was[WHO_COUNT][OWN_MOST]; int n = g_own_count[0]; id = g_own[0][3].id; assert(presets_forget(LUCIA, id, &said) == 0 && g_own_count[0] == n - 1 && !presets_find(0, id) && presets_forget(LUCIA, id, &said) == 1);
    memcpy(was, g_own, sizeof(was)); g_disk_full = 1; body_set(LUCIA, BUTT, 10);
    assert(presets_save(LUCIA, "no room", &said) == 1 && presets_save(LUCIA, "My preset 1", &said) == 1 && presets_rename(LUCIA, g_own[0][0].id, "z", &said) == 1 && presets_forget(LUCIA, g_own[0][0].id, &said) == 1);
    assert(g_own_count[0] == n - 1 && !memcmp(was[0], g_own[0], sizeof(OwnPreset) * (size_t)(n - 1))); g_disk_full = 0; }
  assert(presets_save(LUCIA, "", &said) == 0 && g_own[0][g_own_count[0] - 1].id > id);
  /* damaged files: any cut, and noise */
  static char whole[20000]; long len = g_presets_len; memcpy(whole, g_presets, (size_t)len);
  for (long cut = 0; cut < len - 4; cut += 3) { memcpy(g_presets, whole, (size_t)len); g_presets_len = cut; g_presets_aside = 0; presets_load(); assert(g_presets_aside && !g_own_count[0] && !g_own_count[1]); }
  srand(3);
  for (int i = 0; i < 5000; i++) { memcpy(g_presets, whole, (size_t)len); g_presets_len = len; for (int j = 0; j < 2; j++) g_presets[rand() % len] = i % 2 ? (char)rand() : "\t\n 0-9"[rand() % 6]; presets_load();
    for (int w = 0; w < 2; w++) { assert(g_own_count[w] <= OWN_MOST); for (int p = 0; p < g_own_count[w]; p++) { assert(g_own[w][p].name[0] && strlen(g_own[w][p].name) < OWN_NAME); for (int k = 0; k < CONTROL_COUNT; k++) assert(g_own[w][p].slider[k] >= -100 && g_own[w][p].slider[k] <= 150); } } }
  g_presets_len = -1; presets_load();
}

static void is_build(int who, int p) {
  for (int k = 0; k < CONTROL_COUNT; k++) {
    float by = (float)PRESETS[p].slider[k] / 100.f;
    if (k == CLEAVAGE) continue;
    assert(val(who, k, 0) == (CONTROLS[k].less && by < 0 ? 0 : by) && (!CONTROLS[k].less || val(who, k, 1) == (by < 0 ? -by : 0)));
  }
}

/* The builds of people come after the others, whose numbers stay, and every slider can be set to them. */
static void people(void) {
  int seen = 0, count[2] = {0, 0};
  for (int p = 0; p < PRESET_COUNT; p++) {
    assert(PRESETS[p].person == (p < 26 ? 0 : PRESETS[p].who + 1)); seen += PRESETS[p].person > 0; if (PRESETS[p].person) count[PRESETS[p].who]++;
    assert(strlen(PRESETS[p].name) < OWN_NAME && !strpbrk(PRESETS[p].name, "\"\\\t") && !strpbrk(PRESETS[p].about, "\"\\\t"));
    for (int k = 0; k < CONTROL_COUNT; k++) assert(PRESETS[p].slider[k] >= (CONTROLS[k].less ? -100 : -50) && PRESETS[p].slider[k] <= 150);
    for (int q = 0; q < p; q++) assert(PRESETS[p].who != PRESETS[q].who || (strcmp(PRESETS[p].name, PRESETS[q].name) && memcmp(PRESETS[p].slider, PRESETS[q].slider, sizeof(PRESETS[p].slider))));
  }
  assert(seen == 12 && count[0] == 5 && count[1] == 7 && !strcmp(PRESETS[FULL_BUST].name, "Full Bust"));
  /* their numbers are the values themselves, whatever the own body is; 0 is an average one, not the own one */
  for (int w = 0; w < 2; w++) for (int p = 26; p < PRESET_COUNT; p++) {
    if (PRESETS[p].who != w || PRESETS[p].person != 2) continue;
    fresh(); g_ped = g_p[w].ped; run(4000); assert(body_preset(w, p) == 0); run(500); is_build(w, p);
    make(w, 20); g_ped = g_p[w].ped; run(1000); is_build(w, p); restart(); run(1000); is_build(w, p);
    body_show_own(); run(500); assert(is_own(w)); body_reapply(); run(4000); is_build(w, p);
    /* one slider by hand: the rest stays that person's */
    body_set(w, 0, 35); run(500); assert(fabsf(val(w, 0, 0) - 0.35f) < 1e-6f && val(w, 0, 1) == 0 && val(w, 8, 0) == (PRESETS[p].slider[8] > 0 ? (float)PRESETS[p].slider[8] / 100.f : 0));
    /* a body type after it is on top of the own body again */
    int type = w ? 25 : FULL_BUST; body_preset(w, type); run(500); assert(!g_settings.plain[w] && fabsf(val(w, 0, 0) - own_of(w, 0, 0) - (float)PRESETS[type].slider[0] / 100.f) < 1e-6f);
    body_reset(w); run(500); assert(is_own(w)); body_preset(w, p); run(500); body_reset(w); run(500); body_save_due(1); assert(is_own(w) && !g_settings.plain[w] && !strstr(g_file, "plain"));
  }
  /* saved as an own preset it stays one of these */
  const char *said; fresh(); g_presets_len = -1; presets_load(); run(4000); g_ped = g_p[1].ped; run(4000); body_preset(JASON, 31); body_set(JASON, 0, 35); assert(presets_save(JASON, "My Roxy", &said) == 0); body_preset(JASON, 14); assert(presets_save(JASON, "Other", &said) == 0);
  presets_load(); assert(g_own_count[1] == 2 && g_own[1][0].plain && !g_own[1][1].plain); body_preset(JASON, g_own[1][0].id); run(500); assert(g_settings.plain[1] && fabsf(val(1, 0, 0) - 0.35f) < 1e-6f && val(1, 0, 1) == 0);
  body_preset(JASON, g_own[1][1].id); assert(!g_settings.plain[1]); g_presets_len = -1; presets_load();
}

/* Roxy and Bae-Luxe are to be seen on Lucia: more than her own at the bust and the butt. */
static void by_eye(void) {
  for (int p = 26; p < 28; p++) {
    fresh(); run(4000); assert(body_preset(LUCIA, p) == 0); run(500); assert(!g_settings.plain[0]);
    assert(val(0, BREAST, 0) >= own_of(0, BREAST, 0) + 0.5f && val(0, BUTT, 0) >= own_of(0, BUTT, 0) + 0.45f); body_reset(LUCIA); run(500); assert(is_own(0));
  }
}

int main(int argc, char **argv) {
  if (argc > 2) {
    g_real_clock = g_verbose = 1; fresh();
    assert(web_open(atoi(argv[2])) == 0);
    WebState st = {1, "", "/dev/null"};
    while (!web_serve(&st, 50)) {
      if (access("/tmp/as-jason", F_OK) == 0) g_ped = g_p[1].ped;
      body_tick(); body_save_due(0);
    }
    return 0;
  }
  g_verbose = argc > 1;
  /* nothing asked for: nothing written */
  fresh(); run(20000); assert(!g_writes && body_playing() == LUCIA && strstr(body_text(), "own body"));
  /* one slider: only its input moves, the rest stays */
  assert(body_set(LUCIA, BREAST, 60) == 0); run(500);
  assert(fabsf(val(0, BREAST, 0) - 1.3f) < 1e-6f && val(0, BREAST, 1) == own_of(0, BREAST, 1) && g_writes == 1);
  body_set(LUCIA, BREAST, -60); run(500);
  assert(val(0, BREAST, 0) == 0.7f && fabsf(val(0, BREAST, 1) - own_of(0, BREAST, 1) - 0.6f) < 1e-6f);
  body_set(LUCIA, BUTT, 150); run(500); assert(val(0, BUTT, 0) == 1.5f);            /* kept inside */
  body_set(LUCIA, BREAST, 0); body_set(LUCIA, BUTT, 0); run(500); assert(is_own(0));
  /* refused */
  assert(body_set(LUCIA, BUTT, -55) && body_set(LUCIA, BUTT, 155) && body_set(2, 0, 0) && body_set(-1, 0, 0) && body_set(0, 36, 0) && body_set(0, -1, 0) && body_preset(0, PRESET_COUNT) && body_preset(0, -1));
  /* the game puts it back, or makes her anew: it comes back by itself */
  body_set(LUCIA, BREAST, 60); run(500); own_values(0); run(300); assert(val(0, BREAST, 0) == 1.3f);
  make(0, 10); g_ped = g_p[0].ped; run(1000); assert(val(0, BREAST, 0) == 1.3f);
  /* a switch: Jason has his own settings, and she keeps hers */
  g_ped = g_p[1].ped; run(5000); assert(body_playing() == JASON && is_own(1));
  body_set(JASON, BUTT, 40); run(500); assert(fabsf(val(1, BUTT, 0) - own_of(1, BUTT, 0) - 0.4f) < 1e-6f && val(1, BREAST, 0) == own_of(1, BREAST, 0));
  body_set(LUCIA, BREAST, 20); run(500); assert(val(1, BREAST, 0) == own_of(1, BREAST, 0));      /* not played: later */
  g_ped = g_p[0].ped; run(1000); assert(fabsf(val(0, BREAST, 0) - 0.9f) < 1e-6f);
  /* someone else, and nobody */
  int n = g_writes; g_ped = g_p[2].ped; run(20000); assert(g_writes == n && body_playing() == NOBODY);
  g_ped = 0; run(1000); assert(g_writes == n); g_ped = g_p[0].ped; run(1000);
  /* the program starts again while ours is on: the own values are still the first ones */
  restart(); run(20000); assert(fabsf(val(0, BREAST, 0) - 0.9f) < 1e-6f);
  body_reset(LUCIA); run(500); assert(is_own(0)); body_reset(JASON);
  g_ped = g_p[1].ped; run(1000); assert(is_own(1));                                     /* put back when he is played */
  /* a save that keeps our values: still the own ones come back */
  fresh(); body_preset(LUCIA, 3); run(5000); assert(!is_own(0)); { uint8_t kept[4 * N]; memcpy(kept, g_heap + (g_p[0].values - HEAP), sizeof(kept)); make(0, 11); put(g_p[0].values, kept, sizeof(kept)); }
  g_ped = g_p[0].ped; run(5000); restart(); run(5000); body_reset(LUCIA); run(500); assert(is_own(0));
  /* every preset, on both, and back */
  for (int w = 0; w < 2; w++) for (int i = 0; i < PRESET_COUNT; i++) { if (PRESETS[i].who != w) { Setting was[CONTROL_COUNT]; memcpy(was, g_settings.set[w], sizeof(was)); assert(body_preset(w, i) == -1 && !memcmp(was, g_settings.set[w], sizeof(was))); continue; } g_ped = g_p[w].ped; run(4000); assert(body_preset(w, i) == 0); run(500); assert(!is_own(w) && strstr(body_text(), "with your sliders")); body_reset(w); run(500); assert(is_own(w)); }
  /* not by itself: only when asked */
  fresh(); body_keep(0); run(500); body_set(LUCIA, BREAST, 60); run(5000); assert(val(0, BREAST, 0) == 1.3f);
  own_values(0); run(20000); assert(is_own(0) && strstr(body_text(), "Press Reapply now"));
  body_reapply(); run(500); assert(val(0, BREAST, 0) == 1.3f);
  make(0, 12); g_ped = g_p[0].ped; run(20000); assert(is_own(0)); body_reapply(); run(1000); assert(val(0, BREAST, 0) == 1.3f);
  g_ped = g_p[1].ped; body_reapply(); run(300); g_ped = g_p[0].ped; own_values(0); run(9000);
  /* the own body for a look, then the sliders again */
  fresh(); body_preset(LUCIA, FULL_BUST); run(5000); body_show_own(); run(500); assert(is_own(0)); own_values(0); run(5000); assert(is_own(0) && strstr(body_text(), "own body is shown"));
  restart(); run(5000); assert(is_own(0)); body_reapply(); run(5000); assert(!is_own(0) && g_settings.set[0][BREAST].slider == 60);
  /* a body that isn't filled in yet isn't taken as the own one */
  fresh(); g_half_made = 1; make(0, 13); g_half_made = 0; g_ped = g_p[0].ped; body_set(LUCIA, BREAST, 60); run(6000); assert(!g_writes); own_values(0); run(1000); assert(val(0, BREAST, 0) == 1.3f); body_reset(LUCIA); run(500); assert(is_own(0));
  /* no room for the settings: nothing is changed */
  fresh(); g_disk_full = 1; body_set(LUCIA, BREAST, 60); run(8000); assert(!g_writes && strstr(body_text(), "could not be saved")); g_disk_full = 0; run(3000); assert(val(0, BREAST, 0) == 1.3f);
  /* no number there */
  fresh(); pf(g_p[0].values + 4 * slot_of(BREAST, 0), NAN); body_set(LUCIA, BREAST, 60); body_set(LUCIA, BUTT, 50); run(8000); assert(g_writes == 1 && isnan(val(0, BREAST, 0)));
  /* damaged settings: any cut, and noise */
  fresh(); body_preset(LUCIA, FULL_BUST); run(5000); body_save_due(1);
  { static char whole[20000]; long len = g_file_len; memcpy(whole, g_file, (size_t)len);
    for (long cut = 0; cut < len - 4; cut += 7) { memcpy(g_file, whole, (size_t)len); g_file_len = cut; g_aside = 0; body_load(); assert(g_aside && g_settings.set[0][BREAST].slider == 0); }
    srand(2);
    for (int i = 0; i < 3000; i++) { memcpy(g_file, whole, (size_t)len); g_file_len = len; for (int j = 0; j < 3; j++) g_file[rand() % len] = (char)rand(); body_load();
      for (int w = 0; w < 2; w++) for (int k = 0; k < CONTROL_COUNT; k++) { Setting *s = &g_settings.set[w][k]; assert(s->slider >= -100 && s->slider <= 150 && s->own_more >= -0.5f && s->own_more <= 1.5f && s->own_less >= -0.5f && s->own_less <= 1.5f); } } }
  /* the switch of the menu in the game is kept */
  fresh(); assert(!g_settings.menu); body_menu(1); restart(); assert(g_settings.menu && g_mark); body_menu(0); restart(); assert(!g_settings.menu && !g_mark && !strstr(g_file, "menu"));
  people(); by_eye(); own_presets();
  /* another version */
  fresh(); g_code[20] ^= 1; assert(body_enter(BASE) == -1);
  assert(!g_outside);
  /* noise in the tables of the route, not in the two pointers of the store itself: writes stay inside the body values */
  srand(1);
  for (int i = 0; i < 300; i++) {
    fresh(); body_preset(LUCIA, i % 14); run(i % 2 ? 0 : 5000);
    for (int j = 0; j < 40; j++) {
      uint64_t off = (uint64_t)(rand() % 0x180);
      if (j % 2 || (off >> 3 != 0x20 >> 3 && off >> 3 != 0x68 >> 3)) p8((j % 2 ? g_p[0].director + 0x18 : g_p[0].store) + off, (uint8_t)rand());
    }
    run(5000);
  }
  puts("all passed");
  return 0;
}
