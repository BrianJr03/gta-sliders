/* The route to the controls was confirmed on a console by Body Check 3, and writing them by Body Test 1:
 *   character +0x9C number -> part (as the game's function 0x314640 does it) -> +0x30 director -> component of type 1
 *   -> +0x18 holder -> store of kind 12 -> +0x20 list of 12-byte entries {id, type, .., u16 slot at +0xA}, +0x50 how
 *   many, +0x68 values, a float per slot
 * Nothing is hooked and no code of the game is changed. The route is walked again before every write, a write only goes
 * over the value just seen there, and only the bodies of Lucia and Jason are ever written to.
 * The form and the slider math are from Kerosene and the Modmee Character Editor, on the research of KLVS and Z-ROX. */
#include "body.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "presets.h"
#include "text.h"

#define BODY_TYPE 0x2DEEFADDu
#define PAGE 0x1000u
#define PLAYER_PED 0xDBF8000u
#define ARCHETYPE 0x20u
#define ARCHETYPE_MODEL 0x60u
#define ENTITY_NUMBER 0x9Cu
#define PART_OF 0x314640u
#define PART_TABLES 0xE68BE20u
#define PART_TABLE_SIZE 0x238u
#define DIRECTOR 0x30u
#define COMPONENT_TYPE 1u
#define MOST_COMPONENTS 30u
#define STORE_KIND 12u
#define MOST_STORES 22u
#define MOST_ENTRIES 2000u
#define MOST_SLOTS 4096u
#define LEAST (-0.5f)                       /* a control's value is kept inside this, as Kerosene does */
#define MOST 1.5f
#define STEADY_MS 400u                      /* the same body for this long before anything is written to it */
#define OWN_MS 3000u                        /* and for this long before its values are taken as its own */
#define OWN_ALL_ZERO_MS 10000u
#define SAVE_AFTER_MS 1500u
#define FILE_CAP 16384
#define HEAD "GTA Body Sliders 1"

static const uint8_t PART_OF_CODE[] = {
    0xb8, 0x11, 0x05, 0x00, 0x00, 0x48, 0x8d, 0x0d, 0xd4, 0x77, 0x37, 0x0e, 0xc4, 0xe2, 0x78, 0xf7, 0xc7, 0x48, 0x69,
    0xd0, 0x38, 0x02, 0x00, 0x00, 0x8b, 0x44, 0x0a, 0x14, 0x85, 0xc0, 0x74, 0x3c, 0x48, 0x01, 0xd1, 0x0f, 0xb6, 0x51,
    0x38, 0x81, 0xfa, 0xff, 0x00, 0x00, 0x00, 0x74, 0x2d, 0x81, 0xe7, 0xff, 0xff, 0x01, 0x00, 0x48, 0x8b, 0x71, 0x20,
    0x0f, 0xaf, 0xf8, 0x01, 0xd7, 0x0f, 0xb7, 0x04, 0x7e, 0x48, 0x3d, 0xff, 0xff, 0x00, 0x00, 0x74, 0x12, 0x48, 0x8b,
    0x49, 0x30, 0xc1, 0xe2, 0x04, 0x48, 0x0f, 0xaf, 0x44, 0x11, 0x08, 0x48, 0x03, 0x04, 0x11, 0xc3};

/* The two bodies, by the game's number of the model. */
static const uint64_t MODELS[WHO_COUNT] = {0x6B13B6B43F959856ull, 0xFBF1DAE41545B75Dull};
const char *const WHO_NAMES[WHO_COUNT] = {"Lucia", "Jason"};
static const char *const WHO_KEYS[WHO_COUNT] = {"lucia", "jason"};

typedef struct { uint64_t ped, model, store, list, values; uint32_t number, count; } Route;
/* Where the inputs of the controls are, for one route. 0: this body has no such input. */
typedef struct { uint64_t more, less; } Place;

Settings g_settings = {.on = 1, .keep = 1};

static uint64_t g_base, g_since, g_dirty_at;
static Route g_route;
static Place g_places[CONTROL_COUNT];
static int g_who = NOBODY, g_wanted, g_dirty, g_save_failed, g_complained;
static unsigned g_undone;
static char g_text[256] = "Starting.";

/* --- reading --- */

/* Never across a page in one call. */
static int
get(uint64_t at, void *buf, size_t len) {
  uint8_t *out = buf;
  memset(buf, 0, len);
  while (len) {
    size_t n = PAGE - (at & (PAGE - 1));
    n = n < len ? n : len;
    if (target_read(at, out, n) != 0) {
      return -1;
    }
    at += n;
    out += n;
    len -= n;
  }
  return 0;
}

static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static uint32_t bits(float v) { uint32_t b; memcpy(&b, &v, 4); return b; }

/* Where the game keeps its objects: everything seen on the console was from 0x8_00000000 to 0x11_FFFFFFFF. */
static int
is_heap(uint64_t p, unsigned align) {
  return p >= 0x800000000ull && p < 0x1200000000ull && !(p & (align - 1));
}

static uint64_t
player(void) {
  uint64_t ped = 0;
  return get(g_base + PLAYER_PED, &ped, 8) == 0 && is_heap(ped, 8) ? ped : 0;
}

int
body_world_ready(uint64_t base) {
  uint32_t number = 0;
  g_base = base;
  uint64_t ped = player();
  return ped && get(ped + ENTITY_NUMBER, &number, 4) == 0 && number;
}

/* The game's function 0x314640, step by step. */
static uint64_t
part_of(uint32_t number) {
  uint8_t t[0x40], column[16];
  uint16_t place = 0;
  if (get(g_base + PART_TABLES + (uint64_t)((number >> 17) & 31) * PART_TABLE_SIZE, t, sizeof(t)) != 0) {
    return 0;
  }
  uint32_t width = u32(t + 0x14), which = t[0x38];
  uint64_t places = u64(t + 0x20), columns = u64(t + 0x30);
  if (!width || width > 255 || which == 0xFF || !is_heap(places, 2) || !is_heap(columns, 8) ||
      get(places + 2ull * ((number & 0x1FFFF) * width + which), &place, 2) != 0 || place == 0xFFFF ||
      get(columns + 16ull * which, column, sizeof(column)) != 0) {
    return 0;
  }
  uint64_t first = u64(column), size = u64(column + 8);
  return is_heap(first, 8) && size && size < 0x100000 ? first + size * place : 0;
}

/* From the character to the store. 0, or -1 when any step isn't as expected; the ped and model are set as far as known. */
static int
walk(Route *r) {
  uint8_t head[0x198], holder[0x100], store[0x70], index;
  uint64_t type = 0, part, director = 0, c = 0, h = 0;
  memset(r, 0, sizeof(*r));
  r->ped = player();
  if (!r->ped || get(r->ped + ENTITY_NUMBER, &r->number, 4) != 0 || !r->number ||
      get(r->ped + ARCHETYPE, &type, 8) != 0 || !is_heap(type, 8) || get(type + ARCHETYPE_MODEL, &r->model, 8) != 0) {
    return -1;
  }
  part = part_of(r->number);
  if (!is_heap(part, 8) || get(part + DIRECTOR, &director, 8) != 0 || !is_heap(director, 8) ||
      get(director, head, sizeof(head)) != 0) {
    return -1;
  }
  index = head[0x18 + 6 * COMPONENT_TYPE];
  if (index >= MOST_COMPONENTS || index >= u32(head + 0x190)) {
    return -1;
  }
  c = u64(head + 0xA0 + 8 * index);
  if (!is_heap(c, 8) || get(c + 0x18, &h, 8) != 0 || !is_heap(h, 8) || get(h, holder, sizeof(holder)) != 0) {
    return -1;
  }
  index = holder[0xC0 + STORE_KIND];
  if (index >= MOST_STORES) {
    return -1;
  }
  r->store = u64(holder + 0x10 + 8 * index);
  if (!is_heap(r->store, 8) || get(r->store, store, sizeof(store)) != 0) {
    return -1;
  }
  r->list = u64(store + 0x20);
  r->count = u32(store + 0x50);
  r->values = u64(store + 0x68);
  return is_heap(r->list, 4) && r->count && r->count <= MOST_ENTRIES && is_heap(r->values, 4) ? 0 : -1;
}

static int
same_route(const Route *a, const Route *b) {
  return a->ped == b->ped && a->number == b->number && a->model == b->model && a->store == b->store &&
         a->list == b->list && a->count == b->count && a->values == b->values;
}

/* Where each control's inputs are. How many of the controls this body has, or -1. */
static int
find_places(const Route *r, Place places[CONTROL_COUNT]) {
  static uint8_t list[12 * MOST_ENTRIES];
  int found = 0;
  memset(places, 0, sizeof(Place) * CONTROL_COUNT);
  if (get(r->list, list, 12u * r->count) != 0) {
    return -1;
  }
  for (uint32_t i = 0; i < r->count; i++) {
    const uint8_t *p = list + 12 * i;
    uint32_t id = u32(p), slot = (uint32_t)(p[10] | p[11] << 8);
    if (u32(p + 4) != BODY_TYPE || slot >= MOST_SLOTS) {
      continue;
    }
    for (int k = 0; k < CONTROL_COUNT; k++) {
      if (id == CONTROLS[k].more) {
        found += !places[k].more;
        places[k].more = r->values + 4ull * slot;
      } else if (CONTROLS[k].less && id == CONTROLS[k].less) {
        places[k].less = r->values + 4ull * slot;
      }
    }
  }
  return found;
}

/* A control's value; -1 when it can't be read or is nothing a control can be. */
static int
value_at(uint64_t at, float *v) {
  return get(at, v, 4) == 0 && *v >= LEAST && *v <= MOST ? 0 : -1;        /* false for a NaN too */
}

/* --- the settings file --- */

static void
changed(void) {
  g_dirty = 1;
  g_dirty_at = clock_ms();
}

static int
save(void) {
  static char text[FILE_CAP];
  text_set(text, sizeof(text), HEAD "\non %d\nkeep %d\n", g_settings.on, g_settings.keep);
  if (g_settings.menu) {
    text_add(text, sizeof(text), "menu 1\n");    /* only when it is on: versions before 4 don't know it */
  }
  for (int w = 0; w < WHO_COUNT; w++) {
    if (g_settings.plain[w]) {
      text_add(text, sizeof(text), "plain %d\n", w);      /* the same: versions before 7 don't */
    }
    for (int k = 0; k < CONTROL_COUNT; k++) {
      const Setting *s = &g_settings.set[w][k];
      text_add(text, sizeof(text), "%s %s %d %d %d %.9g %.9g\n", WHO_KEYS[w], CONTROLS[k].key, s->slider, s->have, s->held,
               (double)s->own_more, (double)s->own_less);
    }
  }
  text_add(text, sizeof(text), "end\n");
  int bad = settings_write(text, strlen(text)) != 0;
  if (bad && !g_save_failed) {
    log_text("the settings could not be saved");
  }
  g_save_failed = bad;
  if (bad) {
    changed();                              /* again in a moment */
    return -1;
  }
  g_dirty = 0;
  return 0;
}

void
body_save_due(int now) {
  if (g_dirty && (now || clock_ms() - g_dirty_at >= SAVE_AFTER_MS)) {
    save();
  }
}

static int
least(int control) {
  return CONTROLS[control].less ? -100 : -50;
}

static int
load_line(const char *line, Settings *to) {
  char who[16], key[32];
  int slider, have, held, v;
  float more, less;
  if (sscanf(line, "on %d", &v) == 1) {
    to->on = v != 0;
    return 0;
  }
  if (sscanf(line, "keep %d", &v) == 1) {
    to->keep = v != 0;
    return 0;
  }
  if (sscanf(line, "menu %d", &v) == 1) {
    to->menu = v != 0;
    return 0;
  }
  if (sscanf(line, "plain %d", &v) == 1 && v >= 0 && v < WHO_COUNT) {
    to->plain[v] = 1;
    return 0;
  }
  if (sscanf(line, "%15s %31s %d %d %d %f %f", who, key, &slider, &have, &held, &more, &less) != 7 ||
      !(more >= LEAST && more <= MOST) || !(less >= LEAST && less <= MOST)) {
    return -1;
  }
  for (int w = 0; w < WHO_COUNT; w++) {
    for (int k = 0; k < CONTROL_COUNT; k++) {
      if (strcmp(who, WHO_KEYS[w]) == 0 && strcmp(key, CONTROLS[k].key) == 0) {
        if (slider < least(k) || slider > 150) {
          return -1;
        }
        to->set[w][k] = (Setting){(int16_t)slider, (int8_t)(have > 0 ? 1 : have < 0 ? -1 : 0), held != 0, more, less};
        return 0;
      }
    }
  }
  return -1;
}

void
body_load(void) {
  static char text[FILE_CAP];
  static Settings in;
  g_settings = (Settings){.on = 1, .keep = 1};
  for (int w = 0; w < WHO_COUNT; w++) {
    for (int k = 0; k < CONTROL_COUNT; k++) {
      g_settings.set[w][k].have = -1;
    }
  }
  in = g_settings;
  g_dirty = 0;
  long n = settings_read(text, sizeof(text) - 1);
  if (n < 0) {
    log_text("no settings yet");
    return;
  }
  text[n] = 0;
  char *rest = NULL, *line = strtok_r(text, "\n", &rest);
  int bad = !line || strcmp(line, HEAD) != 0, ended = 0;
  while (!bad && !ended && (line = strtok_r(NULL, "\n", &rest)) != NULL) {
    ended = strcmp(line, "end") == 0;
    bad = !ended && load_line(line, &in) != 0;
  }
  if (bad || !ended) {
    log_text("the settings file is damaged: starting with new settings");
    settings_set_aside();
    return;
  }
  g_settings = in;
  log_text("settings loaded");
}

/* --- holding the controls --- */

static float
inside(float v) {
  return v < LEAST ? LEAST : v > MOST ? MOST : v;
}

/* Does this control get a value of ours? With a build of someone else all do. */
static int
used(int who, int control) {
  return g_settings.plain[who] || g_settings.set[who][control].slider;
}

/* What the slider makes of the own values, or, for a build of someone else, the value it stands for: more and less are apart in the game, but for controls with one input. */
static void
wanted(int who, int control, int pair, float *more, float *less) {
  const Setting *s = &g_settings.set[who][control];
  float by = (float)s->slider / 100.f, up = by > 0 ? by : 0, down = by < 0 ? -by : 0;
  if (g_settings.plain[who]) {
    *more = inside(pair ? up : by);
    *less = pair ? inside(down) : s->own_less;
    return;
  }
  *more = inside(s->own_more + (pair ? up : by));
  *less = pair ? inside(s->own_less + down) : s->own_less;
}

/* One value, over the one just seen, if the body is still the same. 1 written, 0 it was right already, -1 not possible. */
static int
put(uint64_t at, float want) {
  Route now;
  float is;
  if (value_at(at, &is) != 0) {
    return -1;
  }
  if (bits(is) == bits(want)) {
    return 0;
  }
  if (walk(&now) != 0 || !same_route(&now, &g_route)) {
    return -1;
  }
  return target_swap4(at, bits(is), bits(want)) == 0 ? 1 : -1;
}

/* Can this body's values be taken as its own? A body that was just made may not have them yet. */
static int
settled(void) {
  uint64_t there = clock_ms() - g_since;
  if (there < OWN_MS) {
    return 0;
  }
  if (there >= OWN_ALL_ZERO_MS) {
    return 1;
  }
  for (int k = 0; k < CONTROL_COUNT; k++) {
    float v = 0;
    if ((g_places[k].more && value_at(g_places[k].more, &v) == 0 && v != 0) ||
        (g_places[k].less && value_at(g_places[k].less, &v) == 0 && v != 0)) {
      return 1;
    }
  }
  return 0;
}

/* Remembers the own values of the controls that are about to be changed, on the disk too. 1 when that is done. */
static int
take_own(Setting set[CONTROL_COUNT]) {
  int fresh = 0;
  for (int k = 0; k < CONTROL_COUNT; k++) {
    fresh |= used(g_who, k) && !set[k].held && g_places[k].more;
  }
  if (!fresh) {
    return 1;
  }
  if (!settled()) {
    return 0;
  }
  Setting before[CONTROL_COUNT];
  memcpy(before, set, sizeof(before));
  for (int k = 0; k < CONTROL_COUNT; k++) {
    float more = 0, less = 0;
    if (!used(g_who, k) || set[k].held || !g_places[k].more) {
      continue;
    }
    if (value_at(g_places[k].more, &more) != 0 || (g_places[k].less && value_at(g_places[k].less, &less) != 0)) {
      if (!g_complained) {
        log_text("%s has a value that is no body control's", CONTROLS[k].name);
        g_complained = 1;
      }
      continue;                             /* left alone: it isn't held */
    }
    set[k].own_more = more;
    set[k].own_less = less;
    set[k].held = 1;
    log_text("%s, %s: own %.4f / %.4f", WHO_NAMES[g_who], CONTROLS[k].name, (double)more, (double)less);
  }
  if (memcmp(before, set, sizeof(before)) != 0 && save() != 0) {
    memcpy(set, before, sizeof(before));    /* without them on the disk nothing could be put back later */
    return 0;
  }
  return 1;
}

/* Brings the body to the settings. 0 when all is as it should be, 1 when not everything could be done yet. */
static int
apply(int change) {
  Setting *set = g_settings.set[g_who];
  int written = 0, left = 0, back = 0;      /* written: ours, back: the own ones */
  if (change && !take_own(set)) {
    left = 1;
  }
  for (int k = 0; k < CONTROL_COUNT; k++) {
    Setting *s = &set[k];
    const Place *p = &g_places[k];
    float more = s->own_more, less = s->own_less;
    int own = !g_settings.on || !used(g_who, k);
    if (!s->held || !p->more || (!own && !change)) {
      continue;
    }
    if (!own) {
      wanted(g_who, k, p->less != 0, &more, &less);
    }
    int a = put(p->more, more), b = p->less ? put(p->less, less) : 0;
    written += own ? 0 : (a > 0) + (b > 0);
    if (a < 0 || b < 0) {
      left = 1;
    } else if (own) {
      s->held = 0;
      back++;
    }
  }
  if (back) {
    log_text("%s: the own values of %d controls are back", WHO_NAMES[g_who], back);
    changed();
  }
  if (written && !g_wanted) {
    g_undone++;
    if (g_undone <= 100 || g_undone % 500 == 0) {
      log_text("applied by itself (%u): %d values of %s", g_undone, written, WHO_NAMES[g_who]);
    }
  }
  return left;
}

/* Is anything of this one's sliders not on the body now? */
static int
differs(void) {
  for (int k = 0; k < CONTROL_COUNT; k++) {
    const Setting *s = &g_settings.set[g_who][k];
    float more, less, v;
    if (!used(g_who, k) || !g_places[k].more) {
      continue;
    }
    if (!s->held) {
      return 1;
    }
    wanted(g_who, k, g_places[k].less != 0, &more, &less);
    if (value_at(g_places[k].more, &v) != 0 || bits(v) != bits(more) ||
        (g_places[k].less && (value_at(g_places[k].less, &v) != 0 || bits(v) != bits(less)))) {
      return 1;
    }
  }
  return 0;
}

static int
any_slider(void) {
  for (int k = 0; k < CONTROL_COUNT; k++) {
    if (used(g_who, k)) {
      return 1;
    }
  }
  return 0;
}

int
body_enter(uint64_t base) {
  uint8_t code[sizeof(PART_OF_CODE)];
  body_leave();
  g_base = base;
  if (get(base + PART_OF, code, sizeof(code)) != 0 || memcmp(code, PART_OF_CODE, sizeof(code)) != 0) {
    log_text("the function at %#x is not the one this was made for", PART_OF);
    return -1;
  }
  text_set(g_text, sizeof(g_text), "Looking at your character.");
  return 0;
}

void
body_leave(void) {
  memset(&g_route, 0, sizeof(g_route));
  g_who = NOBODY;
  g_wanted = 0;
}

/* A new body, or none: what is it? */
static void
meet(const Route *r) {
  Place places[CONTROL_COUNT];
  g_route = *r;
  g_since = clock_ms();
  g_who = NOBODY;
  g_complained = 0;
  for (int w = 0; w < WHO_COUNT; w++) {
    if (r->model == MODELS[w]) {
      g_who = w;
    }
  }
  if (g_who == NOBODY) {
    log_text("a character with model %016llx: left alone", (unsigned long long)r->model);
    return;
  }
  int found = find_places(r, places);
  log_text("playing %s: number %#x, %u values, %d of %d controls", WHO_NAMES[g_who], r->number, r->count, found, CONTROL_COUNT);
  if (found <= 0) {
    g_who = NOBODY;
    memset(&g_route, 0, sizeof(g_route));   /* looked at again next time */
    return;
  }
  memcpy(g_places, places, sizeof(places));
  for (int k = 0; k < CONTROL_COUNT; k++) {
    int8_t have = places[k].more != 0;
    if (g_settings.set[g_who][k].have != have) {
      g_settings.set[g_who][k].have = have;
      changed();
    }
  }
}

void
body_tick(void) {
  Route now;
  if (walk(&now) != 0) {
    if (g_route.ped) {
      log_text("no character with a body to change now");
    }
    int asked = g_wanted;
    body_leave();
    g_wanted = asked;
    text_set(g_text, sizeof(g_text), "Waiting for your character.");
    return;
  }
  if (!same_route(&now, &g_route)) {
    int before = g_who;
    meet(&now);
    if (before != NOBODY && g_who != before) {
      g_wanted = 0;                         /* what was asked for was for the other one */
    }
  }
  if (g_who == NOBODY) {
    text_set(g_text, sizeof(g_text), "You are not playing as Lucia or Jason now, so nothing is changed.");
    return;
  }
  const char *name = WHO_NAMES[g_who];
  if (clock_ms() - g_since >= STEADY_MS) {
    int left = apply(g_settings.on && (g_settings.keep || g_wanted));
    if (!left) {
      g_wanted = 0;
    }
    if (g_save_failed) {
      text_set(g_text, sizeof(g_text), "The settings could not be saved on the PS5, so new sliders are not used. Is its storage full?");
      return;
    }
    if (left) {
      text_set(g_text, sizeof(g_text), "Playing as %s. One moment.", name);
      return;
    }
  }
  if (!any_slider()) {
    text_set(g_text, sizeof(g_text), "Playing as %s, with %s own body.", name, g_who == LUCIA ? "her" : "his");
  } else if (!g_settings.on) {
    text_set(g_text, sizeof(g_text), "Playing as %s. The own body is shown. Press Reapply now for your sliders.", name);
  } else if (differs()) {
    text_set(g_text, sizeof(g_text), "Playing as %s. Your sliders are not on the body now. Press Reapply now.", name);
  } else {
    text_set(g_text, sizeof(g_text), "Playing as %s, with your sliders.", name);
  }
}

/* --- what the page asks for --- */

static int
known(int who) {
  return who >= 0 && who < WHO_COUNT;
}

/* The settings of `who` are new: they go on the body at once when it is the one played. */
static void
use(int who) {
  g_settings.on = 1;
  g_wanted |= who == g_who;
  changed();
}

int
body_set(int who, int control, int percent) {
  if (!known(who) || control < 0 || control >= CONTROL_COUNT || percent < least(control) || percent > 150) {
    return -1;
  }
  g_settings.set[who][control].slider = (int16_t)percent;
  use(who);
  return 0;
}

int
body_preset(int who, int preset) {
  const OwnPreset *own = presets_find(who, preset);
  if (!known(who) || (!own && (preset < 0 || preset >= PRESET_COUNT || PRESETS[preset].who != who))) {
    return -1;
  }
  for (int k = 0; k < CONTROL_COUNT; k++) {
    g_settings.set[who][k].slider = own ? own->slider[k] : PRESETS[preset].slider[k];
  }
  g_settings.plain[who] = own ? own->plain : PRESETS[preset].person == 2;
  use(who);
  return 0;
}

void
body_reset(int who) {
  if (known(who)) {
    g_settings.plain[who] = 0;
    for (int k = 0; k < CONTROL_COUNT; k++) {
      g_settings.set[who][k].slider = 0;
    }
    changed();                              /* the next tick puts back what is held */
  }
}

void
body_reapply(void) {
  g_settings.on = 1;
  g_wanted = 1;
  changed();
}

void
body_show_own(void) {
  g_settings.on = 0;
  g_wanted = 0;
  changed();
}

void
body_keep(int on) {
  g_settings.keep = on != 0;
  changed();
}

void
body_menu(int on) {
  g_settings.menu = on != 0;
  menu_mark(g_settings.menu);
  changed();
}

int
body_playing(void) {
  return g_who;
}

const char *
body_text(void) {
  return g_text;
}

int
body_pending(void) {
  return g_wanted;
}
