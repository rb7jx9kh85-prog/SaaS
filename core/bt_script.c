#include "bt_script.h"
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

static const long std_bauds[] = { 57600, 115200, 230400, 460800, 921600, 1000000, 1500000,
                                  2000000, 2500000, 3000000, 3250000, 3500000, 4000000 };

int bt_is_standard_baud(long v) {
    size_t i;
    for (i = 0; i < sizeof(std_bauds) / sizeof(std_bauds[0]); i++)
        if (std_bauds[i] == v) return 1;
    return 0;
}

void bt_script_init(bt_script_info_t *info) { memset(info, 0, sizeof(*info)); }

static int is_tok(char c) { return isalnum((unsigned char)c) || c == '/' || c == '.' || c == '_' || c == '-' || c == ','; }

static void add_dev(bt_script_info_t *in, const char *s, size_t n) {
    int i;
    if (n >= sizeof(in->devices[0])) return;
    for (i = 0; i < in->ndev; i++)
        if (strlen(in->devices[i]) == n && strncmp(in->devices[i], s, n) == 0) return;
    if (in->ndev >= BT_SCRIPT_MAX_DEV) return;
    memcpy(in->devices[in->ndev], s, n);
    in->devices[in->ndev][n] = 0;
    in->ndev++;
}

static void add_baud(bt_script_info_t *in, long v) {
    int i;
    for (i = 0; i < in->nbaud; i++) if (in->bauds[i] == v) return;
    if (in->nbaud < BT_SCRIPT_MAX_BAUD) in->bauds[in->nbaud++] = (int)v;
}

static void add_fw(bt_script_info_t *in, const char *s, size_t n) {
    if (in->nfw >= 2 || n >= sizeof(in->firmware[0])) return;
    memcpy(in->firmware[in->nfw], s, n);
    in->firmware[in->nfw][n] = 0;
    in->nfw++;
}

void bt_script_scan(const char *t, size_t len, bt_script_info_t *in) {
    size_t i = 0;
    while (i < len) {
        size_t start, n;
        if (t[i] == '#') {                         /* skip comments */
            while (i < len && t[i] != '\n') i++;
            continue;
        }
        if (!is_tok(t[i])) { i++; continue; }
        start = i;
        while (i < len && is_tok(t[i])) i++;
        n = i - start;
        if (n > 5 && strncmp(t + start, "/dev/", 5) == 0) {
            add_dev(in, t + start, n);
        } else if (n > 4 && strncmp(t + i - 4, ".hcd", 4) == 0) {
            add_fw(in, t + start, n);
        } else {
            size_t k; int digits = 1;
            for (k = 0; k < n; k++) if (!isdigit((unsigned char)t[start + k])) { digits = 0; break; }
            if (digits && n >= 5 && n <= 7) {
                char tmp[8];
                long v;
                memcpy(tmp, t + start, n); tmp[n] = 0;
                v = strtol(tmp, NULL, 10);
                if (bt_is_standard_baud(v)) add_baud(in, v);
            }
        }
    }
}

int bt_script_unambiguous(const bt_script_info_t *in, const char **dev, int *baud) {
    if (in->ndev != 1 || in->nbaud != 1) return 0;
    *dev = in->devices[0];
    *baud = in->bauds[0];
    return 1;
}
