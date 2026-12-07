/* bootlog.c - Smart Pro S bring-up aid: a while after boot, collect what the kernel and /init can tell
 * about the display and the launcher and store it as plain text at the start of the card's (otherwise
 * unused) boot-resource partition, so it can be read on a PC without a UART:
 *     python3 tools/read_log.py <card device or image>
 * Only built for the Smart Pro S (-DNARC_DEVICE_TSPS). Runs in a child process of /init. */
#ifdef NARC_DEVICE_TSPS
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/klog.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOG_MAX (192 * 1024)
#define LOG_HDR 512
static char lg[LOG_MAX];
static size_t ln;

static void put(const char *s)
{
    size_t n = strlen(s);
    if (n > LOG_MAX - 1 - ln) n = LOG_MAX - 1 - ln;
    memcpy(lg + ln, s, n);
    ln += n;
    lg[ln] = 0;
}

static void title(const char *t) { put("\n=== "); put(t); put(" ===\n"); }

static void file(const char *t, const char *path, size_t max)
{
    char buf[2048];
    title(t);
    int fd = open(path, O_RDONLY);
    if (fd < 0) { put("(cannot open: "); put(strerror(errno)); put(")\n"); return; }
    ssize_t r;
    size_t got = 0;
    while (got < max && (r = read(fd, buf, sizeof buf - 1)) > 0) { buf[r] = 0; put(buf); got += (size_t)r; }
    close(fd);
}

static void list(const char *t, const char *dir)
{
    title(t);
    DIR *d = opendir(dir);
    if (!d) { put("(cannot open: "); put(strerror(errno)); put(")\n"); return; }
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        put(e->d_name);
        put("\n");
    }
    closedir(d);
}

static void kmsg(void)
{
    title("dmesg");
    static char kb[96 * 1024];
    int n = klogctl(3, kb, (int)sizeof kb - 1);                 /* SYSLOG_ACTION_READ_ALL */
    if (n > 0) { kb[n] = 0; put(kb); } else { put("(klogctl failed: "); put(strerror(errno)); put(")\n"); }
}

static void procs(void)
{
    title("processes");
    DIR *d = opendir("/proc");
    struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char p[64], c[128] = "";
        snprintf(p, sizeof p, "/proc/%.32s/comm", e->d_name);
        FILE *f = fopen(p, "r");
        if (f) { if (!fgets(c, sizeof c, f)) c[0] = 0; fclose(f); }
        put(e->d_name); put(" "); put(c[0] ? c : "?\n");
    }
    if (d) closedir(d);
}

static int find_part(char *dev, size_t n)
{
    for (int i = 0; i < 4; i++)
        for (int k = 1; k <= 16; k++) {
            char p[96], l[160];
            snprintf(p, sizeof p, "/sys/class/block/mmcblk%dp%d/uevent", i, k);
            FILE *f = fopen(p, "r");
            if (!f) continue;
            int hit = 0;
            while (fgets(l, sizeof l, f)) if (!strncmp(l, "PARTNAME=boot-resource", 22)) hit = 1;
            fclose(f);
            if (hit) { snprintf(dev, n, "/dev/mmcblk%dp%d", i, k); return 0; }
        }
    return -1;
}

static void collect(int round)
{
    ln = 0;
    lg[0] = 0;
    char b[64];
    snprintf(b, sizeof b, "NarcOS boot log, snapshot %d\n", round);
    put(b);
    file("version", "/proc/version", 1024);
    file("cmdline", "/proc/cmdline", 1024);
    list("/dev", "/dev");
    list("/dev/dri", "/dev/dri");
    list("/sys/class/display", "/sys/class/display");
    list("/sys/bus/platform/drivers", "/sys/bus/platform/drivers");
    list("/sys/class/graphics", "/sys/class/graphics");
    list("/sys/class/drm", "/sys/class/drm");
    list("/sys/class/backlight", "/sys/class/backlight");
    file("fb0 name", "/sys/class/graphics/fb0/name", 256);
    file("fb0 virtual_size", "/sys/class/graphics/fb0/virtual_size", 256);
    file("fb0 stride", "/sys/class/graphics/fb0/stride", 256);
    file("devices", "/proc/devices", 4096);
    file("first-boot SHARE job (init)", "/tmp/share.log", 4096);
    file("launcher progress", "/tmp/launcher.log", 4096);
    file("module loading (init)", "/tmp/modload.log", 8192);
    file("modules", "/proc/modules", 8192);
    file("filesystems", "/proc/filesystems", 1024);
    file("mounts", "/proc/mounts", 2048);
    procs();
    kmsg();
}

static void store(void)
{
    char dev[32];
    if (find_part(dev, sizeof dev)) return;
    int fd = open(dev, O_WRONLY);
    if (fd < 0) return;
    char hdr[LOG_HDR] = {0};
    snprintf(hdr, sizeof hdr, "NARCLOG1\nlen=%zu\n", ln);
    size_t total = (LOG_HDR + ln + 511) & ~(size_t)511;
    char *out = calloc(1, total);
    if (out) {
        memcpy(out, hdr, LOG_HDR);
        memcpy(out + LOG_HDR, lg, ln);
        ssize_t w = write(fd, out, total);
        (void)w;
        fsync(fd);
        free(out);
    }
    close(fd);
}

/* /init forks this once; it takes a snapshot after 12 s, 25 s and 90 s (each replaces the one before). */
void bootlog_run(void)
{
    static const int at[] = {12, 25, 90};
    int slept = 0;
    for (int i = 0; i < 3; i++) {
        sleep((unsigned)(at[i] - slept));
        slept = at[i];
        collect(i + 1);
        store();
    }
}
#endif
