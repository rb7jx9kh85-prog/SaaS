/* Read-only scanner for the Bluetooth bring-up scripts shipped by Apple in /etc/bluetool.
 * The syntax of those scripts is not publicly documented, so this only extracts candidates
 * (device paths, standard baud rates) and never guesses when the result is ambiguous. */
#ifndef BT_SCRIPT_H
#define BT_SCRIPT_H
#include <stddef.h>

#define BT_SCRIPT_MAX_DEV  4
#define BT_SCRIPT_MAX_BAUD 8

typedef struct {
    char devices[BT_SCRIPT_MAX_DEV][64];
    int  ndev;
    int  bauds[BT_SCRIPT_MAX_BAUD];
    int  nbaud;
    char firmware[2][128];      /* *.hcd references */
    int  nfw;
} bt_script_info_t;

void bt_script_init(bt_script_info_t *info);
void bt_script_scan(const char *text, size_t len, bt_script_info_t *info);
int  bt_is_standard_baud(long v);
/* Returns 1 and fills dev/baud only if exactly one device and one baud rate were found. */
int  bt_script_unambiguous(const bt_script_info_t *info, const char **dev, int *baud);

#endif
