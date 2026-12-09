/* Host unit tests for the portable core. Run: make -C tests */
#include <stdio.h>
#include <string.h>
#include "../core/fm_band.h"
#include "../core/rds.h"
#include "../core/hci.h"
#include "../core/bt_script.h"
#include "../core/bcm_fm.h"

static int failures = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void test_band(void) {
    char b[16];
    double acc;
    CHECK(fm_channel_count() == 206);
    CHECK(fm_clamp(80000) == 87500 && fm_clamp(120000) == 108000);
    CHECK(fm_snap(101149) == 101100 && fm_snap(101150) == 101200);
    CHECK(fm_step(87500, -1, 0) == 87500 && fm_step(87500, -1, 1) == 108000);
    CHECK(fm_step(108000, 1, 1) == 87500 && fm_step(100000, 5, 0) == 100500);
    fm_format(101100, b, sizeof b); CHECK(strcmp(b, "101.1") == 0);
    fm_format(87500, b, sizeof b);  CHECK(strcmp(b, "87.5") == 0);
    CHECK(fm_parse("94.6") == 94600 && fm_parse("108") == 108000);
    CHECK(fm_parse("80.0") == -1 && fm_parse("abc") == -1 && fm_parse("") == -1);
    CHECK(fm_fraction(87500) == 0.0 && fm_fraction(108000) == 1.0);
    CHECK(fm_from_fraction(0.5) == 97700 || fm_from_fraction(0.5) == 97800);
    acc = 50; CHECK(fm_wheel_steps(&acc, 18) == 2 && acc > 13.9 && acc < 14.1);
    acc = -37; CHECK(fm_wheel_steps(&acc, 18) == -2);
}

static void feed(rds_state_t *s, uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
    uint16_t blk[4]; int ok[4] = {1, 1, 1, 1};
    blk[0] = a; blk[1] = b; blk[2] = c; blk[3] = d;
    rds_feed_group(s, blk, ok);
}

static void send_ps(rds_state_t *s, const char *ps) {
    int seg;
    for (seg = 0; seg < 4; seg++) /* group 0A, PTY 10 (pop), TP=1 */
        feed(s, 0x4321, (uint16_t)(0x0000 | (1 << 10) | (10 << 5) | seg), 0, (uint16_t)((ps[seg * 2] << 8) | ps[seg * 2 + 1]));
}

static void test_rds(void) {
    rds_state_t s;
    const char *rt = "Bonjour RDS\r";
    char u[64];
    int seg;
    uint16_t blk[4] = {0x4321, 0, 0, 0}; int bad[4] = {1, 0, 1, 1};
    rds_reset(&s);
    send_ps(&s, "COULEUR3");
    CHECK(!s.ps_valid);                       /* needs confirmation */
    send_ps(&s, "COULEUR3");
    CHECK(s.ps_valid && strcmp(s.ps, "COULEUR3") == 0);
    CHECK(s.pi_valid && s.pi == 0x4321 && s.pty == 10 && s.tp == 1);
    for (seg = 0; seg < 3; seg++) {           /* group 2A, A/B = 0 */
        uint16_t c = (uint16_t)((rt[seg * 4] << 8) | rt[seg * 4 + 1]);
        uint16_t d = (uint16_t)((rt[seg * 4 + 2] << 8) | rt[seg * 4 + 3]);
        feed(&s, 0x4321, (uint16_t)(0x2000 | seg), c, d);
    }
    CHECK(s.rt_valid && strcmp(s.rt, "Bonjour RDS") == 0);
    rds_feed_group(&s, blk, bad);             /* corrupted block B is ignored */
    CHECK(s.errors == 1);
    rds_to_utf8("Caf\x82", 4, u, sizeof u); CHECK(strcmp(u, "Caf\xc3\xa9") == 0);
    CHECK(strcmp(rds_pty_name_fr(1), "Informations") == 0 && rds_pty_name_fr(40)[0] == 0);
}

static void test_hci(void) {
    uint8_t pkt[16];
    hci_parser_t p; hci_event_t ev;
    const uint8_t *ret; uint8_t rl; uint16_t op;
    hci_local_version_t v;
    /* Command Complete for Read_Local_Version: status 0, HCI 2.1 (4), rev 0x1234, LMP 4, Broadcom (15), sub 0x4106 */
    const uint8_t stream[] = { 0xAA, 0x04, 0x0E, 0x0C, 0x01, 0x01, 0x10, 0x00, 0x04, 0x34, 0x12, 0x04, 0x0F, 0x00, 0x06, 0x41 };
    int i, got = 0;
    CHECK(hci_build_command(HCI_OP_READ_LOCAL_VERSION, NULL, 0, pkt, sizeof pkt) == 4);
    CHECK(pkt[0] == 0x01 && pkt[1] == 0x01 && pkt[2] == 0x10 && pkt[3] == 0);
    CHECK(hci_build_command(0x0C03, NULL, 0, pkt, sizeof pkt) == -1);   /* HCI_Reset refused */
    CHECK(hci_build_command(0xFC15, NULL, 0, pkt, sizeof pkt) == -1);   /* any vendor command refused */
    CHECK(hci_build_command(0xFC00, NULL, 0, pkt, sizeof pkt) == -1);
    hci_parser_reset(&p);
    for (i = 0; i < (int)sizeof stream; i++) got += hci_parser_feed(&p, stream[i], &ev);
    CHECK(got == 1 && p.junk == 1);
    CHECK(hci_event_command_complete(&ev, &op, &ret, &rl) == 0 && op == HCI_OP_READ_LOCAL_VERSION);
    CHECK(hci_parse_local_version(ret, rl, &v) == 0 && v.status == 0 && v.manufacturer == 15);
    CHECK(v.hci_revision == 0x1234 && v.lmp_subversion == 0x4106);
    CHECK(strcmp(hci_manufacturer_name(15), "Broadcom") == 0 && strcmp(hci_version_name(4), "2.1+EDR") == 0);
}

static void test_script(void) {
    bt_script_info_t in;
    const char *dev; int baud;
    const char *txt = "# comment /dev/ignored 115200\ndevice -D /dev/uart.bluetooth\nspeed 3000000\nfw BCM4325.hcd\n";
    bt_script_init(&in);
    bt_script_scan(txt, strlen(txt), &in);
    CHECK(in.ndev == 1 && strcmp(in.devices[0], "/dev/uart.bluetooth") == 0);
    CHECK(in.nbaud == 1 && in.bauds[0] == 3000000);
    CHECK(in.nfw == 1 && strcmp(in.firmware[0], "BCM4325.hcd") == 0);
    CHECK(bt_script_unambiguous(&in, &dev, &baud) == 1 && baud == 3000000);
    bt_script_scan("x 115200\n", 9, &in);
    CHECK(bt_script_unambiguous(&in, &dev, &baud) == 0);       /* two bauds: refuse to guess */
    CHECK(bt_is_standard_baud(921600) && !bt_is_standard_baud(12345));
}

static void test_bcm_fm(void) {
    uint8_t lo, hi, p[16];
    int v;
    /* 100.0 MHz -> 36000 = 0x8CA0 (matches the calculator relayed by the user) */
    CHECK(bcm_fm_freq_to_regs(100000, &lo, &hi) == 0 && lo == 0xA0 && hi == 0x8C);
    CHECK(bcm_fm_regs_to_freq(0xA0, 0x8C) == 100000);
    CHECK(bcm_fm_freq_to_regs(87500, &lo, &hi) == 0 && bcm_fm_regs_to_freq(lo, hi) == 87500);
    CHECK(bcm_fm_freq_to_regs(108000, &lo, &hi) == 0 && bcm_fm_regs_to_freq(lo, hi) == 108000);
    CHECK(bcm_fm_freq_to_regs(76000, &lo, &hi) == -1 && bcm_fm_freq_to_regs(108100, &lo, &hi) == -1);
    CHECK(bcm_fm_build_read(0x00, p, sizeof p) == 7);
    CHECK(p[0] == 0x01 && p[1] == 0x15 && p[2] == 0xFC && p[3] == 3 && p[4] == 0x00 && p[5] == 0x01 && p[6] == 1);
    CHECK(bcm_fm_build_read(0x0F, p, sizeof p) == -1);          /* not on the allow-list */
    CHECK(bcm_fm_build_read(0x80, p, sizeof p) == -1);
    CHECK(bcm_fm_build_power(1, p, sizeof p) == 7 && p[4] == 0x00 && p[5] == 0x00 && p[6] == 0x01);
    CHECK(bcm_fm_build_power(0, p, sizeof p) == 7 && p[6] == 0x00);
    CHECK(bcm_fm_build_freq_byte(100000, 0, p, sizeof p) == 7 && p[4] == 0x0A && p[6] == 0xA0);
    CHECK(bcm_fm_build_freq_byte(100000, 1, p, sizeof p) == 7 && p[4] == 0x0B && p[6] == 0x8C);
    CHECK(bcm_fm_build_freq_byte(50000, 0, p, sizeof p) == -1);
    CHECK(bcm_fm_build_tune_preset(p, sizeof p) == 7 && p[4] == 0x09 && p[5] == 0x00 && p[6] == 0x01);
    CHECK(bcm_fm_build_read(0x00, p, 6) == -1);                   /* buffer too small */
    { const uint8_t r[] = { 0x00, 0x00, 0x01 }; CHECK(bcm_fm_reply(r, 3, &v) == 0 && v == 0x01); }
    { const uint8_t r[] = { 0x01 }; CHECK(bcm_fm_reply(r, 1, &v) == 1 && v == -1); }
    CHECK(hci_opcode_is_allowed(BCM_OP_FM_REG) == 0);              /* generic builder still refuses it */
}

int main(void) {
    test_band(); test_rds(); test_hci(); test_script(); test_bcm_fm();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
