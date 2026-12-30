/* GTA Sliders for GTA VI 01.003.001 on PS5: sliders for the bodies of Lucia and Jason, on a web page that this program
 * serves on port 9897.
 *
 * It waits for the game, checks that it is the version it knows, and goes on until "Stop" is pressed on the page or a
 * newer copy is started. It hooks nothing: it writes the body values of the character, and those only. The settings and
 * the log are in /data/body-sliders, the log also on the page. */
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/user.h>
#include <time.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#include "body.h"
#include "platform.h"
#include "presets.h"
#include "text.h"
#include "web.h"

#define VERSION "8"
#define DIR "/data/body-sliders" /* the old name, so that nobody loses their sliders */
#define LOG_PATH DIR "/log.txt"
#define OLD_LOG_PATH DIR "/log-before.txt"
#define SETTINGS_PATH DIR "/settings.txt"
#define SETTINGS_NEW DIR "/settings.new"
#define SETTINGS_BAD DIR "/settings-damaged.txt"
#define PRESETS_PATH DIR "/presets.txt"
#define PRESETS_NEW DIR "/presets.new"
#define PRESETS_BAD DIR "/presets-damaged.txt"
#define MENU_MARK DIR "/menu-on"
#define PORT 9897
#define TAKEOVER_MS 10000
#define SETTLE_MS 5000                      /* the world is there: let the save load to its end */
#define LOOK_MS 1000
#define TICK_MS 300
#define SERVE_MS 100
#define MOST_LINES 5000

typedef struct {
  char unused[45];
  char message[3075];
} notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);

typedef enum { NO_GAME, NO_WORLD, IN_WORLD, REFUSED } Where;

static const char *const TITLES[] = {"PPSA38500", "PPSA01547", "PPSA29660"};
static FILE *g_log;
static pid_t g_pid = -1;
static uint64_t g_base;
static const char *g_title;
static WebState g_web = {0, "GTA VI is not running. Start it and load your save.", LOG_PATH};

/* On the disk line by line, so a crash of the console still leaves what came before it. */
void
log_text(const char *fmt, ...) {
  static unsigned lines;
  if (!g_log || lines > MOST_LINES) {
    return;
  }
  uint64_t t = clock_ms();
  fprintf(g_log, "%llu.%03u ", (unsigned long long)(t / 1000), (unsigned)(t % 1000));
  va_list ap;
  va_start(ap, fmt);
  vfprintf(g_log, ++lines > MOST_LINES ? "the log is full" : fmt, ap);
  va_end(ap);
  fputc('\n', g_log);
  fflush(g_log);
  fsync(fileno(g_log));
}

static void notify(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void
notify(const char *fmt, ...) {
  static notify_request_t request;
  va_list ap;
  memset(&request, 0, sizeof(request));
  va_start(ap, fmt);
  vsnprintf(request.message, sizeof(request.message), fmt, ap);
  va_end(ap);
  log_text("on screen: %s", request.message);
  sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}

int
target_read(uint64_t addr, void *buf, size_t len) {
  return mdbg_copyout(g_pid, (intptr_t)addr, buf, len) == 0 ? 0 : -1;
}

pid_t
target_pid(void) {
  return g_pid;
}

uint64_t
clock_ms(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

static int
write_file(const char *path, const char *fresh, const char *text, size_t len) {
  int f = open(fresh, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (f < 0) {
    return -1;
  }
  int bad = write(f, text, len) != (ssize_t)len;
  bad |= fsync(f) != 0;
  bad |= close(f) != 0;
  return bad || rename(fresh, path) != 0 ? -1 : 0;
}

static long
read_file(const char *path, char *text, size_t cap) {
  FILE *f = fopen(path, "r");
  if (!f) {
    return -1;
  }
  size_t n = fread(text, 1, cap, f);
  fclose(f);
  return (long)n;
}

int
settings_write(const char *text, size_t len) {
  return write_file(SETTINGS_PATH, SETTINGS_NEW, text, len);
}

long
settings_read(char *text, size_t cap) {
  return read_file(SETTINGS_PATH, text, cap);
}

void
settings_set_aside(void) {
  rename(SETTINGS_PATH, SETTINGS_BAD);
}

int
presets_write(const char *text, size_t len) {
  return write_file(PRESETS_PATH, PRESETS_NEW, text, len);
}

long
presets_read(char *text, size_t cap) {
  return read_file(PRESETS_PATH, text, cap);
}

void
presets_set_aside(void) {
  rename(PRESETS_PATH, PRESETS_BAD);
}

static const char *
gta_title(pid_t pid) {
  uint8_t info[0x200] = {0};
  if (sceKernelGetAppInfo(pid, info) != 0) {
    return NULL;
  }
  for (size_t t = 0; t < sizeof(TITLES) / sizeof(TITLES[0]); t++) {
    for (int i = 0; i < 0x80; i++) {
      if (memcmp(info + i, TITLES[t], 9) == 0) {
        return TITLES[t];
      }
    }
  }
  return NULL;
}

/* GTA VI's process, or -1. */
static pid_t
find_game(void) {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
  size_t len = 0;
  pid_t found = -1;
  if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0 || len == 0) {
    return -1;
  }
  len += len / 4;
  uint8_t *all = malloc(len);
  if (all && sysctl(mib, 4, all, &len, NULL, 0) == 0) {
    for (size_t at = 0; at + sizeof(struct kinfo_proc) <= len;) {
      struct kinfo_proc *p = (struct kinfo_proc *)(all + at);
      if (p->ki_structsize < (int)sizeof(*p)) {
        break;
      }
      const char *title = strcmp(p->ki_comm, "eboot.bin") == 0 ? gta_title(p->ki_pid) : NULL;
      if (title) {
        found = p->ki_pid;
        g_title = title;
      }
      at += (size_t)p->ki_structsize;
    }
  }
  free(all);
  return found;
}

static uint64_t
game_base(void) {
  uint32_t handle = 0;
  if (kernel_dynlib_handle(g_pid, "eboot.bin", &handle) != 0) {
    return 0;
  }
  intptr_t base = kernel_dynlib_mapbase_addr(g_pid, handle);
  return base > 0 ? (uint64_t)base : 0;
}

static void
say_installed_version(void) {
  static const char *const PLACES[] = {"/user/appmeta/%s/param.json", "/system_data/priv/appmeta/%s/param.json"};
  static char text[0x10000];
  for (int i = 0; i < 2; i++) {
    char path[128];
    snprintf(path, sizeof(path), PLACES[i], g_title);
    FILE *f = fopen(path, "r");
    if (!f) {
      continue;
    }
    text[fread(text, 1, sizeof(text) - 1, f)] = 0;
    fclose(f);
    char *at = strstr(text, "\"contentVersion\"");
    if (at) {
      log_text("installed: %.*s", (int)strcspn(at, ",\r\n}"), at);
      return;
    }
  }
  log_text("installed version: not found");
}

static int
ask_older_copy(void) {
  static const char ASK[] = "POST /stop HTTP/1.1\r\nHost: 127.0.0.1\r\nX-Body-Sliders: 1\r\n\r\n";
  struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  struct timeval limit = {5, 0};
  char said[1024];
  size_t have = 0;
  int s = socket(AF_INET, SOCK_STREAM, 0);
  said[0] = 0;
  if (s < 0) {
    return 0;
  }
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
  if (connect(s, (struct sockaddr *)&at, sizeof(at)) == 0 && send(s, ASK, sizeof(ASK) - 1, 0) > 0) {
    ssize_t n;
    while (have + 1 < sizeof(said) && (n = recv(s, said + have, sizeof(said) - 1 - have, 0)) > 0) {
      have += (size_t)n;
      said[have] = 0;
    }
  }
  close(s);
  return strstr(said, "\"ok\":false") != NULL;
}

static void
own_address(char out[INET_ADDRSTRLEN]) {
  struct ifaddrs *all, *one;
  out[0] = 0;
  if (getifaddrs(&all) != 0) {
    return;
  }
  for (one = all; one; one = one->ifa_next) {
    if (one->ifa_addr && one->ifa_addr->sa_family == AF_INET && !(one->ifa_flags & IFF_LOOPBACK) && (one->ifa_flags & IFF_UP)) {
      struct sockaddr_in *in = (struct sockaddr_in *)(void *)one->ifa_addr;
      if (in->sin_addr.s_addr && inet_ntop(AF_INET, &in->sin_addr, out, INET_ADDRSTRLEN)) {
        break;
      }
    }
  }
  freeifaddrs(all);
}

void
menu_mark(int on) {
  int f = on ? open(MENU_MARK, O_WRONLY | O_CREAT, 0666) : -1;
  if (f >= 0) {
    close(f);
  }
  if (!on) {
    unlink(MENU_MARK);
  }
}

/* One copy at a time: an older one is asked to stop. */
static int
take_the_door(void) {
  uint64_t end = clock_ms() + TAKEOVER_MS;
  while (web_open(PORT) != 0) {
    if (clock_ms() >= end) {
      notify("GTA Sliders could not start: port %d is in use.", PORT);
      return -1;
    }
    ask_older_copy();
    usleep(500000);
  }
  return 0;
}

static void
tell_ready(void) {
  char address[INET_ADDRSTRLEN];
  own_address(address);
  if (address[0]) {
    notify("GTA Sliders is ready. On your phone or computer, open http://%s:%d", address, PORT);
  } else {
    notify("GTA Sliders is ready. On your phone or computer, open the PS5's address with :%d behind it.", PORT);
  }
}

static Where
enter_world(void) {
  static int told;
  if (body_enter(g_base) != 0) {
    g_web.text = "Stopped: this version of GTA VI is not 01.003.001, the only one this was made for.";
    notify("GTA Sliders: this version of GTA VI is not the one it was made for. Nothing was changed.");
    return REFUSED;
  }
  log_text("in the world");
  g_web.world = 1;
  if (!told) {
    tell_ready();
    told = 1;
  }
  return IN_WORLD;
}

static void
leave_world(void) {
  body_leave();
  g_web.world = 0;
}

/* Once a second: is the game still there, and where is it? */
static Where
look(Where now, uint64_t *seen) {
  pid_t before = g_pid;
  g_pid = find_game();
  if (g_pid <= 0 || g_pid != before) {
    if (now != NO_GAME) {
      log_text("the game closed");
    }
    leave_world();
    g_base = 0;
    g_web.text = "GTA VI is not running. Start it and load your save.";
    *seen = 0;
    now = NO_GAME;
    if (g_pid <= 0) {
      return now;
    }
  }
  if (now == REFUSED) {
    return now;
  }
  if (now == NO_GAME) {
    g_base = game_base();
    if (!g_base) {
      return now;
    }
    log_text("GTA VI: %s, pid %d, base %#llx", g_title, (int)g_pid, (unsigned long long)g_base);
    say_installed_version();
    g_web.text = "Waiting until you are in the world with your save loaded.";
    now = NO_WORLD;
  }
  if (!body_world_ready(g_base)) {
    if (now == IN_WORLD) {
      log_text("out of the world");         /* another save is loading, or the main menu */
      leave_world();
      g_web.text = "Waiting until you are in the world with your save loaded.";
    }
    *seen = 0;
    return NO_WORLD;
  }
  if (now == NO_WORLD) {
    if (!*seen) {
      *seen = clock_ms();
    }
    return clock_ms() - *seen >= SETTLE_MS ? enter_world() : NO_WORLD;
  }
  return now;
}

int
main(void) {
  uint64_t next = 0, tick = 0, seen = 0;
  Where where = NO_GAME;
  int stop = 0;
  syscall(SYS_thr_set_name, -1, "gta-sliders.elf");
  signal(SIGPIPE, SIG_IGN);
  mkdir(DIR, 0777);
  if (take_the_door() != 0) {
    return 1;
  }
  rename(LOG_PATH, OLD_LOG_PATH);
  g_log = fopen(LOG_PATH, "w");
  log_text("GTA Sliders " VERSION ", firmware %#x", kernel_get_fw_version());
  body_load();
  presets_load();
  menu_mark(g_settings.menu);
  if (find_game() <= 0) {
    notify("GTA Sliders is waiting for GTA VI. Start it and load your save.");
  }
  while (!stop) {
    if (clock_ms() >= next) {
      where = look(where, &seen);
      next = clock_ms() + LOOK_MS;
    }
    if (where == IN_WORLD && (body_pending() || clock_ms() >= tick)) {
      body_tick();
      tick = clock_ms() + TICK_MS;
    }
    body_save_due(0);
    stop = web_serve(&g_web, SERVE_MS);
  }
  web_close();
  if (where == IN_WORLD) {
    body_tick();                            /* what was asked for just before the stop */
  }
  body_save_due(1);
  notify("GTA Sliders has stopped.");
  if (g_log) {
    fclose(g_log);
  }
  return 0;
}
