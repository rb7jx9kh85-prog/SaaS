#include "rds.h"
#include <string.h>

void rds_reset(rds_state_t *s) {
    memset(s, 0, sizeof(*s));
    s->pty = -1;
    s->rt_ab = -1;
    memset(s->ps_work, ' ', sizeof(s->ps_work));
    memset(s->rt_work, ' ', sizeof(s->rt_work));
}

static void set_ps_char(rds_state_t *s, int pos, uint8_t c) {
    if (c < 0x20) c = ' ';
    s->ps_work[pos] = (char)c;
}

static int handle_ps(rds_state_t *s, uint16_t b, uint16_t d) {
    int seg = b & 0x3;
    set_ps_char(s, seg * 2, (uint8_t)(d >> 8));
    set_ps_char(s, seg * 2 + 1, (uint8_t)(d & 0xFF));
    s->ps_seen |= (uint8_t)(1u << seg);
    if (s->ps_seen == 0x0F) {
        s->ps_seen = 0;
        /* A PS is accepted only once the same 8 characters were received twice in a row. */
        if (s->ps_prev_ok && memcmp(s->ps_prev, s->ps_work, 8) == 0) {
            if (!s->ps_valid || memcmp(s->ps, s->ps_work, 8) != 0) {
                memcpy(s->ps, s->ps_work, 8);
                s->ps[8] = 0;
                s->ps_valid = 1;
                return 1;
            }
        }
        memcpy(s->ps_prev, s->ps_work, 8);
        s->ps_prev_ok = 1;
    }
    return 0;
}

static int rt_commit(rds_state_t *s, int len) {
    int i;
    char tmp[65];
    for (i = 0; i < len && i < 64; i++) tmp[i] = s->rt_work[i];
    while (i > 0 && tmp[i - 1] == ' ') i--;
    tmp[i] = 0;
    if (!s->rt_valid || strcmp(tmp, s->rt) != 0) {
        memcpy(s->rt, tmp, (size_t)i + 1);
        s->rt_valid = 1;
        return 1;
    }
    return 0;
}

static int put_rt(rds_state_t *s, int pos, uint8_t c, int *end_found) {
    if (c == 0x0D) { *end_found = pos; return 0; }  /* end-of-text marker */
    if (c < 0x20) c = ' ';
    s->rt_work[pos] = (char)c;
    return 0;
}

static int handle_rt(rds_state_t *s, int version_b, uint16_t b, uint16_t c, uint16_t d, int c_ok) {
    int ab = (b >> 4) & 1;
    int seg = b & 0xF;
    int end = -1, changed = 0;
    uint32_t full;
    if (s->rt_ab != -1 && s->rt_ab != ab) {          /* text A/B flag toggled: new message */
        memset(s->rt_work, ' ', sizeof(s->rt_work));
        s->rt_seen_a = 0;
    }
    s->rt_ab = ab;
    s->rt_is_b = version_b;
    if (!version_b) {
        if (!c_ok) return 0;
        put_rt(s, seg * 4 + 0, (uint8_t)(c >> 8), &end);
        if (end < 0) put_rt(s, seg * 4 + 1, (uint8_t)(c & 0xFF), &end);
        if (end < 0) put_rt(s, seg * 4 + 2, (uint8_t)(d >> 8), &end);
        if (end < 0) put_rt(s, seg * 4 + 3, (uint8_t)(d & 0xFF), &end);
        s->rt_seen_a |= (1u << seg);
        if (end >= 0) {
            full = (seg == 31) ? 0xFFFFFFFFu : ((1u << (seg + 1)) - 1);
            if ((s->rt_seen_a & full) == full) changed = rt_commit(s, end);
        } else if ((s->rt_seen_a & 0xFFFFu) == 0xFFFFu) {
            changed = rt_commit(s, 64);
        }
    } else {
        put_rt(s, seg * 2 + 0, (uint8_t)(d >> 8), &end);
        if (end < 0) put_rt(s, seg * 2 + 1, (uint8_t)(d & 0xFF), &end);
        s->rt_seen_a |= (1u << seg);
        if (end >= 0) {
            full = (1u << (seg + 1)) - 1;
            if ((s->rt_seen_a & full) == full) changed = rt_commit(s, end);
        } else if ((s->rt_seen_a & 0xFFFFu) == 0xFFFFu) {
            changed = rt_commit(s, 32);
        }
    }
    return changed;
}

int rds_feed_group(rds_state_t *s, const uint16_t blk[4], const int ok[4]) {
    int type, version_b;
    uint16_t b;
    s->groups++;
    if (!ok[1]) { s->errors++; return 0; }   /* block B carries the group type: required */
    b = blk[1];
    type = b >> 12;
    version_b = (b >> 11) & 1;
    if (ok[0]) { s->pi = blk[0]; s->pi_valid = 1; }
    s->pty = (b >> 5) & 0x1F;
    s->tp = (b >> 10) & 1;
    if (type == 0) {
        s->ta = (b >> 4) & 1;
        if (!ok[3]) { s->errors++; return 0; }
        return handle_ps(s, b, blk[3]);
    }
    if (type == 2) {
        if (!ok[3]) { s->errors++; return 0; }
        return handle_rt(s, version_b, b, blk[2], blk[3], ok[2]);
    }
    return 0;
}

/* RDS G0 code table: 0x20..0x7D mostly ASCII; 0x24 is the currency sign, 0x5E/0x60/0x7E differ. */
static const char *const rds_high[32] = {
    "\xc3\xa1","\xc3\xa0","\xc3\xa9","\xc3\xa8","\xc3\xad","\xc3\xac","\xc3\xb3","\xc3\xb2",
    "\xc3\xba","\xc3\xb9","\xc3\x91","\xc3\x87","\xc5\x9e","\xc3\x9f","\xc2\xa1","\xc4\xb2",
    "\xc3\xa2","\xc3\xa4","\xc3\xaa","\xc3\xab","\xc3\xae","\xc3\xaf","\xc3\xb4","\xc3\xb6",
    "\xc3\xbb","\xc3\xbc","\xc3\xb1","\xc3\xa7","\xc5\x9f","\xc4\x9f","\xc4\xb1","\xc4\xb3"
};

void rds_to_utf8(const char *in, size_t n, char *out, size_t cap) {
    size_t i, o = 0;
    if (cap == 0) return;
    for (i = 0; i < n && in[i]; i++) {
        unsigned char c = (unsigned char)in[i];
        const char *rep = NULL;
        char one[2] = {0, 0};
        if (c == 0x24) rep = "\xc2\xa4";
        else if (c == 0x5E) rep = "\xe2\x80\x95";
        else if (c == 0x60) rep = "\xe2\x80\x96";
        else if (c == 0x7E) rep = "\xc2\xaf";
        else if (c >= 0x20 && c <= 0x7D) { one[0] = (char)c; rep = one; }
        else if (c >= 0x80 && c <= 0x9F) rep = rds_high[c - 0x80];
        else rep = "?";
        while (*rep && o + 1 < cap) out[o++] = *rep++;
    }
    out[o] = 0;
}

static const char *const pty_fr[32] = {
    "Aucun", "Informations", "Actualité", "Info pratique", "Sport", "Éducation", "Théâtre", "Culture",
    "Sciences", "Divers", "Pop", "Rock", "Easy listening", "Classique léger", "Classique", "Autre musique",
    "Météo", "Finance", "Jeunesse", "Société", "Religion", "Ligne ouverte", "Voyage", "Loisirs",
    "Jazz", "Country", "Musique nationale", "Oldies", "Folk", "Documentaire", "Test alarme", "Alarme"
};

const char *rds_pty_name_fr(int pty) {
    if (pty < 0 || pty > 31) return "";
    return pty_fr[pty];
}
