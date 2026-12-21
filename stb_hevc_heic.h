/*
 * stb_hevc_heic.h - minimal HEIF/HEIC container parser and decoder glue.
 */
#ifndef STB_HEVC_HEIC_H
#define STB_HEVC_HEIC_H

#include "stb_hevc_decode.h"

#define STB_HEIC_MAX_ITEMS 256
#define STB_HEIC_MAX_EXTENTS 8
#define STB_HEIC_MAX_PROPS 64
#define STB_HEIC_MAX_ASSOC 16
#define STB_HEIC_MAX_AUX 64
#define STB_HEIC_MAX_DIMG 512

struct stb_heic_extent {
    stbv_u64 off;
    stbv_u64 len;
    int method;
};

struct stb_heic_item {
    int id;
    char type[4];
    int has_type;
    int extent_count;
    struct stb_heic_extent ext[STB_HEIC_MAX_EXTENTS];
};

struct stb_heic_prop {
    stbv_u32 type;
    const stbv_u8 *data;
    size_t size;
    int width, height;
    int colr_primaries, colr_transfer, colr_matrix, colr_full_range;
    int has_colr;
    int has_clap;
    int clap_wN, clap_wD, clap_hN, clap_hD;
    int clap_horizN, clap_horizD, clap_vertN, clap_vertD;
    int irot_angle;
    int imir_axis;
};

struct stb_heic_file {
    const stbv_u8 *file;
    size_t size;
    int primary_id;
    int item_count;
    struct stb_heic_item items[STB_HEIC_MAX_ITEMS];
    int prop_count;
    struct stb_heic_prop props[STB_HEIC_MAX_PROPS];
    int assoc_count;
    struct {
        int item_id;
        int count;
        int idx[STB_HEIC_MAX_ASSOC];
    } assoc[STB_HEIC_MAX_ITEMS];
    int aux_count;
    int aux_from[STB_HEIC_MAX_AUX];
    int aux_to[STB_HEIC_MAX_AUX];
    int dimg_count;
    int dimg_from[STB_HEIC_MAX_DIMG];
    int dimg_to[STB_HEIC_MAX_DIMG];
    int has_idat;
    size_t idat_data_off;
    size_t idat_size;
};

static stbv_u32 stb_heic_be32(const stbv_u8 *p)
{
    return ((stbv_u32)p[0] << 24) | ((stbv_u32)p[1] << 16) |
           ((stbv_u32)p[2] << 8) | (stbv_u32)p[3];
}

static stbv_u64 stb_heic_be64(const stbv_u8 *p)
{
    return ((stbv_u64)stb_heic_be32(p) << 32) | (stbv_u64)stb_heic_be32(p + 4);
}

static stbv_u64 stb_heic_read_uint(const stbv_u8 *p, int n)
{
    stbv_u64 v = 0;
    int i;
    for (i = 0; i < n; i++)
        v = (v << 8) | p[i];
    return v;
}

static int stb_heic_next_box(const stbv_u8 *data, size_t end, size_t *pos,
                             stbv_u32 *type, size_t *payload,
                             size_t *payload_size)
{
    size_t p = *pos;
    stbv_u32 sz32;
    stbv_u64 sz;
    size_t hdr = 8;
    if (p + 8 > end)
        return 0;
    sz32 = stb_heic_be32(data + p);
    *type = stb_heic_be32(data + p + 4);
    sz = sz32;
    if (sz32 == 1) {
        if (p + 16 > end)
            return -1;
        sz = stb_heic_be64(data + p + 8);
        hdr = 16;
    } else if (sz32 == 0) {
        sz = (stbv_u64)(end - p);
    }
    if (sz < (stbv_u64)hdr || sz > (stbv_u64)(end - p))
        return -1;
    *payload = p + hdr;
    *payload_size = (size_t)sz - hdr;
    *pos = p + (size_t)sz;
    return 1;
}

static struct stb_heic_item *stb_heic_get_item(struct stb_heic_file *f, int id,
                                               int create)
{
    int i;
    for (i = 0; i < f->item_count; i++)
        if (f->items[i].id == id)
            return &f->items[i];
    if (!create || f->item_count >= STB_HEIC_MAX_ITEMS)
        return 0;
    i = f->item_count++;
    memset(&f->items[i], 0, sizeof(f->items[i]));
    f->items[i].id = id;
    return &f->items[i];
}

static int stb_heic_parse_pitm(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    if (size < 6)
        return -1;
    if (p[0] == 0)
        f->primary_id = (int)stb_heic_read_uint(p + 4, 2);
    else {
        if (size < 8)
            return -1;
        f->primary_id = (int)stb_heic_read_uint(p + 4, 4);
    }
    return 0;
}

static int stb_heic_parse_iloc(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    int version;
    int offset_size, length_size, base_offset_size, index_size;
    size_t off;
    stbv_u32 item_count, ii;
    if (size < 6)
        return -1;
    version = p[0];
    offset_size = (p[4] >> 4) & 0xf;
    length_size = p[4] & 0xf;
    base_offset_size = (p[5] >> 4) & 0xf;
    index_size = p[5] & 0xf;
    off = 6;
    if (version == 1 || version == 2) {
        /* index_size applies only to extents (version 1/2) */
    } else {
        index_size = 0;
    }
    if (version < 2) {
        if (off + 2 > size) return -1;
        item_count = (stbv_u32)stb_heic_read_uint(p + off, 2);
        off += 2;
    } else {
        if (off + 4 > size) return -1;
        item_count = (stbv_u32)stb_heic_read_uint(p + off, 4);
        off += 4;
    }
    if (item_count > STB_HEIC_MAX_ITEMS * 4)
        return -1;
    for (ii = 0; ii < item_count; ii++) {
        int item_id;
        int method = 0;
        stbv_u64 base_offset = 0;
        int data_ref_index;
        int extent_count, ei;
        struct stb_heic_item *item;
        if (version < 2) {
            if (off + 2 > size) return -1;
            item_id = (int)stb_heic_read_uint(p + off, 2);
            off += 2;
        } else {
            if (off + 4 > size) return -1;
            item_id = (int)stb_heic_read_uint(p + off, 4);
            off += 4;
        }
        if (version == 1 || version == 2) {
            if (off + 2 > size) return -1;
            method = (int)(stb_heic_read_uint(p + off, 2) & 0xf);
            off += 2;
        }
        if (off + 2 > size) return -1;
        data_ref_index = (int)stb_heic_read_uint(p + off, 2);
        off += 2;
        (void)data_ref_index;
        if (off + (size_t)base_offset_size > size) return -1;
        base_offset = stb_heic_read_uint(p + off, base_offset_size);
        off += (size_t)base_offset_size;
        if (off + 2 > size) return -1;
        extent_count = (int)stb_heic_read_uint(p + off, 2);
        off += 2;
        item = stb_heic_get_item(f, item_id, 1);
        if (!item)
            return -1;
        item->extent_count = 0;
        for (ei = 0; ei < extent_count; ei++) {
            stbv_u64 ext_index = 0, ext_off = 0, ext_len = 0;
            if (off + (size_t)(index_size + offset_size + length_size) > size)
                return -1;
            if (index_size) {
                ext_index = stb_heic_read_uint(p + off, index_size);
                off += (size_t)index_size;
            }
            ext_off = stb_heic_read_uint(p + off, offset_size);
            off += (size_t)offset_size;
            ext_len = stb_heic_read_uint(p + off, length_size);
            off += (size_t)length_size;
            if (item->extent_count < STB_HEIC_MAX_EXTENTS) {
                struct stb_heic_extent *e = &item->ext[item->extent_count++];
                e->method = method;
                e->off = base_offset + ext_off;
                e->len = ext_len;
                if (length_size == 0) {
                    if (e->off < (stbv_u64)f->size)
                        e->len = (stbv_u64)f->size - e->off;
                    else
                        e->len = 0;
                }
            }
            (void)ext_index;
        }
    }
    return 0;
}

static int stb_heic_parse_iinf(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    int version;
    size_t off;
    stbv_u32 count;
    if (size < 4)
        return -1;
    version = p[0];
    off = 4;
    if (version == 0) {
        if (off + 2 > size) return -1;
        count = (stbv_u32)stb_heic_read_uint(p + off, 2);
        off += 2;
    } else {
        if (off + 4 > size) return -1;
        count = (stbv_u32)stb_heic_read_uint(p + off, 4);
        off += 4;
    }
    (void)count;
    while (off + 8 <= size) {
        stbv_u32 type;
        size_t payload, psize;
        size_t pos = off;
        int r = stb_heic_next_box(p, size, &pos, &type, &payload, &psize);
        if (r < 0) return -1;
        if (r == 0) break;
        off = pos;
        if (type == STB_AVIF_FOURCC('i', 'n', 'f', 'e')) {
            int ver;
            int id;
            struct stb_heic_item *item;
            size_t q;
            if (psize < 12) return -1;
            ver = p[payload];
            q = payload + 4;
            if (ver >= 3) {
                if (q + 4 > payload + psize) return -1;
                id = (int)stb_heic_read_uint(p + q, 4);
                q += 4;
            } else {
                if (q + 2 > payload + psize) return -1;
                id = (int)stb_heic_read_uint(p + q, 2);
                q += 2;
            }
            if (q + 6 > payload + psize) return -1;
            q += 2; /* protection index */
            item = stb_heic_get_item(f, id, 1);
            if (!item) return -1;
            item->type[0] = (char)p[q];
            item->type[1] = (char)p[q + 1];
            item->type[2] = (char)p[q + 2];
            item->type[3] = (char)p[q + 3];
            item->has_type = 1;
        }
    }
    return 0;
}

static int stb_heic_parse_iref(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    int version;
    size_t off;
    if (size < 4) return -1;
    version = p[0];
    off = 4;
    while (off + 8 <= size) {
        stbv_u32 type;
        size_t payload, psize;
        size_t pos = off;
        int r = stb_heic_next_box(p, size, &pos, &type, &payload, &psize);
        if (r < 0) return -1;
        if (r == 0) break;
        off = pos;
        if (type == STB_AVIF_FOURCC('a', 'u', 'x', 'l') ||
            type == STB_AVIF_FOURCC('d', 'i', 'm', 'g')) {
            int id_size = (version == 0) ? 2 : 4;
            size_t q = payload;
            int from_id, ref_count, ri;
            if (q + (size_t)(id_size + 2) > payload + psize)
                return -1;
            from_id = (int)stb_heic_read_uint(p + q, id_size);
            q += (size_t)id_size;
            ref_count = (int)stb_heic_read_uint(p + q, 2);
            q += 2;
            for (ri = 0; ri < ref_count; ri++) {
                int to_id;
                if (q + (size_t)id_size > payload + psize) break;
                to_id = (int)stb_heic_read_uint(p + q, id_size);
                q += (size_t)id_size;
                if (type == STB_AVIF_FOURCC('a', 'u', 'x', 'l')) {
                    if (f->aux_count < STB_HEIC_MAX_AUX) {
                        f->aux_from[f->aux_count] = from_id;
                        f->aux_to[f->aux_count] = to_id;
                        f->aux_count++;
                    }
                } else {
                    if (f->dimg_count < STB_HEIC_MAX_DIMG) {
                        f->dimg_from[f->dimg_count] = from_id;
                        f->dimg_to[f->dimg_count] = to_id;
                        f->dimg_count++;
                    }
                }
            }
        }
    }
    return 0;
}

static int stb_heic_parse_ipco(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    size_t off = 0;
    while (off + 8 <= size) {
        stbv_u32 type;
        size_t payload, psize;
        size_t pos = off;
        int r = stb_heic_next_box(p, size, &pos, &type, &payload, &psize);
        int idx;
        if (r < 0) return -1;
        if (r == 0) break;
        off = pos;
        idx = f->prop_count;
        f->prop_count++;
        if (idx < STB_HEIC_MAX_PROPS) {
            struct stb_heic_prop *pr = &f->props[idx];
            memset(pr, 0, sizeof(*pr));
            pr->type = type;
            pr->data = p + payload;
            pr->size = psize;
            if (type == STB_AVIF_FOURCC('i', 's', 'p', 'e') && psize >= 12) {
                pr->width = (int)stb_heic_be32(p + payload + 4);
                pr->height = (int)stb_heic_be32(p + payload + 8);
            } else if (type == STB_AVIF_FOURCC('c', 'o', 'l', 'r') &&
                       psize >= 11 &&
                       p[payload] == 'n' && p[payload + 1] == 'c' &&
                       p[payload + 2] == 'l' && p[payload + 3] == 'x') {
                pr->has_colr = 1;
                pr->colr_primaries = (int)stb_heic_read_uint(p + payload + 4, 2);
                pr->colr_transfer = (int)stb_heic_read_uint(p + payload + 6, 2);
                pr->colr_matrix = (int)stb_heic_read_uint(p + payload + 8, 2);
                pr->colr_full_range = (p[payload + 10] & 0x80) ? 1 : 0;
            } else if (type == STB_AVIF_FOURCC('c', 'l', 'a', 'p') &&
                       psize >= 32) {
                pr->has_clap = 1;
                pr->clap_wN = (int)stb_heic_be32(p + payload + 0);
                pr->clap_wD = (int)stb_heic_be32(p + payload + 4);
                pr->clap_hN = (int)stb_heic_be32(p + payload + 8);
                pr->clap_hD = (int)stb_heic_be32(p + payload + 12);
                pr->clap_horizN = (int)stb_heic_be32(p + payload + 16);
                pr->clap_horizD = (int)stb_heic_be32(p + payload + 20);
                pr->clap_vertN = (int)stb_heic_be32(p + payload + 24);
                pr->clap_vertD = (int)stb_heic_be32(p + payload + 28);
            } else if (type == STB_AVIF_FOURCC('i', 'r', 'o', 't') &&
                       psize >= 1) {
                pr->irot_angle = p[payload] & 3;
            } else if (type == STB_AVIF_FOURCC('i', 'm', 'i', 'r') &&
                       psize >= 1) {
                pr->imir_axis = p[payload] & 1;
            }
        }
    }
    return 0;
}

static int stb_heic_parse_ipma(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    int version;
    stbv_u32 flags;
    stbv_u32 entry_count, ei;
    size_t off = 8;
    if (size < 8) return -1;
    version = p[0];
    flags = ((stbv_u32)p[1] << 16) | ((stbv_u32)p[2] << 8) | p[3];
    entry_count = stb_heic_be32(p + 4);
    for (ei = 0; ei < entry_count; ei++) {
        int item_id, acount, ai, entry_index;
        if (version < 1) {
            if (off + 2 > size) return -1;
            item_id = (int)stb_heic_read_uint(p + off, 2);
            off += 2;
        } else {
            if (off + 4 > size) return -1;
            item_id = (int)stb_heic_read_uint(p + off, 4);
            off += 4;
        }
        if (off + 1 > size) return -1;
        acount = p[off++];
        entry_index = -1;
        {
            int i2;
            for (i2 = 0; i2 < f->assoc_count; i2++)
                if (f->assoc[i2].item_id == item_id) {
                    entry_index = i2;
                    break;
                }
        }
        if (entry_index < 0 && f->assoc_count < STB_HEIC_MAX_ITEMS) {
            entry_index = f->assoc_count++;
            f->assoc[entry_index].item_id = item_id;
            f->assoc[entry_index].count = 0;
        }
        for (ai = 0; ai < acount; ai++) {
            int prop_idx;
            if (flags & 1) {
                if (off + 2 > size) return -1;
                prop_idx = (int)stb_heic_read_uint(p + off, 2) & 0x7fff;
                off += 2;
            } else {
                if (off + 1 > size) return -1;
                prop_idx = p[off++] & 0x7f;
            }
            if (entry_index >= 0 &&
                f->assoc[entry_index].count < STB_HEIC_MAX_ASSOC)
                f->assoc[entry_index].idx[f->assoc[entry_index].count++] =
                    prop_idx;
        }
    }
    return 0;
}

static int stb_heic_parse_iprp(struct stb_heic_file *f,
                               const stbv_u8 *p, size_t size)
{
    size_t off = 0;
    while (off + 8 <= size) {
        stbv_u32 type;
        size_t payload, psize;
        size_t pos = off;
        int r = stb_heic_next_box(p, size, &pos, &type, &payload, &psize);
        if (r < 0) return -1;
        if (r == 0) break;
        off = pos;
        if (type == STB_AVIF_FOURCC('i', 'p', 'c', 'o')) {
            if (stb_heic_parse_ipco(f, p + payload, psize) < 0)
                return -1;
        } else if (type == STB_AVIF_FOURCC('i', 'p', 'm', 'a')) {
            if (stb_heic_parse_ipma(f, p + payload, psize) < 0)
                return -1;
        }
    }
    return 0;
}

static int stb_heic_parse_meta(struct stb_heic_file *f)
{
    size_t pos = 0;
    stbv_u32 type;
    size_t meta_payload = 0, meta_size = 0;
    int found_meta = 0;
    while (pos + 8 <= f->size) {
        size_t payload, psize;
        int r = stb_heic_next_box(f->file, f->size, &pos, &type,
                                  &payload, &psize);
        if (r < 0) return -1;
        if (r == 0) break;
        if (type == STB_AVIF_FOURCC('m', 'e', 't', 'a')) {
            meta_payload = payload;
            meta_size = psize;
            found_meta = 1;
            break;
        }
    }
    if (!found_meta || meta_size < 4)
        return -1;
    {
        size_t off = meta_payload + 4;
        size_t end = meta_payload + meta_size;
        while (off + 8 <= end) {
            size_t p, psize;
            size_t bpos = off;
            int r = stb_heic_next_box(f->file, end, &bpos, &type, &p, &psize);
            if (r < 0) return -1;
            if (r == 0) break;
            off = bpos;
            if (type == STB_AVIF_FOURCC('p', 'i', 't', 'm')) {
                if (stb_heic_parse_pitm(f, f->file + p, psize) < 0)
                    return -1;
            } else if (type == STB_AVIF_FOURCC('i', 'l', 'o', 'c')) {
                if (stb_heic_parse_iloc(f, f->file + p, psize) < 0)
                    return -1;
            } else if (type == STB_AVIF_FOURCC('i', 'i', 'n', 'f')) {
                if (stb_heic_parse_iinf(f, f->file + p, psize) < 0)
                    return -1;
            } else if (type == STB_AVIF_FOURCC('i', 'r', 'e', 'f')) {
                if (stb_heic_parse_iref(f, f->file + p, psize) < 0)
                    return -1;
            } else if (type == STB_AVIF_FOURCC('i', 'p', 'r', 'p')) {
                if (stb_heic_parse_iprp(f, f->file + p, psize) < 0)
                    return -1;
            } else if (type == STB_AVIF_FOURCC('i', 'd', 'a', 't')) {
                f->has_idat = 1;
                f->idat_data_off = p;
                f->idat_size = psize;
            }
        }
    }
    if (f->primary_id == 0)
        f->primary_id = 1;
    return 0;
}

static int stb_heic_item_has_prop(struct stb_heic_file *f, int item_id,
                                  stbv_u32 prop_type,
                                  struct stb_heic_prop **out_prop)
{
    int i, j;
    for (i = 0; i < f->assoc_count; i++) {
        if (f->assoc[i].item_id != item_id)
            continue;
        for (j = 0; j < f->assoc[i].count; j++) {
            int idx = f->assoc[i].idx[j] - 1;
            if (idx >= 0 && idx < f->prop_count && idx < STB_HEIC_MAX_PROPS &&
                f->props[idx].type == prop_type) {
                if (out_prop) *out_prop = &f->props[idx];
                return 1;
            }
        }
    }
    if (out_prop) *out_prop = 0;
    return 0;
}

static struct stb_heic_prop *stb_heic_first_prop(struct stb_heic_file *f,
                                                 stbv_u32 type)
{
    int i;
    for (i = 0; i < f->prop_count && i < STB_HEIC_MAX_PROPS; i++)
        if (f->props[i].type == type)
            return &f->props[i];
    return 0;
}

static int stb_heic_build_item(struct stb_heic_file *f,
                               struct stb_heic_item *item,
                               stbv_u8 **out, size_t *out_size)
{
    stbv_u64 total = 0;
    int i;
    stbv_u8 *buf;
    size_t pos = 0;
    *out = 0;
    *out_size = 0;
    if (!item || item->extent_count <= 0)
        return -1;
    for (i = 0; i < item->extent_count; i++) {
        total += item->ext[i].len;
        if (total > ((stbv_u64)512 * 1024 * 1024))
            return -1;
    }
    if (total == 0)
        return -1;
    buf = (stbv_u8 *)stb_avif_malloc((size_t)total);
    if (!buf)
        return -1;
    for (i = 0; i < item->extent_count; i++) {
        struct stb_heic_extent *e = &item->ext[i];
        stbv_u64 off = e->off;
        if (e->method == 1) {
            stbv_u64 idat_end;
            if (!f->has_idat)
                goto bad;
            off += (stbv_u64)f->idat_data_off;
            idat_end = (stbv_u64)f->idat_data_off + (stbv_u64)f->idat_size;
            if (off > idat_end || e->len > idat_end - off)
                goto bad;
        } else if (e->method != 0) {
            goto bad;
        }
        if (e->len > (stbv_u64)f->size || off > (stbv_u64)f->size ||
            e->len > (stbv_u64)f->size - off)
            goto bad;
        if (e->len) {
            memcpy(buf + pos, f->file + (size_t)off, (size_t)e->len);
            pos += (size_t)e->len;
        }
    }
    *out = buf;
    *out_size = pos;
    return 0;
bad:
    stb_avif_free_internal(buf);
    return -1;
}

static unsigned char *stb_heic_convert_rgb(unsigned char *py, int sy,
                                           unsigned char *pu, int su,
                                           unsigned char *pv, int sv,
                                           int w, int h, int ssx, int ssy,
                                           int mono, int out_ch,
                                           int color_range, int matrix_coeffs,
                                           unsigned char *alpha, int astride)
{
    unsigned char *out;
    int row, col;
    int uv_w, uv_h;
    uv_w = (w + (1 << ssx) - 1) >> ssx;
    uv_h = (h + (1 << ssy) - 1) >> ssy;
    if (uv_w < 1) uv_w = 1;
    if (uv_h < 1) uv_h = 1;
    out = (unsigned char *)stb_avif_malloc((size_t)w * (size_t)h * (size_t)out_ch);
    if (!out)
        return 0;
    if (out_ch == 1) {
        for (row = 0; row < h; row++)
            for (col = 0; col < w; col++)
                out[row * w + col] = py[row * sy + col];
        return out;
    }
    for (row = 0; row < h; row++) {
        for (col = 0; col < w; col++) {
            int y_val = py[row * sy + col];
            int u_val, v_val;
            int r, g, b;
            if (mono || !pu || !pv) {
                u_val = 128;
                v_val = 128;
            } else if (ssx > 0 || ssy > 0) {
                int uv_r = row >> ssy;
                int uv_c = col >> ssx;
                if (uv_r >= uv_h) uv_r = uv_h - 1;
                if (uv_c >= uv_w) uv_c = uv_w - 1;
                if (uv_r < 0) uv_r = 0;
                if (uv_c < 0) uv_c = 0;
                u_val = pu[uv_r * su + uv_c];
                v_val = pv[uv_r * sv + uv_c];
            } else {
                u_val = pu[row * su + col];
                v_val = pv[row * sv + col];
            }
            if (color_range == 0) {
                y_val = ((y_val - 16) * 255) / 219;
                if (y_val < 0) y_val = 0;
                if (y_val > 255) y_val = 255;
            }
            u_val -= 128;
            v_val -= 128;
            if (matrix_coeffs == 0) {
                r = v_val + 128;
                g = y_val;
                b = u_val + 128;
            } else if (matrix_coeffs >= 8 && matrix_coeffs <= 10) {
                r = y_val + ((378 * v_val) >> 8);
                g = y_val - ((42 * u_val + 146 * v_val) >> 8);
                b = y_val + ((482 * u_val) >> 8);
            } else if (matrix_coeffs == 1 || matrix_coeffs == 2) {
                r = y_val + ((403 * v_val) >> 8);
                g = y_val - ((48 * u_val + 120 * v_val) >> 8);
                b = y_val + ((475 * u_val) >> 8);
            } else {
                r = y_val + ((359 * v_val) >> 8);
                g = y_val - ((88 * u_val + 183 * v_val) >> 8);
                b = y_val + ((454 * u_val) >> 8);
            }
            if (r < 0) r = 0;
            if (r > 255) r = 255;
            if (g < 0) g = 0;
            if (g > 255) g = 255;
            if (b < 0) b = 0;
            if (b > 255) b = 255;
            out[(row * w + col) * out_ch + 0] = (unsigned char)r;
            out[(row * w + col) * out_ch + 1] = (unsigned char)g;
            out[(row * w + col) * out_ch + 2] = (unsigned char)b;
            if (out_ch == 4) {
                if (alpha)
                    out[(row * w + col) * 4 + 3] = alpha[row * astride + col];
                else
                    out[(row * w + col) * 4 + 3] = 255;
            }
        }
    }
    return out;
}

static int stb_heic_div_round(int n, int d)
{
    if (d == 0)
        return 0;
    if (n >= 0)
        return (n + d / 2) / d;
    return -((-n + d / 2) / d);
}

static int stb_heic_copy_planes(const struct stb_hevc_dec *d,
                                const struct stb_heic_prop *clap,
                                unsigned char **py, int *sy,
                                unsigned char **pu, int *su,
                                unsigned char **pv, int *sv,
                                int *out_w, int *out_h,
                                int *mono, int *ssx, int *ssy)
{
    const struct stb_hevc_sps *sps = d->sps;
    int bd = sps->bit_depth;
    int sh = bd - 8;
    int cw = sps->width - sps->conf_left - sps->conf_right;
    int ch = sps->height - sps->conf_top - sps->conf_bottom;
    int is_mono = sps->chroma_format_idc == 0;
    int hx = sps->hshift[1];
    int vy = sps->vshift[1];
    unsigned char *y_plane, *u_plane = 0, *v_plane = 0;
    int y_stride, u_stride = 0, v_stride = 0;
    int x0 = sps->conf_left;
    int y0 = sps->conf_top;
    int row, col, ii;
    if (clap && clap->has_clap) {
        int aw = stb_heic_div_round(clap->clap_wN, clap->clap_wD);
        int ah = stb_heic_div_round(clap->clap_hN, clap->clap_hD);
        int nx = 0, ny2 = 0;
        if (clap->clap_horizD != 0)
            nx = stb_heic_div_round((cw - aw) * clap->clap_horizD +
                                    2 * clap->clap_horizN,
                                    2 * clap->clap_horizD);
        if (clap->clap_vertD != 0)
            ny2 = stb_heic_div_round((ch - ah) * clap->clap_vertD +
                                     2 * clap->clap_vertN,
                                     2 * clap->clap_vertD);
        if (aw > 0 && ah > 0 && aw <= cw && ah <= ch) {
            if (nx < 0) { aw += nx; nx = 0; }
            if (ny2 < 0) { ah += ny2; ny2 = 0; }
            if (nx + aw > cw) aw = cw - nx;
            if (ny2 + ah > ch) ah = ch - ny2;
            if (aw > 0 && ah > 0) {
                x0 += nx;
                y0 += ny2;
                cw = aw;
                ch = ah;
            }
        }
    }
    if (cw <= 0 || ch <= 0)
        return -1;
    y_stride = (cw + 31) & ~31;
    y_plane = (unsigned char *)stb_avif_calloc((size_t)y_stride * (size_t)ch, 1);
    if (!y_plane)
        return -1;
    for (row = 0; row < ch; row++) {
        for (col = 0; col < cw; col++) {
            unsigned v = d->plane[0][(row + y0) * d->stride[0] + (col + x0)];
            if (sh > 0) v >>= sh;
            if (v > 255u) v = 255u;
            y_plane[row * y_stride + col] = (unsigned char)v;
        }
    }
    if (!is_mono) {
        int uw = (cw + (1 << hx) - 1) >> hx;
        int uh = (ch + (1 << vy) - 1) >> vy;
        int cx0 = x0 >> hx;
        int cy0 = y0 >> vy;
        int cidx;
        u_stride = (uw + 31) & ~31;
        v_stride = u_stride;
        u_plane = (unsigned char *)stb_avif_calloc((size_t)u_stride * (size_t)uh, 1);
        v_plane = (unsigned char *)stb_avif_calloc((size_t)v_stride * (size_t)uh, 1);
        if (!u_plane || !v_plane) {
            stb_avif_free_internal(y_plane);
            if (u_plane) stb_avif_free_internal(u_plane);
            if (v_plane) stb_avif_free_internal(v_plane);
            return -1;
        }
        for (cidx = 1; cidx <= 2; cidx++) {
            unsigned char *dst = cidx == 1 ? u_plane : v_plane;
            int dst_stride = cidx == 1 ? u_stride : v_stride;
            for (ii = 0; ii < uh; ii++) {
                for (col = 0; col < uw; col++) {
                    unsigned v = d->plane[cidx][(ii + cy0) * d->stride[cidx] +
                                               (col + cx0)];
                    if (sh > 0) v >>= sh;
                    if (v > 255u) v = 255u;
                    dst[ii * dst_stride + col] = (unsigned char)v;
                }
            }
        }
    }
    *py = y_plane; *sy = y_stride;
    *pu = u_plane; *su = u_stride;
    *pv = v_plane; *sv = v_stride;
    *out_w = cw; *out_h = ch;
    *mono = is_mono;
    if (is_mono) {
        *ssx = 0;
        *ssy = 0;
    } else {
        *ssx = hx;
        *ssy = vy;
    }
    return 0;
}

static int stb_heic_transform_plane(unsigned char **pp, int *stride,
                                     int pw, int ph, int kind, int arg)
{
    unsigned char *old = *pp;
    unsigned char *neu;
    int nw = pw, nh = ph;
    int nstride, x, y;
    if (!old)
        return 0;
    if (kind == 1) { /* irot: arg * 90 degrees counter-clockwise */
        arg &= 3;
        if (arg == 0)
            return 0;
        if (arg == 1 || arg == 3) {
            nw = ph;
            nh = pw;
        }
    } else { /* imir */
        arg &= 1;
    }
    nstride = (nw + 31) & ~31;
    neu = (unsigned char *)stb_avif_calloc((size_t)nstride * (size_t)nh, 1);
    if (!neu)
        return -1;
    for (y = 0; y < nh; y++) {
        for (x = 0; x < nw; x++) {
            int ox, oy;
            if (kind == 1) {
                if (arg == 1) {
                    ox = pw - 1 - y;
                    oy = x;
                } else if (arg == 2) {
                    ox = pw - 1 - x;
                    oy = ph - 1 - y;
                } else {
                    ox = y;
                    oy = ph - 1 - x;
                }
            } else {
                if (arg == 1) {
                    ox = pw - 1 - x;
                    oy = y;
                } else {
                    ox = x;
                    oy = ph - 1 - y;
                }
            }
            if (ox < 0) ox = 0;
            if (ox >= pw) ox = pw - 1;
            if (oy < 0) oy = 0;
            if (oy >= ph) oy = ph - 1;
            neu[y * nstride + x] = old[oy * *stride + ox];
        }
    }
    stb_avif_free_internal(old);
    *pp = neu;
    *stride = nstride;
    return 0;
}

static int stb_heic_apply_transforms(unsigned char **py, int *sy,
                                     unsigned char **pu, int *su,
                                     unsigned char **pv, int *sv,
                                     int *w, int *h, int *mono,
                                     int *ssx, int *ssy,
                                     const int *kind, const int *arg, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        int pw0, ph0, pw1, ph1, pw2, ph2;
        int ccount = (*mono || !*pu || !*pv) ? 1 : 3;
        if (*mono) {
            *ssx = 0;
            *ssy = 0;
        }
        pw0 = *w; ph0 = *h;
        pw1 = (*w + (1 << *ssx) - 1) >> *ssx;
        ph1 = (*h + (1 << *ssy) - 1) >> *ssy;
        pw2 = pw1; ph2 = ph1;
        if (stb_heic_transform_plane(py, sy, pw0, ph0, kind[i], arg[i]) < 0)
            return -1;
        if (ccount == 3) {
            if (stb_heic_transform_plane(pu, su, pw1, ph1, kind[i], arg[i]) < 0)
                return -1;
            if (stb_heic_transform_plane(pv, sv, pw2, ph2, kind[i], arg[i]) < 0)
                return -1;
        }
        if (kind[i] == 1 && ((arg[i] & 3) == 1 || (arg[i] & 3) == 3)) {
            int t = *w; *w = *h; *h = t;
            if (ccount == 3) {
                t = *ssx; *ssx = *ssy; *ssy = t;
            }
        }
    }
    return 0;
}

static int stb_heic_decode_single(struct stb_heic_file *f,
                                  struct stb_heic_item *item,
                                  unsigned char **py, int *sy,
                                  unsigned char **pu, int *su,
                                  unsigned char **pv, int *sv,
                                  int *out_w, int *out_h,
                                  int *mono, int *ssx, int *ssy,
                                  struct stb_hevc_sps *sps_out)
{
    struct stb_heic_prop *hvcc = 0;
    struct stb_heic_prop *clap = 0;
    stbv_u8 *data = 0;
    size_t size = 0;
    struct stb_hevc_dec *dec = 0;
    int ret = -1;
    *py = 0; *pu = 0; *pv = 0;
    if (!item)
        return -1;
    if (!stb_heic_item_has_prop(f, item->id,
                                STB_AVIF_FOURCC('h', 'v', 'c', 'C'), &hvcc)) {
        hvcc = stb_heic_first_prop(f, STB_AVIF_FOURCC('h', 'v', 'c', 'C'));
        if (!hvcc)
            goto done;
    }
    if (!stb_heic_item_has_prop(f, item->id,
                                STB_AVIF_FOURCC('c', 'l', 'a', 'p'), &clap))
        clap = 0;
    if (stb_heic_build_item(f, item, &data, &size) < 0)
        goto done;
    dec = (struct stb_hevc_dec *)stb_avif_malloc(sizeof(*dec));
    if (!dec)
        goto done;
    memset(dec, 0, sizeof(*dec));
    if (stb_hevc_decode_hevc(hvcc->data, hvcc->size, data, size, dec) < 0)
        goto done;
    if (stb_heic_copy_planes(dec, clap, py, sy, pu, su, pv, sv,
                             out_w, out_h, mono, ssx, ssy) < 0)
        goto done;
    if (sps_out)
        *sps_out = *dec->sps;
    ret = 0;
done:
    if (dec) {
        stb_hevc_dec_free(dec);
        stb_avif_free_internal(dec);
    }
    if (data)
        stb_avif_free_internal(data);
    if (ret < 0) {
        if (*py) stb_avif_free_internal(*py);
        if (*pu) stb_avif_free_internal(*pu);
        if (*pv) stb_avif_free_internal(*pv);
        *py = 0; *pu = 0; *pv = 0;
    }
    return ret;
}

static int stb_heic_decode_grid(struct stb_heic_file *f,
                                struct stb_heic_item *gitem,
                                unsigned char **py, int *sy,
                                unsigned char **pu, int *su,
                                unsigned char **pv, int *sv,
                                int *out_w, int *out_h,
                                int *mono, int *ssx, int *ssy,
                                struct stb_hevc_sps *sps_out)
{
    stbv_u8 *gdata = 0;
    size_t gsize = 0;
    int rows, cols, w, h, flags;
    int tile_ids[STB_HEIC_MAX_DIMG];
    int tile_count = 0;
    int i, row, col, rr;
    int have_first = 0;
    struct stb_hevc_sps first_sps;
    unsigned char *by = 0, *bu = 0, *bv = 0;
    int bsy = 0, bsu = 0, bsv = 0;
    int bmono = 0, bssx = 0, bssy = 0;
    int tile_w = 0, tile_h = 0;
    int hx, vy, bw, bh;
    int ret = -1;

    *py = 0; *pu = 0; *pv = 0;
    memset(&first_sps, 0, sizeof(first_sps));
    if (!gitem)
        return -1;
    if (stb_heic_build_item(f, gitem, &gdata, &gsize) < 0)
        return -1;
    if (gsize < 8)
        goto done;
    flags = gdata[1];
    rows = gdata[2] + 1;
    cols = gdata[3] + 1;
    if (flags & 1) {
        if (gsize < 12) goto done;
        w = (int)stb_heic_be32(gdata + 4);
        h = (int)stb_heic_be32(gdata + 8);
    } else {
        w = (int)stb_heic_read_uint(gdata + 4, 2);
        h = (int)stb_heic_read_uint(gdata + 6, 2);
    }
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 ||
        rows < 1 || cols < 1)
        goto done;
    if (rows * cols > STB_HEIC_MAX_DIMG)
        goto done;
    for (i = 0; i < f->dimg_count; i++) {
        if (f->dimg_from[i] == gitem->id) {
            if (tile_count < STB_HEIC_MAX_DIMG)
                tile_ids[tile_count++] = f->dimg_to[i];
        }
    }
    if (tile_count < rows * cols)
        goto done;

    for (i = 0; i < rows * cols; i++) {
        struct stb_heic_item *titem = stb_heic_get_item(f, tile_ids[i], 0);
        unsigned char *ty = 0, *tu = 0, *tv = 0;
        int tsy = 0, tsu = 0, tsv = 0;
        int tw = 0, th = 0, tmono = 0, tssx = 0, tssy = 0;
        struct stb_hevc_sps tsps;
        memset(&tsps, 0, sizeof(tsps));
        if (stb_heic_decode_single(f, titem, &ty, &tsy, &tu, &tsu,
                                   &tv, &tsv, &tw, &th, &tmono,
                                   &tssx, &tssy, &tsps) < 0)
            goto done;
        if (!have_first) {
            have_first = 1;
            first_sps = tsps;
            tile_w = tw;
            tile_h = th;
            bmono = tmono;
            bssx = tssx;
            bssy = tssy;
            hx = bmono ? 0 : bssx;
            vy = bmono ? 0 : bssy;
            bw = w;
            bh = h;
            bsy = (bw + 31) & ~31;
            by = (unsigned char *)stb_avif_calloc((size_t)bsy * (size_t)bh, 1);
            if (!by) {
                stb_avif_free_internal(ty);
                if (tu) stb_avif_free_internal(tu);
                if (tv) stb_avif_free_internal(tv);
                goto done;
            }
            if (!bmono) {
                int cw = (bw + (1 << hx) - 1) >> hx;
                int ch = (bh + (1 << vy) - 1) >> vy;
                bsu = (cw + 31) & ~31;
                bsv = bsu;
                bu = (unsigned char *)stb_avif_calloc((size_t)bsu * (size_t)ch, 1);
                bv = (unsigned char *)stb_avif_calloc((size_t)bsv * (size_t)ch, 1);
                if (!bu || !bv) {
                    stb_avif_free_internal(ty);
                    if (tu) stb_avif_free_internal(tu);
                    if (tv) stb_avif_free_internal(tv);
                    goto done;
                }
            }
        }
        row = i / cols;
        col = i % cols;
        {
            int xoff = col * tile_w;
            int yoff = row * tile_h;
            if (xoff < w && yoff < h) {
                int copy_w = tile_w;
                int copy_h = tile_h;
                if (xoff + copy_w > w) copy_w = w - xoff;
                if (yoff + copy_h > h) copy_h = h - yoff;
                for (rr = 0; rr < copy_h; rr++) {
                    memcpy(by + (size_t)(yoff + rr) * bsy + xoff,
                           ty + (size_t)rr * tsy, (size_t)copy_w);
                }
                if (!bmono && !tmono && bu && bv) {
                    int cx = xoff >> hx;
                    int cy = yoff >> vy;
                    int tile_cw = (tw + (1 << hx) - 1) >> hx;
                    int tile_ch = (th + (1 << vy) - 1) >> vy;
                    int big_cw = (bw + (1 << hx) - 1) >> hx;
                    int big_ch = (bh + (1 << vy) - 1) >> vy;
                    if (cx < big_cw && cy < big_ch) {
                        int ccw = tile_cw;
                        int cch = tile_ch;
                        if (cx + ccw > big_cw) ccw = big_cw - cx;
                        if (cy + cch > big_ch) cch = big_ch - cy;
                        for (rr = 0; rr < cch; rr++) {
                            memcpy(bu + (size_t)(cy + rr) * bsu + cx,
                                   tu + (size_t)rr * tsu, (size_t)ccw);
                            memcpy(bv + (size_t)(cy + rr) * bsv + cx,
                                   tv + (size_t)rr * tsv, (size_t)ccw);
                        }
                    }
                }
            }
        }
        stb_avif_free_internal(ty);
        if (tu) stb_avif_free_internal(tu);
        if (tv) stb_avif_free_internal(tv);
    }
    if (!have_first)
        goto done;
    *py = by; *sy = bsy;
    *pu = bu; *su = bsu;
    *pv = bv; *sv = bsv;
    *out_w = w; *out_h = h;
    *mono = bmono;
    *ssx = bmono ? 0 : bssx;
    *ssy = bmono ? 0 : bssy;
    if (sps_out)
        *sps_out = first_sps;
    by = bu = bv = 0;
    ret = 0;
done:
    if (gdata) stb_avif_free_internal(gdata);
    if (by) stb_avif_free_internal(by);
    if (bu) stb_avif_free_internal(bu);
    if (bv) stb_avif_free_internal(bv);
    return ret;
}

static int stb_heic_decode_item_picture(struct stb_heic_file *f,
                                        struct stb_heic_item *item,
                                        unsigned char **py, int *sy,
                                        unsigned char **pu, int *su,
                                        unsigned char **pv, int *sv,
                                        int *out_w, int *out_h,
                                        int *mono, int *ssx, int *ssy,
                                        struct stb_hevc_sps *sps_out)
{
    if (!item)
        return -1;
    if (item->has_type && memcmp(item->type, "grid", 4) == 0)
        return stb_heic_decode_grid(f, item, py, sy, pu, su, pv, sv,
                                    out_w, out_h, mono, ssx, ssy, sps_out);
    return stb_heic_decode_single(f, item, py, sy, pu, su, pv, sv,
                                  out_w, out_h, mono, ssx, ssy, sps_out);
}

static int stb_avif_try_heic(const unsigned char *data, int len,
                             int *x, int *y, int *channels, int req_channels,
                             unsigned char **out_result)
{
    struct stb_heic_file f;
    struct stb_heic_item *pitem = 0;
    struct stb_heic_item *aitem = 0;
    struct stb_heic_prop *colr = 0;
    struct stb_heic_prop *ispe = 0;
    unsigned char *py = 0, *pu = 0, *pv = 0;
    unsigned char *apy = 0, *apu = 0, *apv = 0;
    unsigned char *ap = 0;
    int sy = 0, su = 0, sv = 0;
    int asy = 0, asu = 0, asv = 0;
    int w = 0, h = 0, mono = 0, ssx = 0, ssy = 0;
    int alpha_w = 0, alpha_h = 0, alpha_mono = 0, alpha_ssx = 0, alpha_ssy = 0;
    struct stb_hevc_sps primary_sps;
    struct stb_hevc_sps alpha_sps;
    int color_range = 0;
    int matrix_coeffs = 1;
    int out_ch;
    unsigned char *result = 0;
    int is_heic = 0;
    int trans_kind[8], trans_arg[8], trans_count = 0;
    int i;

    *out_result = 0;
    if (!data || len < 16)
        return 0;
    memset(&primary_sps, 0, sizeof(primary_sps));
    memset(&alpha_sps, 0, sizeof(alpha_sps));

    /* Check ftyp brands.  AVIF files must continue to the AV1 parser. */
    if (data[4] == 'f' && data[5] == 't' && data[6] == 'y' && data[7] == 'p') {
        stbv_u32 ftyp_size = stb_heic_be32(data);
        size_t end = ftyp_size < (stbv_u32)len ? (size_t)ftyp_size : (size_t)len;
        size_t p;
        int has_avif = 0;
        if (end < 8)
            return 0;
        if (end >= 12) {
            stbv_u32 major = stb_heic_be32(data + 8);
            if (major == STB_AVIF_FOURCC('a', 'v', 'i', 'f') ||
                major == STB_AVIF_FOURCC('a', 'v', 'i', 's'))
                has_avif = 1;
            if (major == STB_AVIF_FOURCC('h', 'e', 'i', 'c') ||
                major == STB_AVIF_FOURCC('h', 'e', 'i', 'x') ||
                major == STB_AVIF_FOURCC('h', 'e', 'v', 'c') ||
                major == STB_AVIF_FOURCC('h', 'e', 'v', 'x') ||
                major == STB_AVIF_FOURCC('h', 'e', 'i', 'm') ||
                major == STB_AVIF_FOURCC('h', 'e', 'i', 's'))
                is_heic = 1;
            for (p = 16; p + 4 <= end; p += 4) {
                stbv_u32 br = stb_heic_be32(data + p);
                if (br == STB_AVIF_FOURCC('a', 'v', 'i', 'f') ||
                    br == STB_AVIF_FOURCC('a', 'v', 'i', 's'))
                    has_avif = 1;
                if (br == STB_AVIF_FOURCC('h', 'e', 'i', 'c') ||
                    br == STB_AVIF_FOURCC('h', 'e', 'i', 'x') ||
                    br == STB_AVIF_FOURCC('h', 'e', 'v', 'c') ||
                    br == STB_AVIF_FOURCC('h', 'e', 'v', 'x') ||
                    br == STB_AVIF_FOURCC('h', 'e', 'i', 'm') ||
                    br == STB_AVIF_FOURCC('h', 'e', 'i', 's'))
                    is_heic = 1;
            }
        }
        if (has_avif)
            return 0;
    }
    if (!is_heic) {
        if (!(len > 8 && stb_heic_be32(data + 8) ==
              STB_AVIF_FOURCC('m', 'i', 'f', '1')))
            return 0;
    }

    memset(&f, 0, sizeof(f));
    f.file = data;
    f.size = (size_t)len;
    if (!is_heic) {
        int probe_hvc = 0;
        size_t probe = 0;
        stbv_u32 typ;
        while (probe + 8 <= f.size) {
            size_t pay, psz;
            int r = stb_heic_next_box(f.file, f.size, &probe, &typ, &pay, &psz);
            if (r <= 0) break;
            if (typ == STB_AVIF_FOURCC('m', 'e', 't', 'a')) {
                size_t q = pay + 4;
                size_t e = pay + psz;
                while (q + 8 <= e) {
                    size_t pp, pps, pos = q;
                    stbv_u32 t2;
                    int r2 = stb_heic_next_box(f.file, e, &pos, &t2, &pp, &pps);
                    if (r2 <= 0) break;
                    q = pos;
                    if (t2 == STB_AVIF_FOURCC('i', 'i', 'n', 'f')) {
                        size_t u = pp + 4;
                        if (pps >= 4) u += (f.file[pp] == 0) ? 2 : 4;
                        while (u + 8 <= pp + pps) {
                            size_t ip, ips, pos2 = u;
                            stbv_u32 it;
                            int r3 = stb_heic_next_box(f.file, pp + pps,
                                                       &pos2, &it, &ip, &ips);
                            if (r3 <= 0) break;
                            u = pos2;
                            if (it == STB_AVIF_FOURCC('i', 'n', 'f', 'e') &&
                                ips >= 12) {
                                int ver = f.file[ip];
                                size_t toff = (ver >= 3) ? 4 : 2;
                                if (ip + 8 + toff + 4 <= pp + pps) {
                                    stbv_u32 itype = stb_heic_be32(
                                        f.file + ip + 4 + toff + 2);
                                    if (itype == STB_AVIF_FOURCC('h', 'v', 'c', '1') ||
                                        itype == STB_AVIF_FOURCC('g', 'r', 'i', 'd'))
                                        probe_hvc = 1;
                                }
                            }
                        }
                    }
                }
                break;
            }
        }
        if (!probe_hvc)
            return 0;
    }

    if (stb_heic_parse_meta(&f) < 0)
        goto fail;

    pitem = stb_heic_get_item(&f, f.primary_id, 0);
    if (!pitem || !pitem->has_type)
        goto fail;
    if (memcmp(pitem->type, "hvc1", 4) != 0 &&
        memcmp(pitem->type, "hev1", 4) != 0 &&
        memcmp(pitem->type, "grid", 4) != 0)
        goto fail;

    if (!stb_heic_item_has_prop(&f, pitem->id,
                                STB_AVIF_FOURCC('c', 'o', 'l', 'r'), &colr)) {
        int k;
        colr = 0;
        for (k = 0; k < f.prop_count && k < STB_HEIC_MAX_PROPS; k++)
            if (f.props[k].type == STB_AVIF_FOURCC('c', 'o', 'l', 'r') &&
                f.props[k].has_colr) {
                colr = &f.props[k];
                break;
            }
    } else if (!colr->has_colr) {
        colr = 0;
    }
    if (stb_heic_item_has_prop(&f, pitem->id,
                               STB_AVIF_FOURCC('i', 's', 'p', 'e'), &ispe))
        ;
    else
        ispe = 0;
    for (i = 0; i < f.assoc_count; i++) {
        int j;
        if (f.assoc[i].item_id != pitem->id)
            continue;
        for (j = 0; j < f.assoc[i].count && trans_count < 8; j++) {
            int idx = f.assoc[i].idx[j] - 1;
            if (idx >= 0 && idx < f.prop_count && idx < STB_HEIC_MAX_PROPS) {
                struct stb_heic_prop *pr = &f.props[idx];
                if (pr->type == STB_AVIF_FOURCC('i', 'r', 'o', 't')) {
                    trans_kind[trans_count] = 1;
                    trans_arg[trans_count] = pr->irot_angle;
                    trans_count++;
                } else if (pr->type == STB_AVIF_FOURCC('i', 'm', 'i', 'r')) {
                    trans_kind[trans_count] = 2;
                    trans_arg[trans_count] = pr->imir_axis;
                    trans_count++;
                }
            }
        }
    }

    for (i = 0; i < f.aux_count; i++) {
        if (f.aux_to[i] == pitem->id) {
            struct stb_heic_item *a = stb_heic_get_item(&f, f.aux_from[i], 0);
            if (a && a->has_type &&
                (memcmp(a->type, "hvc1", 4) == 0 ||
                 memcmp(a->type, "hev1", 4) == 0 ||
                 memcmp(a->type, "grid", 4) == 0)) {
                aitem = a;
                break;
            }
        }
    }
    if (stb_heic_decode_item_picture(&f, pitem, &py, &sy, &pu, &su,
                                     &pv, &sv, &w, &h, &mono, &ssx, &ssy,
                                     &primary_sps) < 0)
        goto fail;

    if (aitem) {
        if (stb_heic_decode_item_picture(&f, aitem, &apy, &asy, &apu, &asu,
                                         &apv, &asv, &alpha_w, &alpha_h,
                                         &alpha_mono, &alpha_ssx, &alpha_ssy,
                                         &alpha_sps) != 0) {
            /* alpha decode failure is non-fatal */
        }
    }
    if (trans_count > 0) {
        if (stb_heic_apply_transforms(&py, &sy, &pu, &su, &pv, &sv,
                                      &w, &h, &mono, &ssx, &ssy,
                                      trans_kind, trans_arg, trans_count) < 0)
            goto fail;
        if (apy) {
            if (stb_heic_apply_transforms(&apy, &asy, &apu, &asu, &apv, &asv,
                                          &alpha_w, &alpha_h, &alpha_mono,
                                          &alpha_ssx, &alpha_ssy,
                                          trans_kind, trans_arg, trans_count) < 0)
                goto fail;
        }
    }

    if (colr && colr->has_colr) {
        matrix_coeffs = colr->colr_matrix;
        color_range = colr->colr_full_range;
    } else {
        if (primary_sps.colour_description_present_flag &&
            primary_sps.video_signal_type_present_flag)
            matrix_coeffs = primary_sps.matrix_coeffs;
        else
            matrix_coeffs = 1;
        if (primary_sps.video_signal_type_present_flag)
            color_range = primary_sps.video_full_range_flag;
        else
            color_range = 0;
    }

    if (apy) {
        ap = (unsigned char *)stb_avif_calloc((size_t)w * (size_t)h, 1);
        if (ap) {
            int rr, cc;
            for (rr = 0; rr < h; rr++) {
                for (cc = 0; cc < w; cc++) {
                    int ar = rr;
                    int ac = cc;
                    if (alpha_h != h && alpha_h > 0)
                        ar = (rr * alpha_h) / h;
                    if (alpha_w != w && alpha_w > 0)
                        ac = (cc * alpha_w) / w;
                    if (ar >= alpha_h) ar = alpha_h - 1;
                    if (ac >= alpha_w) ac = alpha_w - 1;
                    ap[rr * w + cc] = apy[ar * asy + ac];
                }
            }
        }
    }

    out_ch = req_channels;
    if (out_ch == 0)
        out_ch = mono ? 1 : 4;
    if (out_ch != 1 && out_ch != 3 && out_ch != 4)
        out_ch = mono ? 1 : 4;
    result = stb_heic_convert_rgb(py, sy, pu, su, pv, sv,
                                  w, h, ssx, ssy, mono, out_ch,
                                  color_range, matrix_coeffs, ap,
                                  ap ? w : 0);
    if (!result)
        goto fail;

    stb_avif_g_last_yuv_y = py;
    stb_avif_g_last_yuv_u = pu;
    stb_avif_g_last_yuv_v = pv;
    stb_avif_g_last_yuv_stride_y = sy;
    stb_avif_g_last_yuv_stride_u = su;
    stb_avif_g_last_yuv_stride_v = sv;
    stb_avif_g_last_mono = mono ? 1 : 0;
    stb_avif_g_last_ss_hor = ssx;
    stb_avif_g_last_ss_ver = ssy;
    stb_avif_g_last_alpha = ap;
    stb_avif_g_last_alpha_stride = ap ? w : 0;
    py = 0; pu = 0; pv = 0; ap = 0;

    *x = w;
    *y = h;
    *channels = out_ch;
    *out_result = result;
    stb_avif_error_msg = "no error";

    if (apy) stb_avif_free_internal(apy);
    if (apu) stb_avif_free_internal(apu);
    if (apv) stb_avif_free_internal(apv);
    (void)alpha_mono; (void)alpha_ssx; (void)alpha_ssy;
    (void)ispe;
    return 1;

fail:
    if (py) stb_avif_free_internal(py);
    if (pu) stb_avif_free_internal(pu);
    if (pv) stb_avif_free_internal(pv);
    if (ap) stb_avif_free_internal(ap);
    if (apy) stb_avif_free_internal(apy);
    if (apu) stb_avif_free_internal(apu);
    if (apv) stb_avif_free_internal(apv);
    if (result) stb_avif_free_internal(result);
    stb_avif_error_msg = "HEIC decode failed";
    *out_result = 0;
    return 1;
}

#endif /* STB_HEVC_HEIC_H */
