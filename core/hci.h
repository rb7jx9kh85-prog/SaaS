/* Bluetooth HCI H4 (UART) framing, as defined by the Bluetooth Core Specification
 * (Vol 4 Part A "UART transport layer", Vol 2 Part E "HCI functional specification").
 *
 * SAFETY: hci_build_command() refuses every opcode that is not in the read-only whitelist
 * below. No vendor-specific (OGF 0x3F) command is allowed: none of the Broadcom FM commands
 * could be verified from a primary source, so none is shipped. */
#ifndef HCI_H
#define HCI_H
#include <stdint.h>
#include <stddef.h>

#define HCI_H4_COMMAND 0x01
#define HCI_H4_EVENT   0x04

#define HCI_EV_COMMAND_COMPLETE 0x0E
#define HCI_EV_COMMAND_STATUS   0x0F

#define HCI_OPCODE(ogf, ocf) ((uint16_t)(((ogf) << 10) | (ocf)))
/* Informational parameters (OGF 0x04) and Controller & Baseband (OGF 0x03): read-only. */
#define HCI_OP_READ_LOCAL_VERSION HCI_OPCODE(0x04, 0x0001)  /* 0x1001 */
#define HCI_OP_READ_LOCAL_FEATURES HCI_OPCODE(0x04, 0x0003) /* 0x1003 */
#define HCI_OP_READ_BD_ADDR       HCI_OPCODE(0x04, 0x0009)  /* 0x1009 */
#define HCI_OP_READ_LOCAL_NAME    HCI_OPCODE(0x03, 0x0014)  /* 0x0C14 */

int hci_opcode_is_allowed(uint16_t opcode);
const char *hci_opcode_name(uint16_t opcode);
/* Builds an H4 command packet. Returns the packet length, or -1 if refused / too small. */
int hci_build_command(uint16_t opcode, const uint8_t *params, uint8_t plen, uint8_t *out, size_t cap);

typedef struct { uint8_t code; uint8_t len; uint8_t params[255]; } hci_event_t;
typedef struct { int state; uint8_t code, len, pos; uint8_t buf[255]; unsigned junk; } hci_parser_t;

void hci_parser_reset(hci_parser_t *p);
/* Returns 1 when *out holds a complete event, 0 if more bytes are needed. Bytes that are not
 * part of an H4 event are counted in p->junk and skipped. */
int  hci_parser_feed(hci_parser_t *p, uint8_t byte, hci_event_t *out);

/* Command Complete: fills opcode and return parameters. Returns 0 on success. */
int hci_event_command_complete(const hci_event_t *ev, uint16_t *opcode, const uint8_t **ret, uint8_t *retlen);

typedef struct {
    uint8_t status, hci_version, lmp_version;
    uint16_t hci_revision, manufacturer, lmp_subversion;
} hci_local_version_t;

int hci_parse_local_version(const uint8_t *ret, uint8_t len, hci_local_version_t *out);
const char *hci_manufacturer_name(uint16_t id);
const char *hci_version_name(uint8_t v);

#endif
