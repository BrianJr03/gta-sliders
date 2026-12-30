/* The body sliders of Lucia and Jason: what they are set to, and holding the game's controls to it. */
#ifndef BODY_H
#define BODY_H
#include <stdint.h>

#include "controls.h"

enum { LUCIA, JASON, WHO_COUNT, NOBODY = -1 };

typedef struct {
  int16_t slider;                           /* -100..150 percent; -50..150 without a less input */
  int8_t have;                              /* does this body have it: 1, 0, -1 not seen yet */
  uint8_t held;                             /* the game may have our value: own_* are the ones to put back */
  float own_more, own_less;
} Setting;

typedef struct {
  int on;                                   /* 0: the own bodies are shown, the sliders are kept */
  int keep;                                 /* apply again by itself: after a load, a switch, a scene */
  int menu;                                 /* the menu in the game, which GTA Shortcuts draws, may be opened */
  int plain[WHO_COUNT];                     /* the sliders are not on top of the own body: 0 is an average one */
  Setting set[WHO_COUNT][CONTROL_COUNT];
} Settings;

extern Settings g_settings;
extern const char *const WHO_NAMES[WHO_COUNT];

void body_load(void);                       /* the settings file, at the start */
void body_save_due(int now);                /* saves changes a moment after the last one, or now */

/* The game is there, with the player in the world. -1 when it isn't the version this was made for. */
int body_enter(uint64_t base);
void body_leave(void);                      /* the game or the world is gone */
int body_world_ready(uint64_t base);
void body_tick(void);                       /* every now and then: looks, and writes what has to be written */

int body_set(int who, int control, int percent);     /* 0 or -1 */
int body_preset(int who, int preset);       /* a built-in one, or the id of an own one */
void body_reset(int who);
void body_reapply(void);
void body_show_own(void);
void body_keep(int on);
void body_menu(int on);

int body_playing(void);                     /* LUCIA, JASON or NOBODY */
const char *body_text(void);                /* how things are, one or two sentences */
int body_pending(void);                     /* something was asked for and isn't done yet */
#endif
