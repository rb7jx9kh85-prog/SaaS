/* BCM4325 FM receiver register access over HCI — UNVERIFIED on Apple firmware.
 *
 * Source (reverse engineering, not a Broadcom/Apple document): Android work on Broadcom combo chips
 * (AOTR diary, January 2011; AndroidFM by Mike Reid), relayed by the user. The Broadcom datasheet
 * 4325-DS04-R only states that the FM core is controlled "over HCI or BSC/I2C"; the command set
 * itself (4325-QSG100-X / 4325-AN400-X) is not public.
 *
 *   vendor command  OGF 0x3F / OCF 0x15  -> opcode 0xFC15
 *   write           params: reg, 0x00, value
 *   read            params: reg, 0x01, length
 *   0x00  FM/RDS system (bit 0 = FM power, per Android practice)
 *   0x01  FM control
 *   0x09  search/tune mode (0x01 = preset: tune to FREQ)
 *   0x0A  frequency, low byte     value = kHz - 64000, little endian
 *   0x0B  frequency, high byte
 *
 * SAFETY: only the builders below can produce an 0xFC15 packet, and they accept only the reads and
 * writes listed here. No other vendor command, no HCI_Reset, no firmware or NVRAM access. Every
 * register lives in the chip's volatile state: a Bluetooth restart or a reboot clears it. */
#ifndef BCM_FM_H
#define BCM_FM_H
#include <stdint.h>
#include <stddef.h>

#define BCM_OP_FM_REG       0xFC15
#define BCM_FM_REG_SYSTEM   0x00
#define BCM_FM_REG_CTRL     0x01
#define BCM_FM_REG_TUNE     0x09
#define BCM_FM_REG_FREQ_LO  0x0A
#define BCM_FM_REG_FREQ_HI  0x0B
#define BCM_FM_TUNE_PRESET  0x01
#define BCM_FM_FREQ_OFFSET_KHZ 64000

/* kHz (87500..108000) -> register bytes. Returns -1 outside the band. */
int bcm_fm_freq_to_regs(int khz, uint8_t *lo, uint8_t *hi);
int bcm_fm_regs_to_freq(uint8_t lo, uint8_t hi);

int bcm_fm_read_allowed(uint8_t reg);
/* Each returns the H4 packet length, or -1 when the request is not on the allow-list. */
int bcm_fm_build_read(uint8_t reg, uint8_t *out, size_t cap);
int bcm_fm_build_power(int on, uint8_t *out, size_t cap);
int bcm_fm_build_freq_byte(int khz, int high, uint8_t *out, size_t cap);
int bcm_fm_build_tune_preset(uint8_t *out, size_t cap);

/* Command Complete return parameters of 0xFC15. ret[0] is the HCI status (standard). The layout of
 * the rest is NOT documented: by hypothesis the register value is the last byte. Returns the status. */
int bcm_fm_reply(const uint8_t *ret, uint8_t retlen, int *value);
const char *hci_status_name(uint8_t status);

#endif
