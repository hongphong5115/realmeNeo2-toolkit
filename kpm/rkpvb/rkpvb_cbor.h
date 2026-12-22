/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * rkpvb_cbor.h - Pure-byte CBOR surgery on RKP provisioning-info extension.
 * Derived from Najip/RKP-Mfr-Auto-Match (GPL-2.0).
 * Atomic-context safe: zero allocations, bounded depth <= 16.
 */
#ifndef _RKPVB_CBOR_H_
#define _RKPVB_CBOR_H_

#define CBOR_MAX_DEPTH 16

static int rkp_is_vb_word(const unsigned char *p, int n)
{
    if (n == 5 && memcmp(p, "green", 5) == 0)
        return 1;
    if (n == 6 && memcmp(p, "orange", 6) == 0)
        return 1;
    if (n == 6 && memcmp(p, "yellow", 6) == 0)
        return 1;
    if (n == 3 && memcmp(p, "red", 3) == 0)
        return 1;
    return 0;
}

static int rkp_cbor_head(const unsigned char *p, int avail, uint64_t *arg, int *hdr)
{
    int ai, n, i;
    uint64_t v = 0;

    if (avail < 1)
        return -1;
    ai = p[0] & 0x1f;
    if (ai < 24) {
        *arg = (uint64_t)ai;
        *hdr = 1;
        return p[0] >> 5;
    }
    if (ai > 27)
        return -1;
    n = 1 << (ai - 24);
    if (avail < 1 + n)
        return -1;
    for (i = 1; i <= n; i++)
        v = (v << 8) | (uint64_t)p[i];
    *arg = v;
    *hdr = 1 + n;
    return p[0] >> 5;
}

static int rkp_cbor_item_len(const unsigned char *p, int avail, int depth)
{
    uint64_t arg, i, count;
    int hdr, mt, n, each;

    if (depth > CBOR_MAX_DEPTH)
        return 0;
    mt = rkp_cbor_head(p, avail, &arg, &hdr);
    if (mt < 0)
        return 0;
    switch (mt) {
    case 0:
    case 1:
    case 7:
        return hdr;
    case 2:
    case 3:
        return arg <= (uint64_t)(avail - hdr) ? hdr + (int)arg : 0;
    case 4:
    case 5:
        if (arg > (uint64_t)avail)
            return 0;
        count = (mt == 5) ? (arg * 2ULL) : arg;
        n = hdr;
        for (i = 0; i < count; i++) {
            each = rkp_cbor_item_len(p + n, avail - n, depth + 1);
            if (!each)
                return 0;
            n += each;
        }
        return n;
    case 6:
        each = rkp_cbor_item_len(p + hdr, avail - hdr, depth + 1);
        return each ? (hdr + each) : 0;
    default:
        return 0;
    }
}

/*
 * Edit buf in place if it is the RKP provisioning CBOR map with vb_state at key 8.
 * Returns the (possibly smaller) length; *did_edit is set to 1 if any byte changed.
 */
static int rkp_patch_vb(unsigned char *buf, int len, int *did_edit)
{
    uint64_t pairs, kval, vval, i;
    int hdr, khdr, vhdr, kmt, vmt, klen, vlen, off, keypos;

    *did_edit = 0;
    if (rkp_cbor_head(buf, len, &pairs, &hdr) != 5 || pairs > (uint64_t)len)
        return len;

    off = hdr;
    for (i = 0; i < pairs; i++) {
        keypos = off;
        klen = rkp_cbor_item_len(buf + off, len - off, 1);
        if (!klen)
            return len;
        kmt = rkp_cbor_head(buf + off, len - off, &kval, &khdr);
        off += klen;

        vlen = rkp_cbor_item_len(buf + off, len - off, 1);
        if (!vlen)
            return len;
        vmt = rkp_cbor_head(buf + off, len - off, &vval, &vhdr);

        if (kmt == 0 && kval == 8ULL && vmt == 3 &&
            rkp_is_vb_word(buf + off + vhdr, (int)vval)) {
            if (vval == 5ULL)
                return len; /* already "green" */
            if (vval > 5ULL) {
                int tail = off + vlen;
                int shrink = vlen - 6;
                buf[off] = 0x65; /* major 3 (text string), len 5 */
                memcpy(buf + off + 1, "green", 5);
                if (shrink > 0 && tail < len)
                    memmove(buf + off + 6, buf + tail, (size_t)(len - tail));
                *did_edit = 1;
                return len - shrink;
            }
            /* "red" (3 bytes): hide key 8 -> 9 */
            buf[keypos + khdr - 1] = 0x09;
            *did_edit = 1;
            return len;
        }
        off += vlen;
    }
    return len;
}

#endif /* _RKPVB_CBOR_H_ */
