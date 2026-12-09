#include "hci.h"
#include <string.h>

static const uint16_t allowed[] = {
    HCI_OP_READ_LOCAL_VERSION, HCI_OP_READ_LOCAL_FEATURES, HCI_OP_READ_BD_ADDR, HCI_OP_READ_LOCAL_NAME
};

int hci_opcode_is_allowed(uint16_t op) {
    size_t i;
    for (i = 0; i < sizeof(allowed) / sizeof(allowed[0]); i++)
        if (allowed[i] == op) return 1;
    return 0;
}

const char *hci_opcode_name(uint16_t op) {
    switch (op) {
    case HCI_OP_READ_LOCAL_VERSION:  return "Read_Local_Version_Information";
    case HCI_OP_READ_LOCAL_FEATURES: return "Read_Local_Supported_Features";
    case HCI_OP_READ_BD_ADDR:        return "Read_BD_ADDR";
    case HCI_OP_READ_LOCAL_NAME:     return "Read_Local_Name";
    default:                         return "(refusée)";
    }
}

int hci_build_command(uint16_t op, const uint8_t *params, uint8_t plen, uint8_t *out, size_t cap) {
    if (!hci_opcode_is_allowed(op)) return -1;
    if (cap < (size_t)plen + 4) return -1;
    out[0] = HCI_H4_COMMAND;
    out[1] = (uint8_t)(op & 0xFF);
    out[2] = (uint8_t)(op >> 8);
    out[3] = plen;
    if (plen) memcpy(out + 4, params, plen);
    return plen + 4;
}

void hci_parser_reset(hci_parser_t *p) { memset(p, 0, sizeof(*p)); }

int hci_parser_feed(hci_parser_t *p, uint8_t b, hci_event_t *out) {
    switch (p->state) {
    case 0:
        if (b == HCI_H4_EVENT) p->state = 1; else p->junk++;
        return 0;
    case 1: p->code = b; p->state = 2; return 0;
    case 2:
        p->len = b; p->pos = 0;
        if (b == 0) goto done;
        p->state = 3;
        return 0;
    default:
        p->buf[p->pos++] = b;
        if (p->pos < p->len) return 0;
    }
done:
    out->code = p->code;
    out->len = p->len;
    memcpy(out->params, p->buf, p->len);
    p->state = 0;
    return 1;
}

int hci_event_command_complete(const hci_event_t *ev, uint16_t *op, const uint8_t **ret, uint8_t *retlen) {
    if (ev->code != HCI_EV_COMMAND_COMPLETE || ev->len < 3) return -1;
    *op = (uint16_t)(ev->params[1] | (ev->params[2] << 8));
    *ret = ev->params + 3;
    *retlen = (uint8_t)(ev->len - 3);
    return 0;
}

int hci_parse_local_version(const uint8_t *r, uint8_t len, hci_local_version_t *v) {
    if (len < 9) return -1;
    v->status = r[0];
    v->hci_version = r[1];
    v->hci_revision = (uint16_t)(r[2] | (r[3] << 8));
    v->lmp_version = r[4];
    v->manufacturer = (uint16_t)(r[5] | (r[6] << 8));
    v->lmp_subversion = (uint16_t)(r[7] | (r[8] << 8));
    return 0;
}

const char *hci_manufacturer_name(uint16_t id) {
    switch (id) {
    case 10: return "Cambridge Silicon Radio";
    case 13: return "Texas Instruments";
    case 15: return "Broadcom";
    case 76: return "Apple";
    default: return "autre (voir Bluetooth SIG Assigned Numbers)";
    }
}

const char *hci_version_name(uint8_t v) {
    static const char *const n[] = { "1.0b", "1.1", "1.2", "2.0+EDR", "2.1+EDR", "3.0+HS", "4.0", "4.1", "4.2", "5.0" };
    return v < sizeof(n) / sizeof(n[0]) ? n[v] : "?";
}
