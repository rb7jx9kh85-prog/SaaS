/*
 * fmradio-helper — privileged diagnostic tool for FM Radio 3GS.
 *
 *   fmradio-helper diag                       passive inspection, touches no hardware
 *   fmradio-helper hci-probe --confirm        stops BTServer, sends ONLY standard read-only
 *                                             Bluetooth SIG HCI commands, restarts BTServer
 *   fmradio-helper fm-probe --confirm         same, then READS FM registers with the vendor
 *                                             command 0xFC15 (unverified on Apple firmware)
 *   fmradio-helper fm-tune --confirm KHZ      same, then powers the FM core on, writes the
 *                                             frequency, reads it back and powers it off
 *   fmradio-helper version
 *
 * Design rules (see docs/RESEARCH.md):
 *  - the only vendor-specific command is 0xFC15, built exclusively by core/bcm_fm.c, which
 *    accepts a fixed list of register reads and writes (FM power, frequency, preset tune);
 *    core/hci.c still refuses every other vendor command and HCI_Reset;
 *  - every write targets volatile chip state; the FM core is powered off before the session ends,
 *    also on SIGINT/SIGTERM/SIGHUP; nothing is written to NOR, baseband, firmware files or launchd
 *    overrides (launchctl is used WITHOUT -w, so the change does not survive a reboot);
 *  - every HCI packet sent and received is logged in hex;
 *  - when a parameter (UART path, baud rate) is ambiguous the probe refuses to guess.
 * Output: "key = value" lines grouped under "## section" headers, parsed by the app.
 */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <dlfcn.h>
#include <termios.h>
#include <spawn.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <mach/mach.h>
#include <CoreFoundation/CoreFoundation.h>

#include "../core/hci.h"
#include "../core/bt_script.h"
#include "../core/bcm_fm.h"

#define HELPER_VERSION "0.1.2"
#define BTSERVER_PLIST "/System/Library/LaunchDaemons/com.apple.BTServer.plist"
#define LAUNCHCTL      "/bin/launchctl"
#define BLUETOOL_DIR   "/etc/bluetool"

extern char **environ;

static void kv(const char *k, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void kv(const char *k, const char *fmt, ...) {
    va_list ap;
    printf("%s = ", k);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}
static void section(const char *s) { printf("\n## %s\n", s); }

/* ------------------------------------------------------------------ system */

static void sysctl_str(const char *name, char *buf, size_t n) {
    size_t len = n;
    buf[0] = 0;
    if (sysctlbyname(name, buf, &len, NULL, 0) != 0) snprintf(buf, n, "?");
    else buf[n - 1] = 0;
}

static void product_version(char *buf, size_t n) {
    CFURLRef url;
    CFReadStreamRef st;
    CFPropertyListRef pl = NULL;
    snprintf(buf, n, "?");
    url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)"/System/Library/CoreServices/SystemVersion.plist",
                                                  (CFIndex)strlen("/System/Library/CoreServices/SystemVersion.plist"), false);
    if (!url) return;
    st = CFReadStreamCreateWithFile(NULL, url);
    CFRelease(url);
    if (!st) return;
    if (CFReadStreamOpen(st)) {
        pl = CFPropertyListCreateFromStream(NULL, st, 0, kCFPropertyListImmutable, NULL, NULL);
        CFReadStreamClose(st);
    }
    CFRelease(st);
    if (pl && CFGetTypeID(pl) == CFDictionaryGetTypeID()) {
        CFStringRef v = (CFStringRef)CFDictionaryGetValue((CFDictionaryRef)pl, CFSTR("ProductVersion"));
        if (v && CFGetTypeID(v) == CFStringGetTypeID()) CFStringGetCString(v, buf, (CFIndex)n, kCFStringEncodingUTF8);
    }
    if (pl) CFRelease(pl);
}

static char g_machine[64];

static void diag_system(void) {
    char b[256];
    section("Système");
    sysctl_str("hw.machine", g_machine, sizeof g_machine);
    kv("system.machine", "%s", g_machine);
    sysctl_str("hw.model", b, sizeof b);      kv("system.board", "%s", b);
    product_version(b, sizeof b);             kv("system.ios", "%s", b);
    sysctl_str("kern.osversion", b, sizeof b); kv("system.build", "%s", b);
    sysctl_str("kern.osrelease", b, sizeof b); kv("system.darwin", "%s", b);
    kv("helper.version", HELPER_VERSION);
    kv("helper.uid", "%d", (int)getuid());
    kv("helper.euid", "%d", (int)geteuid());
    kv("helper.root", "%s", geteuid() == 0 ? "oui" : "non (bit setuid absent ou partition nosuid)");
}

/* --------------------------------------------------------------- processes */

static int process_running(const char *name) {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0 };
    size_t len = 0;
    struct kinfo_proc *procs;
    int i, n, found = 0;
    if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0) return -1;
    len += 16 * sizeof(struct kinfo_proc);
    procs = (struct kinfo_proc *)malloc(len);
    if (!procs) return -1;
    if (sysctl(mib, 4, procs, &len, NULL, 0) != 0) { free(procs); return -1; }
    n = (int)(len / sizeof(struct kinfo_proc));
    for (i = 0; i < n; i++)
        if (strncmp(procs[i].kp_proc.p_comm, name, MAXCOMLEN) == 0) { found = (int)procs[i].kp_proc.p_pid; break; }
    free(procs);
    return found;
}

static void diag_processes(void) {
    static const char *const names[] = { "BTServer", "BlueTool", "mediaserverd", "SpringBoard" };
    size_t i;
    section("Processus");
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        int pid = process_running(names[i]);
        char k[64];
        snprintf(k, sizeof k, "proc.%s", names[i]);
        if (pid > 0) kv(k, "actif (pid %d)", pid);
        else if (pid == 0) kv(k, "absent");
        else kv(k, "inconnu (sysctl a échoué: %s)", strerror(errno));
    }
    kv("launchd.btserver_plist", "%s", access(BTSERVER_PLIST, R_OK) == 0 ? "présent" : "absent");
}

/* --------------------------------------------------------------- files */

static bt_script_info_t g_script;

static int has_suffix(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && strcasecmp(s + a - b, suf) == 0;
}

static void print_interesting_lines(const char *path, const char *text) {
    static const char *const kw[] = { "/dev/", "baud", "speed", ".hcd", "power", "fm", "pcm", "i2s", "uart", "sco" };
    const char *p = text;
    int shown = 0;
    while (*p && shown < 40) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char line[256], low[256];
        size_t i, k;
        if (n >= sizeof line) n = sizeof line - 1;
        memcpy(line, p, n); line[n] = 0;
        for (i = 0; i <= n; i++) low[i] = (char)tolower((unsigned char)line[i]);
        for (k = 0; k < sizeof kw / sizeof kw[0]; k++)
            if (strstr(low, kw[k])) { printf("  %s | %s\n", path, line); shown++; break; }
        if (!e) break;
        p = e + 1;
    }
}

static char *read_small_file(const char *path, size_t max, size_t *outlen) {
    int fd = open(path, O_RDONLY);
    char *buf;
    ssize_t r;
    if (fd < 0) return NULL;
    buf = (char *)malloc(max + 1);
    if (!buf) { close(fd); return NULL; }
    r = read(fd, buf, max);
    close(fd);
    if (r < 0) { free(buf); return NULL; }
    buf[r] = 0;
    *outlen = (size_t)r;
    return buf;
}

static void diag_bluetool(void) {
    DIR *d;
    struct dirent *de;
    int nfiles = 0;
    section("Scripts Bluetooth d'Apple (" BLUETOOL_DIR ", lecture seule)");
    bt_script_init(&g_script);
    d = opendir(BLUETOOL_DIR);
    if (!d) { kv("bluetool.dir", "illisible (%s)", strerror(errno)); return; }
    while ((de = readdir(d)) != NULL) {
        char path[512];
        struct stat st;
        if (de->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "%s/%s", BLUETOOL_DIR, de->d_name);
        if (stat(path, &st) != 0) continue;
        nfiles++;
        printf("  fichier: %s (%lld octets)\n", path, (long long)st.st_size);
        if (has_suffix(de->d_name, ".hcd")) continue;
        /* only scripts relevant to this machine model, or generic ones */
        if (S_ISREG(st.st_mode) && st.st_size < 65536 &&
            (strstr(de->d_name, g_machine) || has_suffix(de->d_name, ".script"))) {
            size_t len;
            char *txt = read_small_file(path, 65535, &len);
            if (txt) {
                if (strstr(de->d_name, g_machine)) bt_script_scan(txt, len, &g_script);
                print_interesting_lines(de->d_name, txt);
                free(txt);
            }
        }
    }
    closedir(d);
    kv("bluetool.files", "%d", nfiles);
    {
        int i;
        for (i = 0; i < g_script.ndev; i++) kv("bluetool.uart_candidate", "%s", g_script.devices[i]);
        for (i = 0; i < g_script.nbaud; i++) kv("bluetool.baud_candidate", "%d", g_script.bauds[i]);
        for (i = 0; i < g_script.nfw; i++) kv("bluetool.firmware_ref", "%s", g_script.firmware[i]);
    }
}

static void diag_dev(void) {
    DIR *d = opendir("/dev");
    struct dirent *de;
    int n = 0;
    section("Nœuds /dev liés au Bluetooth / UART");
    if (!d) { kv("dev", "illisible"); return; }
    while ((de = readdir(d)) != NULL) {
        char low[256];
        size_t i;
        for (i = 0; de->d_name[i] && i < sizeof low - 1; i++) low[i] = (char)tolower((unsigned char)de->d_name[i]);
        low[i] = 0;
        if (strstr(low, "bluetooth") || strstr(low, "uart") || strstr(low, "hci") || strstr(low, "bt")) {
            char path[300];
            struct stat st;
            snprintf(path, sizeof path, "/dev/%s", de->d_name);
            if (stat(path, &st) == 0)
                printf("  %s mode=%o uid=%d gid=%d\n", path, (unsigned)(st.st_mode & 07777), (int)st.st_uid, (int)st.st_gid);
            n++;
        }
    }
    closedir(d);
    kv("dev.count", "%d", n);
}

/* --------------------------------------------------------------- IOKit (dlopen, read-only) */

typedef mach_port_t io_object_t_;
typedef kern_return_t (*IORegistryCreateIterator_t)(mach_port_t, const char *, uint32_t, io_object_t_ *);
typedef io_object_t_ (*IOIteratorNext_t)(io_object_t_);
typedef kern_return_t (*IORegistryEntryGetName_t)(io_object_t_, char *);
typedef kern_return_t (*IORegistryEntryGetPath_t)(io_object_t_, const char *, char *);
typedef kern_return_t (*IOObjectGetClass_t)(io_object_t_, char *);
typedef kern_return_t (*IOObjectRelease_t)(io_object_t_);
typedef kern_return_t (*IORegistryEntryCreateCFProperties_t)(io_object_t_, CFMutableDictionaryRef *, CFAllocatorRef, uint32_t);

static struct {
    IORegistryCreateIterator_t createIterator;
    IOIteratorNext_t next;
    IORegistryEntryGetName_t getName;
    IORegistryEntryGetPath_t getPath;
    IOObjectGetClass_t getClass;
    IOObjectRelease_t release;
    IORegistryEntryCreateCFProperties_t props;
} io;

static int load_iokit(void) {
    void *h = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
    if (!h) h = dlopen("/System/Library/Frameworks/IOKit.framework/Versions/A/IOKit", RTLD_LAZY);
    if (!h) return 0;
    io.createIterator = (IORegistryCreateIterator_t)dlsym(h, "IORegistryCreateIterator");
    io.next = (IOIteratorNext_t)dlsym(h, "IOIteratorNext");
    io.getName = (IORegistryEntryGetName_t)dlsym(h, "IORegistryEntryGetName");
    io.getPath = (IORegistryEntryGetPath_t)dlsym(h, "IORegistryEntryGetPath");
    io.getClass = (IOObjectGetClass_t)dlsym(h, "IOObjectGetClass");
    io.release = (IOObjectRelease_t)dlsym(h, "IOObjectRelease");
    io.props = (IORegistryEntryCreateCFProperties_t)dlsym(h, "IORegistryEntryCreateCFProperties");
    return io.createIterator && io.next && io.getName && io.getClass && io.release && io.props;
}

static void print_cf(CFTypeRef v, char *out, size_t n) {
    CFTypeID t = CFGetTypeID(v);
    out[0] = 0;
    if (t == CFStringGetTypeID()) {
        if (!CFStringGetCString((CFStringRef)v, out, (CFIndex)n, kCFStringEncodingUTF8)) snprintf(out, n, "(chaîne)");
    } else if (t == CFDataGetTypeID()) {
        const UInt8 *p = CFDataGetBytePtr((CFDataRef)v);
        CFIndex len = CFDataGetLength((CFDataRef)v), i;
        int printable = len > 0;
        for (i = 0; i < len; i++) if (p[i] && (p[i] < 0x20 || p[i] > 0x7E)) { printable = 0; break; }
        if (printable) {
            size_t o = 0;
            for (i = 0; i < len && o + 2 < n; i++) out[o++] = p[i] ? (char)p[i] : '|';
            out[o] = 0;
        } else {
            size_t o = 0;
            for (i = 0; i < len && i < 32 && o + 3 < n; i++) o += (size_t)snprintf(out + o, n - o, "%02x", p[i]);
            if (len > 32 && o + 4 < n) snprintf(out + o, n - o, "...");
        }
    } else if (t == CFNumberGetTypeID()) {
        long long x = 0;
        CFNumberGetValue((CFNumberRef)v, kCFNumberLongLongType, &x);
        snprintf(out, n, "%lld (0x%llx)", x, x);
    } else if (t == CFBooleanGetTypeID()) {
        snprintf(out, n, "%s", CFBooleanGetValue((CFBooleanRef)v) ? "true" : "false");
    } else {
        snprintf(out, n, "(type %lu)", (unsigned long)t);
    }
}

static int str_has_any(const char *s, const char *const *kw, size_t nkw) {
    char low[512];
    size_t i;
    for (i = 0; s[i] && i < sizeof low - 1; i++) low[i] = (char)tolower((unsigned char)s[i]);
    low[i] = 0;
    for (i = 0; i < nkw; i++) if (strstr(low, kw[i])) return 1;
    return 0;
}

static int g_dt_bluetooth = 0, g_dt_fm = 0, g_dt_bcm4325 = 0;

static void dump_entry(io_object_t_ e) {
    CFMutableDictionaryRef d = NULL;
    CFIndex n, i;
    const void **keys, **vals;
    if (io.props(e, &d, kCFAllocatorDefault, 0) != KERN_SUCCESS || !d) return;
    n = CFDictionaryGetCount(d);
    keys = (const void **)malloc(sizeof(void *) * (size_t)(n ? n : 1));
    vals = (const void **)malloc(sizeof(void *) * (size_t)(n ? n : 1));
    CFDictionaryGetKeysAndValues(d, keys, vals);
    for (i = 0; i < n && i < 48; i++) {
        char k[128], v[200];
        print_cf(keys[i], k, sizeof k);
        print_cf(vals[i], v, sizeof v);
        printf("      %s: %s\n", k, v);
        if (str_has_any(v, (const char *const[]){ "4325" }, 1)) g_dt_bcm4325 = 1;
    }
    free(keys); free(vals);
    CFRelease(d);
}

static void diag_iokit(void) {
    static const char *const dt_kw[] = { "bluetooth", "wlan", "bcm", "brcm", "4325", "fm-radio", "fmradio" };
    static const char *const svc_kw[] = { "bluetooth", "bcm", "broadcom", "4325", "fmradio", "uart", "serial" };
    io_object_t_ it, e;
    int shown = 0;
    section("IORegistry (arbre matériel, lecture seule)");
    if (!load_iokit()) { kv("iokit", "indisponible (dlopen a échoué)"); return; }
    if (io.createIterator(0, "IODeviceTree", 1 /* recursive */, &it) == KERN_SUCCESS) {
        while ((e = io.next(it)) != 0) {
            char name[128] = "", path[512] = "";
            io.getName(e, name);
            if (str_has_any(name, dt_kw, sizeof dt_kw / sizeof dt_kw[0]) || strncasecmp(name, "fm", 2) == 0) {
                if (io.getPath) io.getPath(e, "IODeviceTree", path);
                printf("  [DT] %s  (%s)\n", name, path);
                if (str_has_any(name, (const char *const[]){ "bluetooth" }, 1)) g_dt_bluetooth = 1;
                if (strncasecmp(name, "fm", 2) == 0) g_dt_fm = 1;
                if (shown++ < 8) dump_entry(e);
            }
            io.release(e);
        }
        io.release(it);
    }
    shown = 0;
    if (io.createIterator(0, "IOService", 1, &it) == KERN_SUCCESS) {
        while ((e = io.next(it)) != 0) {
            char name[128] = "", cls[128] = "";
            io.getName(e, name);
            io.getClass(e, cls);
            if ((str_has_any(cls, svc_kw, sizeof svc_kw / sizeof svc_kw[0]) ||
                 str_has_any(name, svc_kw, sizeof svc_kw / sizeof svc_kw[0])) && shown < 60) {
                printf("  [SVC] %s : %s\n", cls, name);
                shown++;
            }
            io.release(e);
        }
        io.release(it);
    }
    kv("iokit.dt_bluetooth_node", "%s", g_dt_bluetooth ? "oui" : "non");
    kv("iokit.dt_fm_node", "%s", g_dt_fm ? "oui" : "non");
    kv("iokit.mentions_4325", "%s", g_dt_bcm4325 ? "oui" : "non");
}

/* --------------------------------------------------------------- verdict */

static void diag_verdict(void) {
    int is3gs = strcmp(g_machine, "iPhone2,1") == 0;
    section("Verdict");
    kv("verdict.device", "%s", is3gs ? "OK: iPhone 3GS (iPhone2,1)" : "ATTENTION: appareil non prévu (pas un iPhone2,1)");
    kv("verdict.chip", "%s", g_dt_bcm4325 ? "BCM4325 mentionné par l'arbre matériel"
                                         : (is3gs ? "BCM4325 attendu (iPhone2,1) mais non nommé par l'arbre matériel"
                                                  : "non confirmé"));
    kv("verdict.controller", "non testé (lancer la sonde HCI, facultative)");
    kv("verdict.fm_functions", "INDISPONIBLE: aucune commande FM du BCM4325 vérifiée par une source primaire publique; "
                               "l'application n'envoie aucune commande non vérifiée");
    kv("verdict.fm_node", "%s", g_dt_fm ? "un nœud FM existe dans l'arbre matériel" : "aucun nœud FM déclaré par Apple dans l'arbre matériel");
    kv("verdict.signal", "non mesurable sans commande FM vérifiée (aucune valeur n'est simulée)");
    kv("verdict.fm_status", "unavailable");
}

/* --------------------------------------------------------------- HCI probe */

static int run_launchctl(const char *verb) {
    pid_t pid;
    int status = 0;
    char *argv[] = { (char *)LAUNCHCTL, (char *)verb, (char *)BTSERVER_PLIST, NULL };
    if (posix_spawn(&pid, LAUNCHCTL, NULL, NULL, argv, environ) != 0) return -1;
    if (waitpid(pid, &status, 0) < 0) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int g_unloaded = 0;
static void restore_btserver(void) {
    if (g_unloaded) {
        int r = run_launchctl("load");
        kv("probe.btserver_reload", "%s", r == 0 ? "OK" : "ÉCHEC (redémarrer l'iPhone rétablit le Bluetooth)");
        g_unloaded = 0;
    }
}

static void hexline(const char *key, const uint8_t *b, size_t n) {
    char buf[3 * 270 + 1];
    size_t i, o = 0;
    for (i = 0; i < n && o + 4 < sizeof buf; i++) o += (size_t)snprintf(buf + o, sizeof buf - o, "%s%02x", i ? " " : "", b[i]);
    buf[o] = 0;
    kv(key, "%s", buf);
}

static void log_event(const hci_event_t *ev) {
    uint8_t raw[258];
    raw[0] = HCI_H4_EVENT; raw[1] = ev->code; raw[2] = ev->len;
    memcpy(raw + 3, ev->params, ev->len);
    hexline("hci.rx", raw, (size_t)ev->len + 3);
}

static int read_event(int fd, hci_parser_t *p, hci_event_t *ev, int timeout_ms) {
    struct timeval start, now;
    gettimeofday(&start, NULL);
    for (;;) {
        fd_set rf;
        struct timeval tv;
        long elapsed;
        uint8_t b;
        gettimeofday(&now, NULL);
        elapsed = (now.tv_sec - start.tv_sec) * 1000 + (now.tv_usec - start.tv_usec) / 1000;
        if (elapsed >= timeout_ms) return 0;
        tv.tv_sec = 0; tv.tv_usec = (timeout_ms - elapsed) * 1000;
        if (tv.tv_usec >= 1000000) { tv.tv_sec = tv.tv_usec / 1000000; tv.tv_usec %= 1000000; }
        FD_ZERO(&rf); FD_SET(fd, &rf);
        if (select(fd + 1, &rf, NULL, NULL, &tv) <= 0) continue;
        if (read(fd, &b, 1) == 1 && hci_parser_feed(p, b, ev)) return 1;
    }
}

/* Sends one already-validated H4 packet and waits (2 s) for its Command Complete.
 * Returns 0 when it arrived, 1 on timeout, -1 on a write error. Every byte is logged in hex. */
static int send_packet(int fd, const uint8_t *pkt, int len, const uint8_t **ret, uint8_t *retlen, hci_event_t *ev) {
    hci_parser_t p;
    uint16_t op = (uint16_t)(pkt[1] | (pkt[2] << 8));
    hci_parser_reset(&p);
    hexline("hci.tx", pkt, (size_t)len);
    if (write(fd, pkt, (size_t)len) != len) { kv("hci.write", "échec (%s)", strerror(errno)); return -1; }
    while (read_event(fd, &p, ev, 2000)) {
        uint16_t got;
        log_event(ev);
        if (ev->code == HCI_EV_COMMAND_STATUS && ev->len >= 4 && (uint16_t)(ev->params[2] | (ev->params[3] << 8)) == op &&
            ev->params[0] != 0) {
            static uint8_t st[1];
            st[0] = ev->params[0]; *ret = st; *retlen = 1;      /* rejected through Command Status */
            return 0;
        }
        if (hci_event_command_complete(ev, &got, ret, retlen) == 0 && got == op) return 0;
    }
    kv("hci.timeout", "aucune réponse à 0x%04x en 2 s", op);
    return 1;
}

static int send_and_wait(int fd, uint16_t op, const uint8_t **ret, uint8_t *retlen, hci_event_t *ev) {
    uint8_t pkt[8];
    int len = hci_build_command(op, NULL, 0, pkt, sizeof pkt);
    if (len < 0) { kv("probe.refused", "0x%04x", op); return -1; }
    return send_packet(fd, pkt, len, ret, retlen, ev);
}

/* ---- session: BTServer stopped, UART opened with Apple's own parameters ---- */

static int g_fd = -1, g_fm_powered = 0;
static uint8_t g_fm_off_pkt[8];
static int g_fm_off_len = 0;

static void fm_emergency_off(void) {
    if (g_fm_powered && g_fd >= 0 && g_fm_off_len > 0) {
        if (write(g_fd, g_fm_off_pkt, (size_t)g_fm_off_len) == g_fm_off_len) g_fm_powered = 0;
        usleep(100000);
    }
}

static void on_signal(int sig) { (void)sig; fm_emergency_off(); restore_btserver(); _exit(3); }

static int session_open(const char *title) {
    const char *dev;
    int baud, fd;
    struct termios t;
    speed_t cur;

    section(title);
    diag_system();
    diag_bluetool();
    section("Session HCI — déroulement");
    if (geteuid() != 0 || setuid(0) != 0) { kv("probe.result", "REFUSÉ: droits root indisponibles"); return -1; }
    if (access(BTSERVER_PLIST, R_OK) != 0 || access(LAUNCHCTL, X_OK) != 0) {
        kv("probe.result", "REFUSÉ: %s ou %s introuvable", BTSERVER_PLIST, LAUNCHCTL); return -1;
    }
    if (!bt_script_unambiguous(&g_script, &dev, &baud)) {
        kv("probe.result", "REFUSÉ: port UART ou débit ambigus dans les scripts d'Apple (%d port(s), %d débit(s)); "
           "aucune supposition n'est faite", g_script.ndev, g_script.nbaud);
        return -1;
    }
    kv("probe.uart", "%s", dev);
    kv("probe.baud_from_script", "%d", baud);
    if (process_running("BTServer") <= 0) kv("probe.btserver", "déjà arrêté");
    signal(SIGINT, on_signal); signal(SIGTERM, on_signal); signal(SIGHUP, on_signal);
    if (run_launchctl("unload") != 0) { kv("probe.result", "ÉCHEC: launchctl unload BTServer"); return -1; }
    g_unloaded = 1;
    kv("probe.btserver", "arrêté temporairement (sans -w: rien n'est persistant)");
    usleep(1500000);

    fd = open(dev, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) { kv("probe.result", "ÉCHEC: ouverture %s (%s)", dev, strerror(errno)); return -1; }
    ioctl(fd, TIOCEXCL);
    if (tcgetattr(fd, &t) != 0) { kv("probe.result", "ÉCHEC: tcgetattr (%s)", strerror(errno)); close(fd); return -1; }
    cur = cfgetospeed(&t);
    kv("probe.current_tty_speed", "%lu", (unsigned long)cur);
    kv("probe.current_tty_crtscts", "%s", (t.c_cflag & CRTSCTS) ? "oui" : "non");
    if ((unsigned long)cur != (unsigned long)baud) {
        kv("probe.result", "REFUSÉ: le débit actuel du port (%lu) diffère de celui du script (%d); "
           "envoyer des octets au mauvais débit pourrait être mal interprété par la puce", (unsigned long)cur, baud);
        close(fd); return -1;
    }
    cfmakeraw(&t);
    t.c_cflag |= CLOCAL | CREAD;
    t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
    tcsetattr(fd, TCSANOW, &t);
    tcflush(fd, TCIOFLUSH);
    g_fd = fd;
    return fd;
}

static void session_close(void) {
    fm_emergency_off();
    if (g_fd >= 0) { close(g_fd); g_fd = -1; }
    restore_btserver();
    usleep(2000000);
    kv("probe.btserver_after", "%s", process_running("BTServer") > 0 ? "actif" : "pas encore relancé");
}

/* Standard, read-only identification. Returns 0 if a Broadcom controller answered. */
static int identify(int fd) {
    hci_event_t ev;
    const uint8_t *ret; uint8_t rl;
    hci_local_version_t v;
    if (send_and_wait(fd, HCI_OP_READ_LOCAL_VERSION, &ret, &rl, &ev) != 0) {
        kv("probe.result", "PAS DE RÉPONSE: la puce est peut-être hors tension (Bluetooth désactivé) ou le port est différent");
        kv("verdict.controller", "non accessible pendant la sonde");
        return -1;
    }
    if (hci_parse_local_version(ret, rl, &v) != 0) { kv("probe.result", "réponse illisible"); return -1; }
    kv("probe.hci_status", "0x%02x", v.status);
    kv("probe.hci_version", "%u (Bluetooth %s), révision 0x%04x", v.hci_version, hci_version_name(v.hci_version), v.hci_revision);
    kv("probe.lmp_version", "%u, sous-version 0x%04x", v.lmp_version, v.lmp_subversion);
    kv("probe.manufacturer", "%u (%s)", v.manufacturer, hci_manufacturer_name(v.manufacturer));
    kv("verdict.controller", "%s", v.manufacturer == 15 ? "ACCESSIBLE: contrôleur Broadcom répond en HCI"
                                                         : "ACCESSIBLE mais fabricant inattendu");
    if (v.status != 0 || v.manufacturer != 15) return -1;
    if (send_and_wait(fd, HCI_OP_READ_LOCAL_FEATURES, &ret, &rl, &ev) == 0 && rl >= 9)
        kv("probe.lmp_features", "%02x %02x %02x %02x %02x %02x %02x %02x",
           ret[1], ret[2], ret[3], ret[4], ret[5], ret[6], ret[7], ret[8]);
    return 0;
}

static int hci_probe(void) {
    int fd = session_open("Sonde HCI (commandes Bluetooth SIG standard en lecture seule)"), rc = 2;
    if (fd >= 0) {
        rc = identify(fd) == 0 ? 0 : 1;
        if (rc == 0) kv("probe.result", "OK");
    }
    session_close();
    kv("verdict.fm_functions", "non testé par cette sonde (voir « Sonde FM »)");
    return rc;
}

/* ---- FM register access (0xFC15, UNVERIFIED: see core/bcm_fm.h) ---- */

/* Sends one FM packet; returns the HCI status (0 = success), or -1 without an answer. */
static int fm_xfer(int fd, const char *what, const uint8_t *pkt, int len, int *value) {
    hci_event_t ev;
    const uint8_t *ret; uint8_t rl;
    int st, v = -1;
    char key[64];
    if (len < 0) { kv("fm.refused", "%s (hors liste autorisée)", what); return -1; }
    if (send_packet(fd, pkt, len, &ret, &rl, &ev) != 0) { snprintf(key, sizeof key, "fm.%s", what); kv(key, "pas de réponse"); return -1; }
    st = bcm_fm_reply(ret, rl, &v);
    snprintf(key, sizeof key, "fm.%s", what);
    if (st == 0 && v >= 0) kv(key, "statut 0x00 (succès), dernier octet 0x%02x (interprétation non vérifiée)", v);
    else kv(key, "statut 0x%02x (%s)", st & 0xFF, hci_status_name((uint8_t)st));
    if (value) *value = v;
    return st;
}

static int fm_read(int fd, uint8_t reg, int *value) {
    uint8_t pkt[8];
    char what[32];
    snprintf(what, sizeof what, "read_reg_0x%02x", reg);
    return fm_xfer(fd, what, pkt, bcm_fm_build_read(reg, pkt, sizeof pkt), value);
}

/* Read-only: is the FM register command known to Apple's firmware? */
static int fm_probe_regs(int fd) {
    int st = fm_read(fd, BCM_FM_REG_SYSTEM, NULL);
    if (st == 0) {
        fm_read(fd, BCM_FM_REG_CTRL, NULL);
        fm_read(fd, BCM_FM_REG_TUNE, NULL);
        fm_read(fd, BCM_FM_REG_FREQ_LO, NULL);
        fm_read(fd, BCM_FM_REG_FREQ_HI, NULL);
        kv("verdict.fm_functions", "COMMANDE 0xFC15 ACCEPTÉE par le firmware (lecture). Signification des valeurs non vérifiée.");
        return 0;
    }
    if (st == 0x01) kv("verdict.fm_functions", "ABSENTE: le firmware d'Apple ne connaît pas la commande 0xFC15");
    else if (st < 0) kv("verdict.fm_functions", "INDÉTERMINÉ: pas de réponse à 0xFC15");
    else kv("verdict.fm_functions", "REFUSÉE: statut HCI 0x%02x à la lecture du registre 0x00", st);
    return 1;
}

static int fm_probe(void) {
    int fd = session_open("Sonde FM (lecture seule des registres FM, commande 0xFC15 non vérifiée)"), rc = 2;
    if (fd >= 0 && identify(fd) == 0) {
        rc = fm_probe_regs(fd);
        kv("probe.result", "%s", rc == 0 ? "OK: registres FM lisibles" : "registres FM non accessibles");
    }
    session_close();
    kv("verdict.signal", "non mesuré (aucun registre de signal n'est vérifié)");
    kv("verdict.fm_status", "unavailable");
    return rc;
}

/* Power on the FM core, tune, read back, power off. No audio routing is attempted (unknown on the 3GS). */
static int fm_tune(int khz) {
    int fd, rc = 2, lo = -1, hi = -1, sys = -1;
    uint8_t pkt[8];
    if (bcm_fm_freq_to_regs(khz, pkt, pkt + 1) != 0) {
        kv("probe.result", "REFUSÉ: fréquence hors bande 87500–108000 kHz"); return 2;
    }
    fd = session_open("Test de syntonisation FM (écritures volatiles, commande 0xFC15 non vérifiée)");
    if (fd >= 0 && identify(fd) == 0 && fm_probe_regs(fd) == 0) {
        g_fm_off_len = bcm_fm_build_power(0, g_fm_off_pkt, sizeof g_fm_off_pkt);
        kv("fm.target_khz", "%d", khz);
        if (fm_xfer(fd, "power_on", pkt, bcm_fm_build_power(1, pkt, sizeof pkt), NULL) == 0) {
            g_fm_powered = 1;
            usleep(200000);
            fm_read(fd, BCM_FM_REG_SYSTEM, &sys);
            if (fm_xfer(fd, "write_freq_lo", pkt, bcm_fm_build_freq_byte(khz, 0, pkt, sizeof pkt), NULL) == 0 &&
                fm_xfer(fd, "write_freq_hi", pkt, bcm_fm_build_freq_byte(khz, 1, pkt, sizeof pkt), NULL) == 0 &&
                fm_xfer(fd, "tune_preset", pkt, bcm_fm_build_tune_preset(pkt, sizeof pkt), NULL) == 0) {
                usleep(300000);
                fm_read(fd, BCM_FM_REG_FREQ_LO, &lo);
                fm_read(fd, BCM_FM_REG_FREQ_HI, &hi);
                if (lo >= 0 && hi >= 0) {
                    int back = bcm_fm_regs_to_freq((uint8_t)lo, (uint8_t)hi);
                    kv("fm.freq_readback_khz", "%d (%s)", back, back == khz ? "identique à la consigne" : "différent de la consigne");
                    rc = back == khz ? 0 : 1;
                } else rc = 1;
            } else rc = 1;
            fm_xfer(fd, "power_off", pkt, bcm_fm_build_power(0, pkt, sizeof pkt), NULL);
            g_fm_powered = 0;
            fm_read(fd, BCM_FM_REG_SYSTEM, &sys);
        } else rc = 1;
        kv("probe.result", "%s", rc == 0 ? "OK: registres de syntonisation acceptés puis FM éteinte"
                                         : "ÉCHEC partiel (voir journal), FM éteinte");
    }
    session_close();
    kv("verdict.signal", "non mesuré: aucun registre de niveau de signal n'est vérifié");
    kv("verdict.audio", "non routé: le chemin audio FM de l'iPhone 3GS est inconnu (aucun son n'est attendu)");
    kv("verdict.fm_status", "unavailable");
    return rc;
}

/* --------------------------------------------------------------- main */

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc >= 2 && strcmp(argv[1], "version") == 0) { printf("%s\n", HELPER_VERSION); return 0; }
    if (argc >= 2 && strcmp(argv[1], "diag") == 0) {
        printf("# FM Radio 3GS — diagnostic passif (aucune commande matérielle envoyée)\n");
        diag_system();
        diag_processes();
        diag_bluetool();
        diag_dev();
        diag_iokit();
        diag_verdict();
        return 0;
    }
    if (argc >= 3 && strcmp(argv[1], "hci-probe") == 0 && strcmp(argv[2], "--confirm") == 0)
        return hci_probe();
    if (argc >= 3 && strcmp(argv[1], "fm-probe") == 0 && strcmp(argv[2], "--confirm") == 0) {
        printf("# FM Radio 3GS — sonde FM (lecture seule)\n");
        return fm_probe();
    }
    if (argc >= 4 && strcmp(argv[1], "fm-tune") == 0 && strcmp(argv[2], "--confirm") == 0) {
        printf("# FM Radio 3GS — test de syntonisation FM\n");
        return fm_tune((int)strtol(argv[3], NULL, 10));
    }
    fprintf(stderr, "usage: %s diag | hci-probe --confirm | fm-probe --confirm | fm-tune --confirm KHZ | version\n", argv[0]);
    return 64;
}
