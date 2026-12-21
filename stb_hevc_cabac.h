/*
 * stb_hevc_cabac.h - HEVC CABAC arithmetic decoder.
 *
 * The arithmetic coder state machine mirrors the well-known H.264/HEVC
 * 16-bit range coder implementation used by FFmpeg, with H.265 context
 * initialisation and syntax-specific helpers.
 */
#ifndef STB_HEVC_CABAC_H
#define STB_HEVC_CABAC_H

#include "stb_hevc_tables.h"

#define STB_HEVC_CTX_COUNT 179
#define STB_HEVC_CABAC_BITS 16
#define STB_HEVC_CABAC_MASK 0xFFFF

/* Context index offsets (same order as the H.265 syntax). */
enum {
    STB_HEVC_SAO_MERGE_FLAG_OFFSET = 0,
    STB_HEVC_SAO_TYPE_IDX_OFFSET = 1,
    STB_HEVC_SPLIT_CODING_UNIT_FLAG_OFFSET = 2,
    STB_HEVC_CU_TRANSQUANT_BYPASS_FLAG_OFFSET = 5,
    STB_HEVC_SKIP_FLAG_OFFSET = 6,
    STB_HEVC_CU_QP_DELTA_OFFSET = 9,
    STB_HEVC_PRED_MODE_FLAG_OFFSET = 12,
    STB_HEVC_PART_MODE_OFFSET = 13,
    STB_HEVC_PREV_INTRA_LUMA_PRED_FLAG_OFFSET = 17,
    STB_HEVC_INTRA_CHROMA_PRED_MODE_OFFSET = 18,
    STB_HEVC_MERGE_FLAG_OFFSET = 20,
    STB_HEVC_MERGE_IDX_OFFSET = 21,
    STB_HEVC_INTER_PRED_IDC_OFFSET = 22,
    STB_HEVC_REF_IDX_L0_OFFSET = 27,
    STB_HEVC_REF_IDX_L1_OFFSET = 29,
    STB_HEVC_ABS_MVD_GREATER0_FLAG_OFFSET = 31,
    STB_HEVC_ABS_MVD_GREATER1_FLAG_OFFSET = 33,
    STB_HEVC_MVP_LX_FLAG_OFFSET = 35,
    STB_HEVC_NO_RESIDUAL_DATA_FLAG_OFFSET = 36,
    STB_HEVC_SPLIT_TRANSFORM_FLAG_OFFSET = 37,
    STB_HEVC_CBF_LUMA_OFFSET = 40,
    STB_HEVC_CBF_CB_CR_OFFSET = 42,
    STB_HEVC_TRANSFORM_SKIP_FLAG_OFFSET = 47,
    STB_HEVC_EXPLICIT_RDPCM_FLAG_OFFSET = 49,
    STB_HEVC_EXPLICIT_RDPCM_DIR_FLAG_OFFSET = 51,
    STB_HEVC_LAST_SIG_COEFF_X_PREFIX_OFFSET = 53,
    STB_HEVC_LAST_SIG_COEFF_Y_PREFIX_OFFSET = 71,
    STB_HEVC_SIGNIFICANT_COEFF_GROUP_FLAG_OFFSET = 89,
    STB_HEVC_SIGNIFICANT_COEFF_FLAG_OFFSET = 93,
    STB_HEVC_COEFF_ABS_LEVEL_GREATER1_FLAG_OFFSET = 137,
    STB_HEVC_COEFF_ABS_LEVEL_GREATER2_FLAG_OFFSET = 161,
    STB_HEVC_LOG2_RES_SCALE_ABS_OFFSET = 167,
    STB_HEVC_RES_SCALE_SIGN_FLAG_OFFSET = 175,
    STB_HEVC_CU_CHROMA_QP_OFFSET_FLAG_OFFSET = 177,
    STB_HEVC_CU_CHROMA_QP_OFFSET_IDX_OFFSET = 178
};

struct stb_hevc_cabac {
    stbv_i32 low;
    stbv_i32 range;
    const stbv_u8 *bytestream;
    const stbv_u8 *bytestream_start;
    const stbv_u8 *bytestream_end;
};

static void stb_hevc_cabac_refill(struct stb_hevc_cabac *c)
{
    c->low += ((stbv_i32)c->bytestream[0] << 9) +
              ((stbv_i32)c->bytestream[1] << 1);
    c->low -= STB_HEVC_CABAC_MASK;
    if (c->bytestream < c->bytestream_end)
        c->bytestream += 2;
}

static void stb_hevc_cabac_refill2(struct stb_hevc_cabac *c)
{
    const stbv_u8 *tbl = stb_hevc_h264_cabac_tables;
    stbv_u32 x;
    int i;
    x = (stbv_u32)c->low ^ ((stbv_u32)c->low - 1U);
    i = 7 - (int)tbl[x >> (STB_HEVC_CABAC_BITS - 1)];
    x = (stbv_u32)(-STB_HEVC_CABAC_MASK);
    x += ((stbv_u32)c->bytestream[0] << 9) +
         ((stbv_u32)c->bytestream[1] << 1);
    c->low += (stbv_i32)(x << i);
    if (c->bytestream < c->bytestream_end)
        c->bytestream += 2;
}

static int stb_hevc_cabac_init(struct stb_hevc_cabac *c,
                               const stbv_u8 *buf, size_t size)
{
    c->bytestream_start = c->bytestream = buf;
    c->bytestream_end = buf + size;
    c->low = ((stbv_i32)buf[0] << 18) + ((stbv_i32)buf[1] << 10);
    c->bytestream += 2;
    if (((stbv_u64)(size_t)c->bytestream & 1) == 0) {
        c->low += (1 << 9);
    } else {
        c->low += ((stbv_i32)(*c->bytestream++) << 2) + 2;
    }
    c->range = 0x1FE;
    if ((c->range << (STB_HEVC_CABAC_BITS + 1)) < c->low)
        return -1;
    return 0;
}

static int stb_hevc_cabac_get(struct stb_hevc_cabac *c, stbv_u8 *state)
{
    const stbv_u8 *tbl = stb_hevc_h264_cabac_tables;
    int s = *state;
    int RangeLPS = (int)tbl[512 + 2 * (c->range & 0xC0) + s];
    int lps_mask;
    int bit;
    int shift;

    c->range -= RangeLPS;
    lps_mask = ((c->range << (STB_HEVC_CABAC_BITS + 1)) - c->low) >> 31;
    c->low -= (c->range << (STB_HEVC_CABAC_BITS + 1)) & lps_mask;
    c->range += (RangeLPS - c->range) & lps_mask;

    s ^= lps_mask;
    *state = tbl[1024 + 128 + s];
    bit = s & 1;

    shift = tbl[c->range];
    c->range <<= shift;
    c->low <<= shift;
    if (!(c->low & STB_HEVC_CABAC_MASK))
        stb_hevc_cabac_refill2(c);
    return bit;
}

static int stb_hevc_cabac_bypass(struct stb_hevc_cabac *c)
{
    int range;
    c->low += c->low;
    if (!(c->low & STB_HEVC_CABAC_MASK))
        stb_hevc_cabac_refill(c);
    range = c->range << (STB_HEVC_CABAC_BITS + 1);
    if (c->low < range)
        return 0;
    c->low -= range;
    return 1;
}

static int stb_hevc_cabac_terminate(struct stb_hevc_cabac *c)
{
    c->range -= 2;
    if (c->low < (c->range << (STB_HEVC_CABAC_BITS + 1))) {
        int shift;
        shift = (int)((stbv_u32)(c->range - 0x100) >> 31);
        c->range <<= shift;
        c->low <<= shift;
        if (!(c->low & STB_HEVC_CABAC_MASK))
            stb_hevc_cabac_refill(c);
        return 0;
    }
    return (int)(c->bytestream - c->bytestream_start);
}

static int stb_hevc_cabac_bypass_bits(struct stb_hevc_cabac *c, int n)
{
    int v = 0;
    while (n-- > 0)
        v = (v << 1) | stb_hevc_cabac_bypass(c);
    return v;
}

/* Context state handling. */
struct stb_hevc_cabac_state {
    stbv_u8 state[199];
    stbv_u8 stat_coeff[4];
};

static void stb_hevc_cabac_init_states(struct stb_hevc_cabac_state *cs,
                                       int slice_qp)
{
    int init_type = 0; /* I slice: 2 - HEVC_SLICE_I */
    int qp = slice_qp;
    int i;
    if (qp < 0) qp = 0;
    if (qp > 51) qp = 51;
    for (i = 0; i < 199; i++) {
        int init_value = stb_hevc_cabac_init_values[init_type][i];
        int m = (init_value >> 4) * 5 - 45;
        int n = ((init_value & 15) << 3) - 16;
        int pre = 2 * (((m * qp) >> 4) + n) - 127;
        pre ^= pre >> 31;
        if (pre > 124)
            pre = 124 + (pre & 1);
        cs->state[i] = (stbv_u8)pre;
    }
    for (i = 0; i < 4; i++)
        cs->stat_coeff[i] = 0;
}

#define STB_HEVC_GET_CABAC(lc, idx) \
    stb_hevc_cabac_get(&(lc)->cabac, &(lc)->cabac_state.state[(idx)])

#endif /* STB_HEVC_CABAC_H */
