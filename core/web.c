#include "web.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "body.h"
#include "platform.h"
#include "presets.h"
#include "text.h"

#define REQUEST_CAP 4096
#define BODY_CAP 65536
#define MENU_MOST 56                        /* presets, of both together, in GTA Shortcuts 1.2 to 1.4 */
#define REQUEST_MS 1500                     /* for a whole request: the sliders wait meanwhile */

extern const char g_page[];

static int g_door = -1;
static char g_body[BODY_CAP];
static uint64_t g_menu_asked;                /* when GTA Shortcuts asked last, 0 for never */

int
web_open(int port) {
  struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(INADDR_ANY)};
  int one = 1;
  g_door = socket(AF_INET, SOCK_STREAM, 0);
  if (g_door < 0) {
    return -1;
  }
  setsockopt(g_door, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
  if (bind(g_door, (struct sockaddr *)&at, sizeof(at)) != 0 || listen(g_door, 8) != 0) {
    web_close();
    return -1;
  }
  return 0;
}

void
web_close(void) {
  if (g_door >= 0) {
    close(g_door);
  }
  g_door = -1;
}

static void
send_all(int s, const char *data, size_t len) {
  uint64_t end = clock_ms() + REQUEST_MS;
  while (len && clock_ms() < end) {
    ssize_t n = send(s, data, len, 0);
    if (n <= 0) {
      return;
    }
    data += n;
    len -= (size_t)n;
  }
}

static void
answer(int s, const char *status, const char *type, const char *body, size_t len) {
  char head[320];
  text_set(head, sizeof(head),
           "HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\nContent-Length: %zu\r\nCache-Control: no-store\r\n"
           "X-Frame-Options: DENY\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n",
           status, type, len);
  send_all(s, head, strlen(head));
  send_all(s, body, len);
}

/* For words that go into JSON; ours are plain ASCII, this keeps it valid whatever they are. */
static void
add_string(char *out, size_t cap, const char *text) {
  text_add(out, cap, "\"");
  for (; *text; text++) {
    if (*text == '"' || *text == '\\') {
      text_add(out, cap, "\\%c", *text);
    } else if (*text >= ' ' && *text < 0x7F) {
      text_add(out, cap, "%c", *text);
    }
  }
  text_add(out, cap, "\"");
}

static void
answer_controls(int s) {
  size_t cap = sizeof(g_body);
  text_set(g_body, cap, "{\"groups\":[");
  for (size_t i = 0; i < sizeof(GROUPS) / sizeof(GROUPS[0]); i++) {
    text_add(g_body, cap, "%s\"%s\"", i ? "," : "", GROUPS[i]);
  }
  text_add(g_body, cap, "],\"controls\":[");
  for (int k = 0; k < CONTROL_COUNT; k++) {
    text_add(g_body, cap, "%s{\"name\":\"%s\",\"group\":%d,\"least\":%d}", k ? "," : "", CONTROLS[k].name, CONTROLS[k].group,
             CONTROLS[k].less ? -100 : -50);
  }
  text_add(g_body, cap, "],\"presets\":[");
  for (int k = 0; k < PRESET_COUNT; k++) {
    text_add(g_body, cap, "%s{\"who\":%d,\"person\":%d,\"name\":\"%s\",\"about\":\"%s\",\"sliders\":[", k ? "," : "", PRESETS[k].who, PRESETS[k].person, PRESETS[k].name,
             PRESETS[k].about);
    for (int c = 0; c < CONTROL_COUNT; c++) {
      text_add(g_body, cap, "%s%d", c ? "," : "", PRESETS[k].slider[c]);
    }
    text_add(g_body, cap, "]}");
  }
  text_add(g_body, cap, "]}");
  answer(s, "200 OK", "application/json", g_body, strlen(g_body));
}

/* For the menu that GTA Shortcuts draws in the game: lines with tabs, which are easier to read there than JSON. */
static void
answer_menu(int s, const WebState *state) {
  size_t cap = sizeof(g_body);
  g_menu_asked = clock_ms();
  text_set(g_body, cap, "Body Sliders menu 1\nstate\t%d\t%d\t%d\t%d\n", g_settings.menu, state->world ? body_playing() : NOBODY,
           !g_settings.on, g_settings.keep);
  text_add(g_body, cap, "text\t%s\n", state->world ? body_text() : state->text);
  for (size_t i = 0; i < sizeof(GROUPS) / sizeof(GROUPS[0]); i++) {
    text_add(g_body, cap, "group\t%s\n", GROUPS[i]);
  }
  for (int k = 0; k < CONTROL_COUNT; k++) {
    text_add(g_body, cap, "control\t%d\t%d\t%s\n", CONTROLS[k].group, CONTROLS[k].less ? -100 : -50, CONTROLS[k].name);
  }
  for (int p = 0; p < PRESET_COUNT; p++) {
    text_add(g_body, cap, "preset\t%d\t%s\t", PRESETS[p].who, PRESETS[p].name);
    for (int k = 0; k < CONTROL_COUNT; k++) {
      text_add(g_body, cap, "%s%d", k ? " " : "", PRESETS[p].slider[k]);
    }
    text_add(g_body, cap, "\n");
  }
  /* Kinds of lines that GTA Shortcuts before 1.3 skips. */
  text_add(g_body, cap, "own-most\t%d\n", OWN_MOST);
  int lines = PRESET_COUNT;
  for (int w = 0; w < WHO_COUNT; w++) {
    /* The most GTA Shortcuts can take: with one more it would show no menu at all. The page has them all. */
    for (int i = 0; i < g_own_count[w] && lines < MENU_MOST; i++, lines++) {
      text_add(g_body, cap, "own\t%d\t%d\t%s\t", w, g_own[w][i].id, g_own[w][i].name);
      for (int k = 0; k < CONTROL_COUNT; k++) {
        text_add(g_body, cap, "%s%d", k ? " " : "", g_own[w][i].slider[k]);
      }
      text_add(g_body, cap, "\n");
    }
  }
  for (int w = 0; w < WHO_COUNT; w++) {
    text_add(g_body, cap, "sliders\t%d\t", w);
    for (int k = 0; k < CONTROL_COUNT; k++) {
      text_add(g_body, cap, "%s%d", k ? " " : "", g_settings.set[w][k].slider);
    }
    text_add(g_body, cap, "\nhave\t%d\t", w);
    for (int k = 0; k < CONTROL_COUNT; k++) {
      text_add(g_body, cap, "%s%d", k ? " " : "", g_settings.set[w][k].have);
    }
    text_add(g_body, cap, "\n");
  }
  text_add(g_body, cap, "end\n");
  answer(s, "200 OK", "text/plain", g_body, strlen(g_body));
}

static void
answer_state(int s, const WebState *state) {
  size_t cap = sizeof(g_body);
  text_set(g_body, cap, "{\"who\":%d,\"on\":%s,\"keep\":%s,\"menu\":%s,\"menuThere\":%s,\"text\":", state->world ? body_playing() : NOBODY,
           g_settings.on ? "true" : "false", g_settings.keep ? "true" : "false",
           g_settings.menu ? "true" : "false", g_menu_asked && clock_ms() - g_menu_asked < 10000 ? "true" : "false");
  add_string(g_body, cap, state->world ? body_text() : state->text);
  text_add(g_body, cap, ",\"plain\":[%d,%d],\"sliders\":[", g_settings.plain[LUCIA], g_settings.plain[JASON]);
  for (int w = 0; w < WHO_COUNT; w++) {
    for (int k = 0; k < CONTROL_COUNT; k++) {
      text_add(g_body, cap, "%s%d", k ? "," : w ? "],[" : "[", g_settings.set[w][k].slider);
    }
  }
  text_add(g_body, cap, "]],\"have\":[");
  for (int w = 0; w < WHO_COUNT; w++) {
    for (int k = 0; k < CONTROL_COUNT; k++) {
      text_add(g_body, cap, "%s%d", k ? "," : w ? "],[" : "[", g_settings.set[w][k].have);
    }
  }
  text_add(g_body, cap, "]],\"own\":[");
  for (int w = 0, some = 0; w < WHO_COUNT; w++) {
    for (int i = 0; i < g_own_count[w]; i++, some = 1) {
      text_add(g_body, cap, "%s{\"who\":%d,\"id\":%d,\"plain\":%d,\"name\":", some ? "," : "", w, g_own[w][i].id, g_own[w][i].plain);
      add_string(g_body, cap, g_own[w][i].name);
      text_add(g_body, cap, ",\"sliders\":[");
      for (int k = 0; k < CONTROL_COUNT; k++) {
        text_add(g_body, cap, "%s%d", k ? "," : "", g_own[w][i].slider[k]);
      }
      text_add(g_body, cap, "]}");
    }
  }
  text_add(g_body, cap, "]}");
  answer(s, "200 OK", "application/json", g_body, strlen(g_body));
}

static void
answer_result(int s, int bad, const char *text) {
  size_t cap = sizeof(g_body);
  text_set(g_body, cap, "{\"ok\":%s,\"text\":", bad ? "false" : "true");
  add_string(g_body, cap, text);
  text_add(g_body, cap, "}");
  answer(s, "200 OK", "application/json", g_body, strlen(g_body));
}

/* The last part of an address, with its %XX. 0, or -1 when it is none or too long. */
static int
decode(const char *in, char *out, size_t cap) {
  size_t n = 0;
  for (; *in; in++) {
    char c = *in;
    if (c == '%') {
      char two[3] = {in[1], in[1] ? in[2] : 0, 0};
      if (strspn(two, "0123456789abcdefABCDEF") != 2) {
        return -1;
      }
      c = (char)strtol(two, NULL, 16);
      in += 2;
    }
    if (!c || n + 1 >= cap) {
      return -1;
    }
    out[n++] = c;
  }
  out[n] = 0;
  return 0;
}

/* Does what a button or slider asks for. 0 with *said, 1 when it can't be done, -1 when there is no such button. */
static int
act(const char *path, const WebState *state, const char **said) {
  int who, what, percent, end = 0;
  char name[128];
  *said = "";
  if (sscanf(path, "/set/%d/%d/%d%n", &who, &what, &percent, &end) == 3 && !path[end]) {
    if (body_set(who, what, percent) == 0) {
      return 0;
    }
    *said = "There is no such slider.";
    return 1;
  }
  if (sscanf(path, "/preset/%d/%d%n", &who, &what, &end) == 2 && !path[end]) {
    if (body_preset(who, what) == 0) {
      return 0;
    }
    *said = "There is no such preset.";
    return 1;
  }
  if (sscanf(path, "/save/%d/%n", &who, &end) == 1 && end) {
    return decode(path + end, name, sizeof(name)) == 0 ? presets_save(who, name, said) : -1;
  }
  end = 0;
  if (sscanf(path, "/rename/%d/%d/%n", &who, &what, &end) == 2 && end) {
    return decode(path + end, name, sizeof(name)) == 0 ? presets_rename(who, what, name, said) : -1;
  }
  end = 0;
  if (sscanf(path, "/forget/%d/%d%n", &who, &what, &end) == 2 && end && !path[end]) {
    return presets_forget(who, what, said);
  }
  if (strcmp(path, "/reset/0") == 0 || strcmp(path, "/reset/1") == 0) {
    body_reset(path[7] - '0');
    return 0;
  }
  if (strcmp(path, "/keep/on") == 0 || strcmp(path, "/keep/off") == 0) {
    body_keep(path[7] == 'n');
    return 0;
  }
  if (strcmp(path, "/menu/on") == 0 || strcmp(path, "/menu/off") == 0) {
    body_menu(path[7] == 'n');
    return 0;
  }
  if (strcmp(path, "/own") == 0) {
    body_show_own();
    return 0;
  }
  if (strcmp(path, "/reapply") == 0) {
    if (!state->world || body_playing() == NOBODY) {
      *said = state->world ? body_text() : state->text;
      return 1;
    }
    body_reapply();
    return 0;
  }
  return -1;
}

static void
answer_log(int s, const char *path) {
  FILE *f = fopen(path, "r");
  size_t n = 0;
  if (f) {
    /* its end, when it is long */
    if (fseek(f, 0, SEEK_END) == 0 && ftell(f) > (long)sizeof(g_body)) {
      fseek(f, -(long)sizeof(g_body), SEEK_END);
    } else {
      rewind(f);
    }
    n = fread(g_body, 1, sizeof(g_body), f);
    fclose(f);
  }
  answer(s, "200 OK", "text/plain", g_body, n);
}

/* The whole head of a request, 0 or -1. Requests here have no body. */
static int
read_request(int s, char *text, size_t cap) {
  uint64_t end = clock_ms() + REQUEST_MS;
  size_t have = 0;
  while (have + 1 < cap && clock_ms() < end) {
    ssize_t n = recv(s, text + have, cap - 1 - have, 0);
    if (n <= 0) {
      return -1;
    }
    have += (size_t)n;
    text[have] = 0;
    if (strstr(text, "\r\n\r\n")) {
      return 0;
    }
  }
  return -1;
}

/* The value of a header, or "". */
static void
header(const char *request, const char *name, char *out, size_t cap) {
  size_t len = strlen(name);
  out[0] = 0;
  for (const char *line = strstr(request, "\r\n"); line; line = strstr(line, "\r\n")) {
    line += 2;
    if (strncasecmp(line, name, len) == 0 && line[len] == ':') {
      line += len + 1;
      line += strspn(line, " ");
      text_set(out, cap, "%.*s", (int)strcspn(line, "\r\n"), line);
      return;
    }
  }
}

static int
handle(int s, const WebState *state) {
  static char request[REQUEST_CAP];
  char value[64], *path, *end;
  const char *said;
  int bad;
  if (read_request(s, request, sizeof(request)) != 0) {
    return 0;
  }
  /* Only by the console's number: a name could be a web site's that was pointed here. */
  header(request, "Host", value, sizeof(value));
  if (!value[0] || strspn(value, "0123456789.:") != strlen(value)) {
    answer(s, "403 Forbidden", "text/plain", "", 0);
    return 0;
  }
  int post = strncmp(request, "POST ", 5) == 0;
  if (!post && strncmp(request, "GET ", 4) != 0) {
    answer(s, "405 Method Not Allowed", "text/plain", "", 0);
    return 0;
  }
  if (post) {
    /* Another site's page can't send this header along. */
    header(request, "X-Body-Sliders", value, sizeof(value));
    if (strcmp(value, "1") != 0) {
      answer(s, "403 Forbidden", "text/plain", "", 0);
      return 0;
    }
  }
  path = request + (post ? 5 : 4);
  end = path + strcspn(path, " \r\n");
  *end = 0;
  if (!post && strcmp(path, "/") == 0) {
    answer(s, "200 OK", "text/html", g_page, strlen(g_page));
  } else if (!post && strcmp(path, "/state") == 0) {
    answer_state(s, state);
  } else if (!post && strcmp(path, "/log") == 0) {
    answer_log(s, state->log_path);
  } else if (!post && strcmp(path, "/controls") == 0) {
    answer_controls(s);
  } else if (!post && strcmp(path, "/menu") == 0) {
    answer_menu(s, state);
  } else if (post && strcmp(path, "/stop") == 0) {
    answer_result(s, 0, "GTA Sliders has stopped. What is on the body now stays until the game makes it anew.");
    return 1;
  } else if (post && (bad = act(path, state, &said)) >= 0) {
    answer_result(s, bad, said);
  } else {
    answer(s, "404 Not Found", "text/plain", "", 0);
  }
  return 0;
}

int
web_serve(const WebState *state, int ms) {
  struct pollfd ready = {.fd = g_door, .events = POLLIN};
  if (poll(&ready, 1, ms) <= 0) {
    return 0;
  }
  int s = accept(g_door, NULL, NULL);
  if (s < 0) {
    return 0;
  }
  struct timeval limit = {0, 400000};
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
  int stop = handle(s, state);
  shutdown(s, SHUT_WR);
  close(s);
  return stop;
}
