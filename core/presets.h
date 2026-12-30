/* The person's own presets, for Lucia and Jason apart: sliders with a name, in a file of their own. */
#ifndef PRESETS_H
#define PRESETS_H
#include "body.h"

#define OWN_MOST 12                         /* for each of the two */
#define OWN_NAME 25                         /* with the 0 at the end */

typedef struct {
  int id;                                   /* past the built-in ones, and never used twice while the program runs */
  char name[OWN_NAME];
  int plain;                                /* as in Settings */
  int16_t slider[CONTROL_COUNT];
} OwnPreset;

extern OwnPreset g_own[WHO_COUNT][OWN_MOST];
extern int g_own_count[WHO_COUNT];

void presets_load(void);
const OwnPreset *presets_find(int who, int id);      /* or NULL */
/* Each returns 0 with the words for it in *said, or 1 when it can't be done, with the reason. Saved at once. */
int presets_save(int who, const char *name, const char **said);   /* the sliders as they are; "" picks a name */
int presets_rename(int who, int id, const char *name, const char **said);
int presets_forget(int who, int id, const char **said);
#endif
