#include "bcm_fm.h"
#include <string.h>

int bcm_fm_freq_to_regs(int khz, uint8_t *lo, uint8_t *hi) {
    int v;
    if (khz < 87500 || khz > 108000) return -1;
    v = khz - BCM_FM_FREQ_OFFSET_KHZ;
    *lo = (uint8_t)(v & 0xFF);
    *hi = (uint8_t)((v >> 8) & 0xFF);
    return 0;
}

int bcm_fm_regs_to_freq(uint8_t lo, uint8_t hi) { return (lo | (hi << 8)) + BCM_FM_FREQ_OFFSET_KHZ; }

int bcm_fm_read_allowed(uint8_t reg) {
    return reg == BCM_FM_REG_SYSTEM || reg == BCM_FM_REG_CTRL || reg == BCM_FM_REG_TUNE ||
           reg == BCM_FM_REG_FREQ_LO || reg == BCM_FM_REG_FREQ_HI;
}

static int frame(uint8_t reg, uint8_t rw, uint8_t val, uint8_t *out, size_t cap) {
    if (cap < 7) return -1;
    out[0] = 0x01;                          /* H4 command */
    out[1] = BCM_OP_FM_REG & 0xFF;
    out[2] = BCM_OP_FM_REG >> 8;
    out[3] = 3;
    out[4] = reg; out[5] = rw; out[6] = val;
    return 7;
}

int bcm_fm_build_read(uint8_t reg, uint8_t *out, size_t cap) {
    if (!bcm_fm_read_allowed(reg)) return -1;
    return frame(reg, 0x01, 1, out, cap);
}

int bcm_fm_build_power(int on, uint8_t *out, size_t cap) {
    return frame(BCM_FM_REG_SYSTEM, 0x00, on ? 0x01 : 0x00, out, cap);
}

int bcm_fm_build_freq_byte(int khz, int high, uint8_t *out, size_t cap) {
    uint8_t lo, hi;
    if (bcm_fm_freq_to_regs(khz, &lo, &hi) != 0) return -1;
    return high ? frame(BCM_FM_REG_FREQ_HI, 0x00, hi, out, cap) : frame(BCM_FM_REG_FREQ_LO, 0x00, lo, out, cap);
}

int bcm_fm_build_tune_preset(uint8_t *out, size_t cap) {
    return frame(BCM_FM_REG_TUNE, 0x00, BCM_FM_TUNE_PRESET, out, cap);
}

int bcm_fm_reply(const uint8_t *ret, uint8_t retlen, int *value) {
    if (retlen < 1) return -1;
    *value = retlen >= 2 ? ret[retlen - 1] : -1;
    return ret[0];
}

const char *hci_status_name(uint8_t s) {
    switch (s) {
    case 0x00: return "succès";
    case 0x01: return "commande inconnue du firmware";
    case 0x0C: return "commande refusée (état du contrôleur)";
    case 0x11: return "fonction non prise en charge";
    case 0x12: return "paramètres invalides";
    default:   return "autre code d'erreur HCI";
    }
}
