#include "games.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mount.h>
#include <sys/stat.h>

struct game { char *title, *path; };

static const struct sys {
    const char *name, *dir, *core, *exts;           /* exts: space separated, lower case, with dot */
} SYSTEMS[] = {
    {"Nintendo Entertainment System", "nes", "fceumm_libretro.so", ".nes .fds .unf .unif .zip"},
};
#define NSYS ((int)(sizeof SYSTEMS / sizeof SYSTEMS[0]))

static struct { struct game *g; int n; } LIST[NSYS];
static int MOUNTED;
static const char *PROBLEM = "SHARE NOT FOUND";
static char ROOT[256] = "/share";
static char LOG[300];
static char P_ARGV[6][600];
static char *ARGV[7];

/* ---- mounting --------------------------------------------------------- */

/* The kernel exposes GPT partition names in /sys/class/block/<dev>/uevent as PARTNAME=<name>. */
static int find_share_dev(char *dev, size_t len)
{
    DIR *d = opendir("/sys/class/block");
    if (!d) return 0;
    struct dirent *e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char path[300], line[200];
        snprintf(path, sizeof path, "/sys/class/block/%.200s/uevent", e->d_name);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        while (fgets(line, sizeof line, f)) {
            if (strncasecmp(line, "PARTNAME=SHARE", 14) == 0 && (line[14] == '\n' || !line[14])) {
                snprintf(dev, len, "/dev/%.200s", e->d_name);
                found = 1;
                break;
            }
        }
        fclose(f);
    }
    closedir(d);
    return found;
}

static void mount_share(void)
{
    const char *env = getenv("RGOS_SHARE");             /* host testing: use a plain folder */
    if (env && *env) {
        snprintf(ROOT, sizeof ROOT, "%s", env);
        MOUNTED = 1;
        return;
    }
    if (MOUNTED) return;
    char dev[260];
    if (!find_share_dev(dev, sizeof dev)) { PROBLEM = "SHARE NOT FOUND"; return; }
    mkdir(ROOT, 0755);
    static const char *const FS[] = {"vfat", "exfat", "ext4", 0};
    for (int i = 0; FS[i]; i++)
        if (mount(dev, ROOT, FS[i], MS_NOATIME, NULL) == 0) { MOUNTED = 1; return; }
    PROBLEM = "SHARE CANNOT BE MOUNTED";
}

/* The folders RetroArch (see overlay/etc/retroarch.cfg) and the ROM scan expect. */
static void make_share_dirs(void)
{
    static const char *const D[] = {"roms", "saves", "states", "bios", "screenshots", 0};
    char p[300];
    for (int i = 0; D[i]; i++) {
        snprintf(p, sizeof p, "%s/%s", ROOT, D[i]);
        mkdir(p, 0755);
    }
    for (int s = 0; s < NSYS; s++) {
        snprintf(p, sizeof p, "%s/roms/%s", ROOT, SYSTEMS[s].dir);
        mkdir(p, 0755);
    }
}

/* ---- scanning --------------------------------------------------------- */

static int has_ext(const char *name, const char *exts)
{
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    size_t n = strlen(dot);
    for (const char *p = exts; *p;) {
        while (*p == ' ') p++;
        const char *q = p;
        while (*q && *q != ' ') q++;
        if ((size_t)(q - p) == n && strncasecmp(dot, p, n) == 0) return 1;
        p = q;
    }
    return 0;
}

/* "Super Mario Bros. (USA) [!].nes" -> "Super Mario Bros." */
static char *make_title(const char *file)
{
    char *t = strdup(file);
    if (!t) return 0;
    char *dot = strrchr(t, '.');
    if (dot) *dot = 0;
    char *w = t;
    int depth = 0;
    for (const char *r = t; *r; r++) {
        if (*r == '(' || *r == '[') depth++;
        else if ((*r == ')' || *r == ']') && depth) depth--;
        else if (!depth) *w++ = *r;
    }
    *w = 0;
    while (w > t && w[-1] == ' ') *--w = 0;              /* trim */
    if (!*t) { free(t); t = strdup(file); }
    return t;
}

static int by_title(const void *a, const void *b)
{
    const struct game *x = a, *y = b;
    int c = strcasecmp(x->title, y->title);
    return c ? c : strcmp(x->path, y->path);
}

static void free_list(int s)
{
    for (int i = 0; i < LIST[s].n; i++) { free(LIST[s].g[i].title); free(LIST[s].g[i].path); }
    free(LIST[s].g);
    LIST[s].g = 0;
    LIST[s].n = 0;
}

static void scan_system(int s)
{
    free_list(s);
    char dir[300];
    snprintf(dir, sizeof dir, "%s/roms/%s", ROOT, SYSTEMS[s].dir);
    DIR *d = opendir(dir);
    if (!d) return;
    int cap = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || !has_ext(e->d_name, SYSTEMS[s].exts)) continue;   /* also skips macOS ._ files */
        char path[600];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(path, &st) || !S_ISREG(st.st_mode)) continue;
        if (LIST[s].n == cap) {
            cap = cap ? cap * 2 : 64;
            struct game *g = realloc(LIST[s].g, (size_t)cap * sizeof *g);
            if (!g) break;
            LIST[s].g = g;
        }
        struct game *g = &LIST[s].g[LIST[s].n];
        g->title = make_title(e->d_name);
        g->path = strdup(path);
        if (!g->title || !g->path) { free(g->title); free(g->path); break; }
        LIST[s].n++;
    }
    closedir(d);
    qsort(LIST[s].g, (size_t)LIST[s].n, sizeof *LIST[s].g, by_title);
}

void games_refresh(void)
{
    mount_share();
    if (MOUNTED) make_share_dirs();
    for (int s = 0; s < NSYS; s++) {
        if (MOUNTED) scan_system(s); else free_list(s);
    }
}

/* ---- queries ---------------------------------------------------------- */

const char *games_problem(void) { return MOUNTED ? NULL : PROBLEM; }
int games_system_count(void) { return NSYS; }
const char *games_system_name(int s) { return s >= 0 && s < NSYS ? SYSTEMS[s].name : ""; }
int games_count(int s) { return s >= 0 && s < NSYS ? LIST[s].n : 0; }

const char *games_title(int s, int i)
{
    return s >= 0 && s < NSYS && i >= 0 && i < LIST[s].n ? LIST[s].g[i].title : "";
}

char *const *games_argv(int s, int i)
{
    if (s < 0 || s >= NSYS || i < 0 || i >= LIST[s].n) return NULL;
    snprintf(P_ARGV[0], sizeof P_ARGV[0], "%s", RETROARCH_BIN);
    snprintf(P_ARGV[1], sizeof P_ARGV[1], "%s", "-c");
    snprintf(P_ARGV[2], sizeof P_ARGV[2], "%s", RETROARCH_CFG);
    snprintf(P_ARGV[3], sizeof P_ARGV[3], "%s", "-L");
    snprintf(P_ARGV[4], sizeof P_ARGV[4], "%s/%s", CORE_DIR, SYSTEMS[s].core);
    snprintf(P_ARGV[5], sizeof P_ARGV[5], "%s", LIST[s].g[i].path);
    for (int k = 0; k < 6; k++) ARGV[k] = P_ARGV[k];
    ARGV[6] = NULL;
    return ARGV;
}

const char *games_log_path(void)
{
    snprintf(LOG, sizeof LOG, "%s", MOUNTED ? "/share/retroarch.log" : "/tmp/retroarch.log");
    if (MOUNTED && getenv("RGOS_SHARE")) snprintf(LOG, sizeof LOG, "%s/retroarch.log", ROOT);
    return LOG;
}

/* Copy /proc/bus/input/devices to the share: shows which input devices (and button codes) the
 * handheld has, which is what a RetroArch controller profile is written from. */
void games_write_diagnostics(void)
{
    if (!MOUNTED) return;
    char out[300], line[512];
    snprintf(out, sizeof out, "%s/rgos-input.txt", ROOT);
    FILE *in = fopen("/proc/bus/input/devices", "r");
    FILE *f = in ? fopen(out, "w") : NULL;
    if (f) while (fgets(line, sizeof line, in)) fputs(line, f);
    if (f) fclose(f);
    if (in) fclose(in);
}
