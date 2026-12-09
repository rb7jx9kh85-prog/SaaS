/* RDS (IEC 62106 / EN 50067) group decoder: PI, PTY, TP/TA, PS (groups 0A/0B), RadioText (2A/2B).
 * Pure software. It is fed with blocks that a tuner would deliver; it never invents data. */
#ifndef RDS_H
#define RDS_H
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint16_t pi;
    int      pi_valid;
    int      pty;            /* -1 unknown */
    int      tp, ta;
    char     ps[9];          /* confirmed Programme Service name (raw RDS chars), NUL terminated */
    int      ps_valid;
    char     rt[65];         /* RadioText (raw RDS chars) */
    int      rt_valid;
    /* internal */
    char     ps_work[8];  uint8_t ps_seen;   char ps_prev[8]; int ps_prev_ok;
    char     rt_work[64]; uint32_t rt_seen_a; uint32_t rt_seen_b; int rt_ab; int rt_is_b; int rt_len;
    unsigned groups, errors;
} rds_state_t;

void rds_reset(rds_state_t *s);
/* blocks[0..3] = A,B,C,D. block_ok[i] != 0 if the block passed the tuner's error check.
 * Returns 1 if PS or RT changed. */
int  rds_feed_group(rds_state_t *s, const uint16_t blocks[4], const int block_ok[4]);
/* Converts an RDS-charset string (basic G0 + common accented letters 0x80..0x9F) to UTF-8. */
void rds_to_utf8(const char *rds, size_t n, char *out, size_t outcap);
const char *rds_pty_name_fr(int pty);

#endif
