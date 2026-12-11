/* bootlog.c - collect init, launcher and kernel diagnostics on every RGOS device.
 * Logs are written to SHARE/logs so they can be read directly on a PC. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/klog.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOG_MAX (192 * 1024)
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

static int find_share(char *dev, size_t n)
{
    DIR *d = opendir("/sys/class/block");
    struct dirent *e;
    while (d && (e = readdir(d))) {
        char p[512], line[160];
        if (strlen(e->d_name) > 240) continue;
        snprintf(p, sizeof p, "/sys/class/block/%s/uevent", e->d_name);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        int hit = 0;
        while (fgets(line, sizeof line, f))
            if (!strncmp(line, "PARTNAME=SHARE", 14) && (line[14] == '\n' || !line[14])) hit = 1;
        fclose(f);
        if (hit) { if (strlen(e->d_name) + 6 > n) continue; snprintf(dev, n, "/dev/%s", e->d_name); if (d) closedir(d); return 0; }
    }
    if (d) closedir(d);
    return -1;
}

static int mounted_at(const char *target)
{
    FILE *f = fopen("/proc/mounts", "r");
    char dev[256], mountpoint[256], fs[64];
    int found = 0;
    if (!f) return 0;
    while (fscanf(f, "%255s %255s %63s%*[^\n]", dev, mountpoint, fs) == 3) {
        if (!strcmp(mountpoint, target)) { found = 1; break; }
    }
    fclose(f);
    return found;
}

static int share_logs(void)
{
    char dev[128];
    mkdir("/mnt/rgos-share", 0755);
    /* Do not mistake an unmounted directory left on the root filesystem for SHARE. */
    if (!mounted_at("/mnt/rgos-share")) {
        if (find_share(dev, sizeof dev)) return -1;
        if (mount(dev, "/mnt/rgos-share", "exfat", MS_NOATIME, NULL) &&
            mount(dev, "/mnt/rgos-share", "auto", MS_NOATIME, NULL)) return -1;
    }
    if (mkdir("/mnt/rgos-share/logs", 0777) && errno != EEXIST) return -1;
    return access("/mnt/rgos-share/logs", W_OK) ? -1 : 0;
}

static void provision_logs(void)
{
    static const char *const names[] = {
        "boot.log", "dmesg.log", "share.log", "modload.log", "updater.log",
        "launcher-progress.log", "rgos.log", "retroarch.log", "wifi.log", NULL
    };
    char path[256];
    for (int i = 0; names[i]; i++) {
        snprintf(path, sizeof path, "/mnt/rgos-share/logs/%s", names[i]);
        int fd = open(path, O_WRONLY | O_CREAT, 0666);
        if (fd >= 0) close(fd);
    }
}

static void append_file(const char *name, const char *src, size_t max)
{
    char dst[256], buf[2048];
    snprintf(dst, sizeof dst, "/mnt/rgos-share/logs/%s", name);
    int in = open(src, O_RDONLY);
    if (in < 0) return;
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (out < 0) { close(in); return; }
    size_t total = 0; ssize_t r;
    while (total < max && (r = read(in, buf, sizeof buf)) > 0) {
        size_t take = (size_t)r;
        if (take > max - total) take = max - total;
        if (write(out, buf, take) != (ssize_t)take) break;
        total += take;
    }
    fsync(out); close(out); close(in);
}

static void collect(int round)
{
    ln = 0;
    lg[0] = 0;
    char b[64];
    snprintf(b, sizeof b, "RG OS boot log, snapshot %d\n", round);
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
    file("launcher progress", "/tmp/launcher.log", 8192);
    file("module loading (init)", "/tmp/modload.log", 8192);
    file("updater", "/tmp/rgos-update.log", 4096);
    file("modules", "/proc/modules", 8192);
    file("filesystems", "/proc/filesystems", 1024);
    file("mounts", "/proc/mounts", 2048);
    procs();
    kmsg();
}

static void store(int round)
{
    if (share_logs()) return; /* SHARE may still be getting created; next snapshot retries. */
    provision_logs();
    char path[128];
    snprintf(path, sizeof path, "/mnt/rgos-share/logs/boot.log");
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd >= 0) { dprintf(fd, "\n\n===== boot snapshot %d =====\n", round); (void)write(fd, lg, ln); fsync(fd); close(fd); }
    append_file("share.log", "/tmp/share.log", 4096);
    append_file("launcher-progress.log", "/tmp/launcher.log", 8192);
    append_file("wifi.log", "/tmp/wifi.log", 8192);
    append_file("retroarch.log", "/tmp/retroarch.log", 96 * 1024);
    append_file("modload.log", "/tmp/modload.log", 8192);
    append_file("updater.log", "/tmp/rgos-update.log", 4096);
    { char db[96 * 1024]; int n = klogctl(3, db, (int)sizeof db - 1);
      if (n > 0) { int kfd = open("/mnt/rgos-share/logs/dmesg.log", O_WRONLY | O_CREAT | O_APPEND, 0666);
        if (kfd >= 0) { dprintf(kfd, "\n===== dmesg snapshot %d =====\n", round); (void)write(kfd, db, (size_t)n); fsync(kfd); close(kfd); } } }
    sync();
}

/* /init forks this once; it takes snapshots after 12 s, 25 s and 90 s. */
void bootlog_run(void)
{
    static const int at[] = {12, 25, 90};
    int slept = 0;
    for (int i = 0; i < 3; i++) {
        sleep((unsigned)(at[i] - slept));
        slept = at[i];
        collect(i + 1);
        /* Keep a dedicated, easy-to-find kernel log in addition to the full boot snapshot. */
        store(i + 1);
    }
}
