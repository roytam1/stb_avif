/*
 * stb_hevc_residual.h - CABAC syntax helpers and residual coding.
 */
#ifndef STB_HEVC_RESIDUAL_H
#define STB_HEVC_RESIDUAL_H

#include "stb_hevc_internal.h"

#define STB_HEVC_SCAN_DIAG 0
#define STB_HEVC_SCAN_HORIZ 1
#define STB_HEVC_SCAN_VERT 2

#define STB_HEVC_CABAC_GET(d, idx) \
    stb_hevc_cabac_get(&(d)->cabac, &(d)->cstate.state[(idx)])

static int stb_hevc_sao_merge_flag(struct stb_hevc_dec *d)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_SAO_MERGE_FLAG_OFFSET);
}

static int stb_hevc_sao_type_idx(struct stb_hevc_dec *d)
{
    if (!STB_HEVC_CABAC_GET(d, STB_HEVC_SAO_TYPE_IDX_OFFSET))
        return 0;
    if (!stb_hevc_cabac_bypass(&d->cabac))
        return 1; /* SAO_BAND */
    return 2; /* SAO_EDGE */
}

static int stb_hevc_sao_band_position(struct stb_hevc_dec *d)
{
    return stb_hevc_cabac_bypass_bits(&d->cabac, 5);
}

static int stb_hevc_sao_offset_abs(struct stb_hevc_dec *d, int bit_depth)
{
    int bd = bit_depth < 10 ? bit_depth : 10;
    int length = (1 << (bd - 5)) - 1;
    int i = 0;
    while (i < length && stb_hevc_cabac_bypass(&d->cabac))
        i++;
    return i;
}

static int stb_hevc_sao_offset_sign(struct stb_hevc_dec *d)
{
    return stb_hevc_cabac_bypass(&d->cabac);
}

static int stb_hevc_sao_eo_class(struct stb_hevc_dec *d)
{
    int ret = stb_hevc_cabac_bypass(&d->cabac) << 1;
    ret |= stb_hevc_cabac_bypass(&d->cabac);
    return ret;
}

static int stb_hevc_end_of_slice_flag(struct stb_hevc_dec *d)
{
    return stb_hevc_cabac_terminate(&d->cabac);
}

static int stb_hevc_cu_transquant_bypass_flag(struct stb_hevc_dec *d)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_CU_TRANSQUANT_BYPASS_FLAG_OFFSET);
}

static int stb_hevc_split_coding_unit_flag(struct stb_hevc_dec *d,
                                           int x0, int y0, int ct_depth)
{
    const struct stb_hevc_sps *sps = d->sps;
    int inc = 0;
    int depth_left = 0, depth_top = 0;
    int x0b = x0 & ((1 << sps->log2_ctb_size) - 1);
    int y0b = y0 & ((1 << sps->log2_ctb_size) - 1);
    int x_cb = x0 >> sps->log2_min_cb_size;
    int y_cb = y0 >> sps->log2_min_cb_size;
    if (d->ctb_left_flag || x0b)
        depth_left = d->tab_ct_depth[y_cb * sps->min_cb_width + x_cb - 1];
    if (d->ctb_up_flag || y0b)
        depth_top = d->tab_ct_depth[(y_cb - 1) * sps->min_cb_width + x_cb];
    inc += (depth_left > ct_depth);
    inc += (depth_top > ct_depth);
    return STB_HEVC_CABAC_GET(d, STB_HEVC_SPLIT_CODING_UNIT_FLAG_OFFSET + inc);
}

static int stb_hevc_part_mode_decode(struct stb_hevc_dec *d, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET))
        return 0; /* PART_2Nx2N */
    if (log2_cb_size == sps->log2_min_cb_size) {
        if (d->cu_pred_mode == STB_HEVC_MODE_INTRA)
            return 3; /* PART_NxN */
        if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET + 1))
            return 1;
        if (log2_cb_size == 3)
            return 2;
        if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET + 2))
            return 2;
        return 3;
    }
    if (!sps->amp_enabled) {
        if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET + 1))
            return 1;
        return 2;
    }
    if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET + 1)) {
        if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET + 3))
            return 1;
        if (stb_hevc_cabac_bypass(&d->cabac))
            return 5;
        return 4;
    }
    if (STB_HEVC_CABAC_GET(d, STB_HEVC_PART_MODE_OFFSET + 3))
        return 2;
    if (stb_hevc_cabac_bypass(&d->cabac))
        return 7;
    return 6;
}

static int stb_hevc_pcm_flag(struct stb_hevc_dec *d)
{
    return stb_hevc_cabac_terminate(&d->cabac) != 0;
}

static int stb_hevc_prev_intra_luma_pred_flag(struct stb_hevc_dec *d)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_PREV_INTRA_LUMA_PRED_FLAG_OFFSET);
}

static int stb_hevc_mpm_idx_decode(struct stb_hevc_dec *d)
{
    int i = 0;
    while (i < 2 && stb_hevc_cabac_bypass(&d->cabac))
        i++;
    return i;
}

static int stb_hevc_rem_intra_luma_pred_mode(struct stb_hevc_dec *d)
{
    return stb_hevc_cabac_bypass_bits(&d->cabac, 5);
}

static int stb_hevc_intra_chroma_pred_mode_decode(struct stb_hevc_dec *d)
{
    int ret;
    if (!STB_HEVC_CABAC_GET(d, STB_HEVC_INTRA_CHROMA_PRED_MODE_OFFSET))
        return 4;
    ret = stb_hevc_cabac_bypass(&d->cabac) << 1;
    ret |= stb_hevc_cabac_bypass(&d->cabac);
    return ret;
}

static int stb_hevc_split_transform_flag_decode(struct stb_hevc_dec *d,
                                                int log2_trafo_size)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_SPLIT_TRANSFORM_FLAG_OFFSET +
                                5 - log2_trafo_size);
}

static int stb_hevc_cbf_cb_cr_decode(struct stb_hevc_dec *d, int trafo_depth)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_CBF_CB_CR_OFFSET + trafo_depth);
}

static int stb_hevc_cbf_luma_decode(struct stb_hevc_dec *d, int trafo_depth)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_CBF_LUMA_OFFSET + !trafo_depth);
}

static int stb_hevc_transform_skip_flag_decode(struct stb_hevc_dec *d, int c_idx)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_TRANSFORM_SKIP_FLAG_OFFSET + !!c_idx);
}

static int stb_hevc_cu_qp_delta_abs(struct stb_hevc_dec *d)
{
    int prefix = 0;
    int suffix = 0;
    int inc = 0;
    while (prefix < 5 &&
           STB_HEVC_CABAC_GET(d, STB_HEVC_CU_QP_DELTA_OFFSET + inc)) {
        prefix++;
        inc = 1;
    }
    if (prefix >= 5) {
        int k = 0;
        while (k < 7 && stb_hevc_cabac_bypass(&d->cabac)) {
            suffix += 1 << k;
            k++;
        }
        if (k == 7)
            return 0;
        while (k-- > 0)
            suffix += stb_hevc_cabac_bypass(&d->cabac) << k;
    }
    return prefix + suffix;
}

static int stb_hevc_cu_qp_delta_sign_flag(struct stb_hevc_dec *d)
{
    return stb_hevc_cabac_bypass(&d->cabac);
}

static int stb_hevc_cu_chroma_qp_offset_flag(struct stb_hevc_dec *d)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_CU_CHROMA_QP_OFFSET_FLAG_OFFSET);
}

static int stb_hevc_cu_chroma_qp_offset_idx(struct stb_hevc_dec *d,
                                            int list_len_minus1)
{
    int c_max = list_len_minus1 > 5 ? list_len_minus1 : 5;
    int i = 0;
    while (i < c_max &&
           STB_HEVC_CABAC_GET(d, STB_HEVC_CU_CHROMA_QP_OFFSET_IDX_OFFSET))
        i++;
    return i;
}

static stbv_u32 stb_hevc_last_sig_coeff_prefix(struct stb_hevc_dec *d,
                                               int c_idx, int log2_size,
                                               int *last_x, int *last_y)
{
    int i;
    int max = (log2_size << 1) - 1;
    int ctx_offset, ctx_shift;
    if (!c_idx) {
        ctx_offset = 3 * (log2_size - 2) + ((log2_size - 1) >> 2);
        ctx_shift = (log2_size + 1) >> 2;
    } else {
        ctx_offset = 15;
        ctx_shift = log2_size - 2;
    }
    i = 0;
    while (i < max &&
           STB_HEVC_CABAC_GET(d, STB_HEVC_LAST_SIG_COEFF_X_PREFIX_OFFSET +
                                 (i >> ctx_shift) + ctx_offset))
        i++;
    *last_x = i;
    i = 0;
    while (i < max &&
           STB_HEVC_CABAC_GET(d, STB_HEVC_LAST_SIG_COEFF_Y_PREFIX_OFFSET +
                                 (i >> ctx_shift) + ctx_offset))
        i++;
    *last_y = i;
    return 0;
}

static int stb_hevc_last_sig_coeff_suffix(struct stb_hevc_dec *d,
                                          int prefix)
{
    int i;
    int length = (prefix >> 1) - 1;
    int value = stb_hevc_cabac_bypass(&d->cabac);
    for (i = 1; i < length; i++)
        value = (value << 1) | stb_hevc_cabac_bypass(&d->cabac);
    return value;
}

static int stb_hevc_sig_coeff_group_flag(struct stb_hevc_dec *d,
                                         int c_idx, int ctx_cg)
{
    int inc = (ctx_cg < 1 ? ctx_cg : 1) + (c_idx > 0 ? 2 : 0);
    return STB_HEVC_CABAC_GET(d, STB_HEVC_SIGNIFICANT_COEFF_GROUP_FLAG_OFFSET +
                                 inc);
}

static int stb_hevc_sig_coeff_flag(struct stb_hevc_dec *d, int n,
                                   int offset, const stbv_u8 *ctx_map)
{
    int inc = ctx_map[n] + offset;
    return STB_HEVC_CABAC_GET(d, STB_HEVC_SIGNIFICANT_COEFF_FLAG_OFFSET + inc);
}

static int stb_hevc_sig_coeff_flag_0(struct stb_hevc_dec *d, int offset)
{
    return STB_HEVC_CABAC_GET(d, STB_HEVC_SIGNIFICANT_COEFF_FLAG_OFFSET + offset);
}

static int stb_hevc_coeff_greater1(struct stb_hevc_dec *d, int c_idx, int inc)
{
    if (c_idx > 0)
        inc += 16;
    return STB_HEVC_CABAC_GET(d, STB_HEVC_COEFF_ABS_LEVEL_GREATER1_FLAG_OFFSET +
                                 inc);
}

static int stb_hevc_coeff_greater2(struct stb_hevc_dec *d, int c_idx, int inc)
{
    if (c_idx > 0)
        inc += 4;
    return STB_HEVC_CABAC_GET(d, STB_HEVC_COEFF_ABS_LEVEL_GREATER2_FLAG_OFFSET +
                                 inc);
}

static int stb_hevc_coeff_abs_level_remaining(struct stb_hevc_dec *d,
                                              int rice)
{
    int prefix = 0;
    int suffix = 0;
    int k;
    if (rice < 0) rice = 0;
    while (prefix < 31 && stb_hevc_cabac_bypass(&d->cabac))
        prefix++;
    if (prefix < 3) {
        suffix = stb_hevc_cabac_bypass_bits(&d->cabac, rice);
        return (prefix << rice) + suffix;
    } else {
        int prefix_minus3 = prefix - 3;
        if (prefix == 31 || prefix_minus3 + rice > 22)
            return 0;
        k = prefix_minus3 + rice;
        if (k > 16) {
            suffix = stb_hevc_cabac_bypass_bits(&d->cabac, 16) << (k - 16);
            suffix |= stb_hevc_cabac_bypass_bits(&d->cabac, k - 16);
        } else if (k > 0) {
            suffix = stb_hevc_cabac_bypass_bits(&d->cabac, k);
        }
        return (((1 << prefix_minus3) + 3 - 1) << rice) + suffix;
    }
}

static void stb_hevc_transform_rdpcm(stbv_i16 *coeffs, int log2_size, int mode)
{
    int size = 1 << log2_size;
    int x, y;
    if (mode) {
        coeffs += size;
        for (y = 0; y < size - 1; y++) {
            for (x = 0; x < size; x++)
                coeffs[x] = (stbv_i16)(coeffs[x] + coeffs[x - size]);
            coeffs += size;
        }
    } else {
        for (y = 0; y < size; y++) {
            for (x = 1; x < size; x++)
                coeffs[x] = (stbv_i16)(coeffs[x] + coeffs[x - 1]);
            coeffs += size;
        }
    }
}

static int stb_hevc_cu_qp_for_chroma(const struct stb_hevc_sps *sps,
                                     int qp_y, int offset)
{
    static const int qp_c[14] = {
        29, 30, 31, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37
    };
    int qp_i = qp_y + offset;
    int qp;
    if (qp_i < -sps->qp_bd_offset) qp_i = -sps->qp_bd_offset;
    if (qp_i > 57) qp_i = 57;
    if (sps->chroma_format_idc == 1) {
        if (qp_i < 30)
            qp = qp_i;
        else if (qp_i > 43)
            qp = qp_i - 6;
        else
            qp = qp_c[qp_i - 30];
    } else {
        qp = qp_i;
        if (qp > 51) qp = 51;
    }
    qp += sps->qp_bd_offset;
    return qp;
}

static void stb_hevc_residual_coding(struct stb_hevc_dec *d,
                                     int x0, int y0,
                                     int log2_trafo_size,
                                     int scan_idx, int c_idx)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int transform_skip_flag = 0;
    int last_x, last_y;
    int last_scan_pos;
    int n_end;
    int num_coeff = 0;
    int greater1_ctx = 1;
    int num_last_subset;
    int max_xy, col_limit;
    int x_cg_last_sig, y_cg_last_sig;
    const stbv_u8 *scan_x_cg, *scan_y_cg, *scan_x_off, *scan_y_off;
    int hshift = sps->hshift[c_idx];
    int vshift = sps->vshift[c_idx];
    int trafo_size = 1 << log2_trafo_size;
    stbv_i16 coeffs[1024];
    stbv_u8 sig_cg[8][8];
    int i, n, m;
    int qp, shift = 0, add = 0, scale = 0, scale_m = 16, dc_scale = 16;
    const stbv_u8 *scale_matrix = 0;
    int pred_mode_intra = (c_idx == 0) ? d->tu_intra_pred_mode :
                                         d->tu_intra_pred_mode_c;
    int explicit_rdpcm_flag = 0;
    int explicit_rdpcm_dir_flag = 0;
    stbv_u16 *dst;
    int dst_stride;

    (void)stb_hevc_last_sig_coeff_prefix;
    memset(coeffs, 0, sizeof(coeffs));
    memset(sig_cg, 0, sizeof(sig_cg));

    if (c_idx == 0) {
        qp = d->qp_y + sps->qp_bd_offset;
    } else {
        qp = d->qp_y + sps->qp_bd_offset;
        (void)qp;
    }

    if (!d->cu_transquant_bypass_flag) {
        static const stbv_u8 rem6[51 + 4 * 6 + 1] = {
            0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2,
            3, 4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5,
            0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3,
            4, 5, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3
        };
        static const stbv_u8 div6[51 + 4 * 6 + 1] = {
            0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3,
            3, 3, 3, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6,
            7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 10, 10, 10,
            10, 10, 10, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12
        };
        static const stbv_u8 level_scale[6] = { 40, 45, 51, 57, 64, 72 };
        int qp_y = d->qp_y;

        if (pps->transform_skip_enabled_flag &&
            log2_trafo_size <= pps->log2_max_transform_skip_block_size)
            transform_skip_flag = stb_hevc_transform_skip_flag_decode(d, c_idx);

        if (c_idx == 0) {
            qp = qp_y + sps->qp_bd_offset;
        } else {
            int offset;
            if (c_idx == 1)
                offset = pps->cb_qp_offset + d->sh.slice_cb_qp_offset +
                         d->cu_qp_offset_cb;
            else
                offset = pps->cr_qp_offset + d->sh.slice_cr_qp_offset +
                         d->cu_qp_offset_cr;
            qp = stb_hevc_cu_qp_for_chroma(sps, qp_y, offset);
        }
        shift = sps->bit_depth + log2_trafo_size - 5;
        add = 1 << (shift - 1);
        if (qp < 0) qp = 0;
        if (qp > 51 + 4 * 6) qp = 51 + 4 * 6;
        scale = level_scale[rem6[qp]] << div6[qp];
        scale_m = 16;
        dc_scale = 16;
        if (sps->scaling_list_enabled &&
            !(transform_skip_flag && log2_trafo_size > 2)) {
            const struct stb_hevc_scaling_list *sl =
                pps->scaling_list_data_present_flag ?
                &pps->scaling_list : &sps->scaling_list;
            int matrix_id = 3 * (d->cu_pred_mode != STB_HEVC_MODE_INTRA) + c_idx;
            scale_matrix = sl->sl[log2_trafo_size - 2][matrix_id];
            if (log2_trafo_size >= 4)
                dc_scale = sl->sl_dc[log2_trafo_size - 4][matrix_id];
        }
    }

    if (d->cu_pred_mode != STB_HEVC_MODE_INTRA && sps->explicit_rdpcm_enabled &&
        (transform_skip_flag || d->cu_transquant_bypass_flag)) {
        explicit_rdpcm_flag = STB_HEVC_CABAC_GET(d,
            STB_HEVC_EXPLICIT_RDPCM_FLAG_OFFSET + !!c_idx);
        if (explicit_rdpcm_flag)
            explicit_rdpcm_dir_flag = STB_HEVC_CABAC_GET(d,
                STB_HEVC_EXPLICIT_RDPCM_DIR_FLAG_OFFSET + !!c_idx);
    }

    stb_hevc_last_sig_coeff_prefix(d, c_idx, log2_trafo_size, &last_x, &last_y);
    if (last_x > 3) {
        int suffix = stb_hevc_last_sig_coeff_suffix(d, last_x);
        last_x = (1 << ((last_x >> 1) - 1)) * (2 + (last_x & 1)) + suffix;
    }
    if (last_y > 3) {
        int suffix = stb_hevc_last_sig_coeff_suffix(d, last_y);
        last_y = (1 << ((last_y >> 1) - 1)) * (2 + (last_y & 1)) + suffix;
    }
    if (scan_idx == STB_HEVC_SCAN_VERT) {
        int t = last_x; last_x = last_y; last_y = t;
    }
    x_cg_last_sig = last_x >> 2;
    y_cg_last_sig = last_y >> 2;

    if (scan_idx == STB_HEVC_SCAN_DIAG) {
        int lx = last_x & 3;
        int ly = last_y & 3;
        scan_x_off = stb_hevc_diag_scan4x4_x;
        scan_y_off = stb_hevc_diag_scan4x4_y;
        num_coeff = stb_hevc_diag_scan4x4_inv[ly][lx];
        if (trafo_size == 4) {
            scan_x_cg = stb_hevc_scan_1x1;
            scan_y_cg = stb_hevc_scan_1x1;
        } else if (trafo_size == 8) {
            num_coeff += stb_hevc_diag_scan2x2_inv[y_cg_last_sig][x_cg_last_sig] << 4;
            scan_x_cg = stb_hevc_diag_scan2x2_x;
            scan_y_cg = stb_hevc_diag_scan2x2_y;
        } else if (trafo_size == 16) {
            num_coeff += stb_hevc_diag_scan4x4_inv[y_cg_last_sig][x_cg_last_sig] << 4;
            scan_x_cg = stb_hevc_diag_scan4x4_x;
            scan_y_cg = stb_hevc_diag_scan4x4_y;
        } else {
            num_coeff += stb_hevc_diag_scan8x8_inv[y_cg_last_sig][x_cg_last_sig] << 4;
            scan_x_cg = stb_hevc_diag_scan8x8_x;
            scan_y_cg = stb_hevc_diag_scan8x8_y;
        }
    } else if (scan_idx == STB_HEVC_SCAN_HORIZ) {
        scan_x_cg = stb_hevc_horiz_scan2x2_x;
        scan_y_cg = stb_hevc_horiz_scan2x2_y;
        scan_x_off = stb_hevc_horiz_scan4x4_x;
        scan_y_off = stb_hevc_horiz_scan4x4_y;
        num_coeff = stb_hevc_horiz_scan8x8_inv[last_y][last_x];
    } else {
        scan_x_cg = stb_hevc_horiz_scan2x2_y;
        scan_y_cg = stb_hevc_horiz_scan2x2_x;
        scan_x_off = stb_hevc_horiz_scan4x4_y;
        scan_y_off = stb_hevc_horiz_scan4x4_x;
        num_coeff = stb_hevc_horiz_scan8x8_inv[last_x][last_y];
    }
    num_coeff++;
    num_last_subset = (num_coeff - 1) >> 4;

    max_xy = last_x > last_y ? last_x : last_y;
    col_limit = last_x + last_y + 4;
    if (max_xy < 4)
        col_limit = col_limit < 4 ? col_limit : 4;
    else if (max_xy < 8)
        col_limit = col_limit < 8 ? col_limit : 8;
    else if (max_xy < 12)
        col_limit = col_limit < 24 ? col_limit : 24;


    for (i = num_last_subset; i >= 0; i--) {
        int x_cg, y_cg, x_c, y_c, pos;
        int implicit_non_zero_coeff = 0;
        stbv_s64 trans_coeff_level;
        int prev_sig = 0;
        int offset = i << 4;
        int rice_init_local = 0;
        stbv_u8 sig_flag_idx[16];
        int nb_sig = 0;
        const stbv_u8 *ctx_map_p;

        x_cg = scan_x_cg[i];
        y_cg = scan_y_cg[i];
        if ((i < num_last_subset) && (i > 0)) {
            int ctx_cg = 0;
            if (x_cg < (1 << (log2_trafo_size - 2)) - 1)
                ctx_cg += sig_cg[x_cg + 1][y_cg];
            if (y_cg < (1 << (log2_trafo_size - 2)) - 1)
                ctx_cg += sig_cg[x_cg][y_cg + 1];
            sig_cg[x_cg][y_cg] =
                (stbv_u8)stb_hevc_sig_coeff_group_flag(d, c_idx, ctx_cg);
            implicit_non_zero_coeff = 1;
        } else {
            sig_cg[x_cg][y_cg] =
                (stbv_u8)((x_cg == x_cg_last_sig && y_cg == y_cg_last_sig) ||
                          (x_cg == 0 && y_cg == 0));
        }
        last_scan_pos = num_coeff - offset - 1;
        if (i == num_last_subset) {
            n_end = last_scan_pos - 1;
            sig_flag_idx[0] = (stbv_u8)last_scan_pos;
            nb_sig = 1;
        } else {
            n_end = 15;
        }
        if (x_cg < ((1 << log2_trafo_size) - 1) >> 2)
            prev_sig = !!sig_cg[x_cg + 1][y_cg];
        if (y_cg < ((1 << log2_trafo_size) - 1) >> 2)
            prev_sig += (!!sig_cg[x_cg][y_cg + 1]) << 1;
        if (sig_cg[x_cg][y_cg] && n_end >= 0) {
            int scf_offset = 0;
            int nb0;
            if (sps->transform_skip_context_enabled &&
                (transform_skip_flag || d->cu_transquant_bypass_flag)) {
                ctx_map_p = &stb_hevc_ctx_idx_map[scan_idx][4 * 16];
                if (c_idx == 0)
                    scf_offset = 40;
                else
                    scf_offset = 14 + 27;
            } else {
                if (c_idx != 0)
                    scf_offset = 27;
                if (log2_trafo_size == 2) {
                    ctx_map_p = &stb_hevc_ctx_idx_map[scan_idx][0];
                } else {
                    ctx_map_p = &stb_hevc_ctx_idx_map[scan_idx][(prev_sig + 1) << 4];
                    if (c_idx == 0) {
                        if (x_cg > 0 || y_cg > 0)
                            scf_offset += 3;
                        if (log2_trafo_size == 3)
                            scf_offset += (scan_idx == STB_HEVC_SCAN_DIAG) ? 9 : 15;
                        else
                            scf_offset += 21;
                    } else {
                        if (log2_trafo_size == 3)
                            scf_offset += 9;
                        else
                            scf_offset += 12;
                    }
                }
            }
            nb0 = nb_sig;
            for (n = n_end; n > 0; n--) {
                int sig = stb_hevc_sig_coeff_flag(d, n, scf_offset, ctx_map_p);
                sig_flag_idx[nb_sig] = (stbv_u8)n;
                nb_sig += sig;
            }
            if (nb_sig != nb0)
                implicit_non_zero_coeff = 0;
            if (implicit_non_zero_coeff == 0) {
                if (sps->transform_skip_context_enabled &&
                    (transform_skip_flag || d->cu_transquant_bypass_flag)) {
                    if (c_idx == 0)
                        scf_offset = 42;
                    else
                        scf_offset = 16 + 27;
                } else {
                    if (i == 0) {
                        scf_offset = (c_idx == 0) ? 0 : 27;
                    } else {
                        scf_offset = 2 + scf_offset;
                    }
                }
                sig_flag_idx[nb_sig] = 0;
                nb_sig += stb_hevc_sig_coeff_flag_0(d, scf_offset);
            } else {
                sig_flag_idx[nb_sig] = 0;
                nb_sig++;
            }
        }
        n_end = nb_sig;
        if (n_end) {
            int first_nz_pos_in_cg;
            int last_nz_pos_in_cg;
            int c_rice_param = 0;
            int first_greater1_coeff_idx = -1;
            stbv_u8 greater1_flag[8];
            stbv_u16 coeff_sign_flag = 0;
            int sum_abs = 0;
            int sign_hidden;
            int sb_type = 0;
            int gt1_mask = 0;
            int ctx_set = (i > 0 && c_idx == 0) ? 2 : 0;

            if (sps->persistent_rice_adaptation_enabled) {
                if (!transform_skip_flag && !d->cu_transquant_bypass_flag)
                    sb_type = 2 * (c_idx == 0 ? 1 : 0);
                else
                    sb_type = 2 * (c_idx == 0 ? 1 : 0) + 1;
                c_rice_param = d->cstate.stat_coeff[sb_type] / 4;
            }
            if (!(i == num_last_subset) && greater1_ctx == 0)
                ctx_set++;
            greater1_ctx = 1;
            last_nz_pos_in_cg = sig_flag_idx[0];
            for (m = 0; m < (n_end > 8 ? 8 : n_end); m++) {
                int inc = (ctx_set << 2) + greater1_ctx;
                int flag = stb_hevc_coeff_greater1(d, c_idx, inc);
                greater1_flag[m] = (stbv_u8)flag;
                gt1_mask |= flag << m;
                greater1_ctx = (greater1_ctx +
                                (int)(((unsigned)greater1_ctx - 1U) < 2U)) &
                               (flag - 1);
            }
            if (gt1_mask) {
                int t = 0;
                while (!(gt1_mask & (1 << t)))
                    t++;
                first_greater1_coeff_idx = t;
            }
            first_nz_pos_in_cg = sig_flag_idx[n_end - 1];
            if (d->cu_transquant_bypass_flag ||
                (d->cu_pred_mode == STB_HEVC_MODE_INTRA &&
                 sps->implicit_rdpcm_enabled && transform_skip_flag &&
                 (pred_mode_intra == 10 || pred_mode_intra == 26)) ||
                explicit_rdpcm_flag)
                sign_hidden = 0;
            else
                sign_hidden = (last_nz_pos_in_cg - first_nz_pos_in_cg >= 4);

            if (first_greater1_coeff_idx != -1) {
                greater1_flag[first_greater1_coeff_idx] =
                    (stbv_u8)(greater1_flag[first_greater1_coeff_idx] +
                              stb_hevc_coeff_greater2(d, c_idx, ctx_set));
            }
            if (!pps->sign_data_hiding_flag || !sign_hidden) {
                coeff_sign_flag = (stbv_u32)stb_hevc_cabac_bypass_bits(&d->cabac,
                                                                       nb_sig);
                coeff_sign_flag <<= (16 - nb_sig);
            } else {
                coeff_sign_flag = (stbv_u32)stb_hevc_cabac_bypass_bits(&d->cabac,
                                                                       nb_sig - 1);
                coeff_sign_flag <<= (16 - (nb_sig - 1));
            }
            for (m = 0; m < n_end; m++) {
                stbv_s64 sign;
                n = sig_flag_idx[m];
                x_c = (x_cg << 2) + scan_x_off[n];
                y_c = (y_cg << 2) + scan_y_off[n];
                if (m < 8) {
                    trans_coeff_level = 1 + greater1_flag[m];
                    if (trans_coeff_level ==
                        ((m == first_greater1_coeff_idx) ? 3 : 2)) {
                        int rem = stb_hevc_coeff_abs_level_remaining(d, c_rice_param);
                        trans_coeff_level += rem;
                        if (trans_coeff_level > (3 << c_rice_param))
                            c_rice_param = c_rice_param + 1;
                        if (c_rice_param > (sps->persistent_rice_adaptation_enabled ?
                                            16 + 6 : 4))
                            c_rice_param = sps->persistent_rice_adaptation_enabled ?
                                           16 + 6 : 4;
                        if (sps->persistent_rice_adaptation_enabled && !rice_init_local) {
                            int c_rice_p_init = d->cstate.stat_coeff[sb_type] / 4;
                            if (rem >= (3 << c_rice_p_init))
                                d->cstate.stat_coeff[sb_type]++;
                            else if (2 * rem < (1 << c_rice_p_init))
                                if (d->cstate.stat_coeff[sb_type] > 0)
                                    d->cstate.stat_coeff[sb_type]--;
                            rice_init_local = 1;
                        }
                    }
                } else {
                    int rem = stb_hevc_coeff_abs_level_remaining(d, c_rice_param);
                    trans_coeff_level = 1 + rem;
                    if (trans_coeff_level > (3 << c_rice_param))
                        c_rice_param = c_rice_param + 1;
                    if (c_rice_param > (sps->persistent_rice_adaptation_enabled ?
                                        16 + 6 : 4))
                        c_rice_param = sps->persistent_rice_adaptation_enabled ?
                                       16 + 6 : 4;
                    if (sps->persistent_rice_adaptation_enabled && !rice_init_local) {
                        int c_rice_p_init = d->cstate.stat_coeff[sb_type] / 4;
                        if (rem >= (3 << c_rice_p_init))
                            d->cstate.stat_coeff[sb_type]++;
                        else if (2 * rem < (1 << c_rice_p_init))
                            if (d->cstate.stat_coeff[sb_type] > 0)
                                d->cstate.stat_coeff[sb_type]--;
                        rice_init_local = 1;
                    }
                }
                if (pps->sign_data_hiding_flag && sign_hidden) {
                    sum_abs += (int)trans_coeff_level;
                    if (n == first_nz_pos_in_cg && (sum_abs & 1))
                        trans_coeff_level = -trans_coeff_level;
                }
                sign = -(stbv_s64)(coeff_sign_flag >> 15);
                trans_coeff_level = (trans_coeff_level ^ sign) - sign;
                coeff_sign_flag <<= 1;
                if (!d->cu_transquant_bypass_flag) {
                    if (sps->scaling_list_enabled &&
                        !(transform_skip_flag && log2_trafo_size > 2)) {
                        if (y_c || x_c || log2_trafo_size < 4) {
                            switch (log2_trafo_size) {
                            case 3: pos = (y_c << 3) + x_c; break;
                            case 4: pos = ((y_c >> 1) << 3) + (x_c >> 1); break;
                            case 5: pos = ((y_c >> 2) << 3) + (x_c >> 2); break;
                            default: pos = (y_c << 2) + x_c; break;
                            }
                            scale_m = scale_matrix[pos];
                        } else {
                            scale_m = dc_scale;
                        }
                    }
                    trans_coeff_level = (trans_coeff_level * scale * scale_m + add) >> shift;
                    if (trans_coeff_level > 32767) trans_coeff_level = 32767;
                    if (trans_coeff_level < -32768) trans_coeff_level = -32768;
                }
                coeffs[y_c * trafo_size + x_c] = (stbv_i16)trans_coeff_level;
            }
        }
    }

    if (d->cu_transquant_bypass_flag) {
        if (explicit_rdpcm_flag ||
            (sps->implicit_rdpcm_enabled &&
             (pred_mode_intra == 10 || pred_mode_intra == 26))) {
            int mode = sps->implicit_rdpcm_enabled ?
                       (pred_mode_intra == 26) : explicit_rdpcm_dir_flag;
            stb_hevc_transform_rdpcm(coeffs, log2_trafo_size, mode);
        }
    } else if (transform_skip_flag) {
        if (sps->transform_skip_rotation_enabled && log2_trafo_size == 2 &&
            d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
            for (i = 0; i < 8; i++) {
                stbv_i16 t = coeffs[i];
                coeffs[i] = coeffs[16 - i - 1];
                coeffs[16 - i - 1] = t;
            }
        }
        stb_hevc_dequant_transform_skip(coeffs, log2_trafo_size, sps->bit_depth);
        if (explicit_rdpcm_flag ||
            (sps->implicit_rdpcm_enabled &&
             d->cu_pred_mode == STB_HEVC_MODE_INTRA &&
             (pred_mode_intra == 10 || pred_mode_intra == 26))) {
            int mode = explicit_rdpcm_flag ? explicit_rdpcm_dir_flag :
                       (pred_mode_intra == 26);
            stb_hevc_transform_rdpcm(coeffs, log2_trafo_size, mode);
        }
    } else if (d->cu_pred_mode == STB_HEVC_MODE_INTRA && c_idx == 0 &&
               log2_trafo_size == 2) {
        stb_hevc_transform_4x4_luma(coeffs, sps->bit_depth);
    } else {
        if (max_xy == 0)
            stb_hevc_idct_dc(coeffs, log2_trafo_size, sps->bit_depth);
        else
            stb_hevc_idct(coeffs, log2_trafo_size, col_limit, sps->bit_depth);
    }

    dst_stride = d->stride[c_idx];
    dst = d->plane[c_idx] + (y0 >> vshift) * dst_stride + (x0 >> hshift);
    for (i = 0; i < trafo_size; i++) {
        int xx;
        for (xx = 0; xx < trafo_size; xx++) {
            int v = (int)dst[i * dst_stride + xx] +
                    (int)coeffs[i * trafo_size + xx];
            dst[i * dst_stride + xx] =
                (stbv_u16)stb_hevc_clip_pixel(v, sps->bit_depth);
        }
    }
}

#endif /* STB_HEVC_RESIDUAL_H */
