#include "presets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "platform.h"
#include "text.h"

#define HEAD "GTA Sliders presets 1"
#define FILE_CAP 16384

OwnPreset g_own[WHO_COUNT][OWN_MOST];
int g_own_count[WHO_COUNT];

static int g_next_id = PRESET_COUNT;
static char g_said[160];

static int
known(int who) {
  return who >= 0 && who < WHO_COUNT;
}

/* The name without spaces around it. 0, or -1 when it can't be one. */
static int
clean_name(const char *name, char out[OWN_NAME]) {
  name += strspn(name, " ");
  size_t len = strlen(name);
  while (len && name[len - 1] == ' ') {
    len--;
  }
  if (!len || len >= OWN_NAME) {
    return -1;
  }
  for (size_t i = 0; i < len; i++) {
    if (name[i] < ' ' || name[i] > '~') {
      return -1;
    }
  }
  memcpy(out, name, len);
  out[len] = 0;
  return 0;
}

static int
built_in(int who, const char *name) {
  for (int p = 0; p < PRESET_COUNT; p++) {
    if (PRESETS[p].who == who && strcasecmp(PRESETS[p].name, name) == 0) {
      return 1;
    }
  }
  return 0;
}

static OwnPreset *
named(int who, const char *name) {
  for (int i = 0; i < g_own_count[who]; i++) {
    if (strcasecmp(g_own[who][i].name, name) == 0) {
      return &g_own[who][i];
    }
  }
  return NULL;
}

/* --- the file --- */

static int
write_all(void) {
  static char text[FILE_CAP];
  text_set(text, sizeof(text), HEAD "\n");
  for (int w = 0; w < WHO_COUNT; w++) {
    for (int i = 0; i < g_own_count[w]; i++) {
      text_add(text, sizeof(text), "%d\t%s\t", w, g_own[w][i].name);
      for (int k = 0; k < CONTROL_COUNT; k++) {
        text_add(text, sizeof(text), "%s%d", k ? " " : "", g_own[w][i].slider[k]);
      }
      text_add(text, sizeof(text), g_own[w][i].plain ? "\tplain\n" : "\n");   /* which versions before 7 don't know */
    }
  }
  text_add(text, sizeof(text), "end\n");
  return presets_write(text, strlen(text));
}

static int
load_line(char *line) {
  char *name = strchr(line, '\t'), *numbers = name ? strchr(name + 1, '\t') : NULL, *end;
  if (!numbers || name != line + 1 || (line[0] != '0' && line[0] != '1')) {
    return -1;
  }
  int who = line[0] - '0';
  *numbers++ = 0;
  char *plain = strchr(numbers, '\t');
  if (plain && strcmp(plain, "\tplain") != 0) {
    return -1;
  }
  if (plain) {
    *plain = 0;
  }
  if (g_own_count[who] >= OWN_MOST) {
    return -1;
  }
  OwnPreset *p = &g_own[who][g_own_count[who]];
  if (clean_name(name + 1, p->name) != 0 || named(who, p->name)) {
    return -1;
  }
  for (int k = 0; k < CONTROL_COUNT; k++) {
    long v = strtol(numbers, &end, 10);
    if (end == numbers || *end != (k + 1 < CONTROL_COUNT ? ' ' : 0) || v < (CONTROLS[k].less ? -100 : -50) || v > 150) {
      return -1;
    }
    p->slider[k] = (int16_t)v;
    numbers = end + 1;
  }
  p->plain = plain != NULL;
  p->id = g_next_id++;
  g_own_count[who]++;
  return 0;
}

void
presets_load(void) {
  static char text[FILE_CAP];
  memset(g_own_count, 0, sizeof(g_own_count));
  long n = presets_read(text, sizeof(text) - 1);
  if (n < 0) {
    return;
  }
  text[n] = 0;
  char *rest = NULL, *line = strtok_r(text, "\n", &rest);
  int bad = !line || strcmp(line, HEAD) != 0, ended = 0;
  while (!bad && !ended && (line = strtok_r(NULL, "\n", &rest)) != NULL) {
    ended = strcmp(line, "end") == 0;
    bad = !ended && load_line(line) != 0;
  }
  if (bad || !ended) {
    log_text("the file with your own presets is damaged: starting without them");
    memset(g_own_count, 0, sizeof(g_own_count));
    presets_set_aside();
    return;
  }
  log_text("own presets: %d for Lucia, %d for Jason", g_own_count[LUCIA], g_own_count[JASON]);
}

/* --- what the page and the menu ask for --- */

static int
no(const char **said, const char *why) {
  *said = why;
  return 1;
}

/* Writes the file. When that fails, `who`'s presets are again what they were. */
static int
keep_or_undo(int who, const OwnPreset *before, int count, const char **said) {
  if (write_all() == 0) {
    log_text("%s", *said);
    return 0;
  }
  memcpy(g_own[who], before, sizeof(g_own[who]));
  g_own_count[who] = count;
  log_text("the own presets could not be saved");
  return no(said, "It could not be saved on the PS5. Is its storage full?");
}

const OwnPreset *
presets_find(int who, int id) {
  for (int i = 0; known(who) && i < g_own_count[who]; i++) {
    if (g_own[who][i].id == id) {
      return &g_own[who][i];
    }
  }
  return NULL;
}

int
presets_save(int who, const char *name, const char **said) {
  static OwnPreset before[OWN_MOST];
  char clean[OWN_NAME];
  int moved = 0;
  if (!known(who)) {
    return no(said, "There is no such character.");
  }
  for (int k = 0; k < CONTROL_COUNT; k++) {
    moved |= g_settings.set[who][k].slider != 0;
  }
  if (!moved) {
    return no(said, "All sliders are at 0%. Move one first.");
  }
  if (!name[0]) {
    int n = 1;
    do {
      text_set(clean, sizeof(clean), "My preset %d", n++);
    } while (named(who, clean));
  } else if (clean_name(name, clean) != 0) {
    return no(said, "A name can have up to 24 plain letters, digits and signs.");
  }
  if (built_in(who, clean)) {
    return no(said, "A built-in preset has that name. Choose another one.");
  }
  OwnPreset *p = named(who, clean);
  int count = g_own_count[who], again = p != NULL;
  if (!p && count >= OWN_MOST) {
    return no(said, "There is room for 12 presets of your own for each character. Delete one first.");
  }
  memcpy(before, g_own[who], sizeof(before));
  if (!p) {
    p = &g_own[who][g_own_count[who]++];
    p->id = g_next_id++;
  }
  text_set(p->name, sizeof(p->name), "%s", clean);
  p->plain = g_settings.plain[who];
  for (int k = 0; k < CONTROL_COUNT; k++) {
    p->slider[k] = g_settings.set[who][k].slider;
  }
  text_set(g_said, sizeof(g_said), again ? "%s's preset %s is replaced." : "Saved as %s's preset %s.", WHO_NAMES[who], clean);
  *said = g_said;
  return keep_or_undo(who, before, count, said);
}

int
presets_rename(int who, int id, const char *name, const char **said) {
  static OwnPreset before[OWN_MOST];
  char clean[OWN_NAME];
  OwnPreset *p = (OwnPreset *)presets_find(who, id), *other;
  if (!p) {
    return no(said, "There is no such preset.");
  }
  if (clean_name(name, clean) != 0) {
    return no(said, "A name can have up to 24 plain letters, digits and signs.");
  }
  other = named(who, clean);
  if (built_in(who, clean) || (other && other != p)) {
    return no(said, "Another preset has that name. Choose another one.");
  }
  memcpy(before, g_own[who], sizeof(before));
  text_set(g_said, sizeof(g_said), "%s is now called %s.", p->name, clean);
  text_set(p->name, sizeof(p->name), "%s", clean);
  *said = g_said;
  return keep_or_undo(who, before, g_own_count[who], said);
}

int
presets_forget(int who, int id, const char **said) {
  static OwnPreset before[OWN_MOST];
  const OwnPreset *p = presets_find(who, id);
  if (!p) {
    return no(said, "There is no such preset.");
  }
  int at = (int)(p - g_own[who]), count = g_own_count[who];
  memcpy(before, g_own[who], sizeof(before));
  text_set(g_said, sizeof(g_said), "%s is deleted. The sliders stay as they are.", p->name);
  memmove(&g_own[who][at], &g_own[who][at + 1], (size_t)(count - at - 1) * sizeof(OwnPreset));
  g_own_count[who]--;
  *said = g_said;
  return keep_or_undo(who, before, count, said);
}
