/* The page with the sliders, for a phone or computer on the same network. */
#ifndef WEB_H
#define WEB_H

/* What the answer to one request is made from; ps5/main.c fills it. */
typedef struct {
  int world;                /* the player is in the world */
  const char *text;         /* what to say when it is not */
  const char *log_path;
} WebState;

/* Opens the door. 0, or -1. */
int web_open(int port);
/* Waits up to ms for a visitor and answers one request. 1 when someone asked the program to stop, else 0. */
int web_serve(const WebState *state, int ms);
void web_close(void);
#endif
