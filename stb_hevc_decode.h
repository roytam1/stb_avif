/*
 * stb_hevc_decode.h - HEVC still-picture decoder (intra / IDR).
 */
#ifndef STB_HEVC_DECODE_H
#define STB_HEVC_DECODE_H

#include "stb_hevc_internal.h"
#include "stb_hevc_pred.h"
#include "stb_hevc_residual.h"
#include "stb_hevc_filter.h"

/* ---- allocation helpers ---- */

static void stb_hevc_clear_picture(struct stb_hevc_dec *d)
{
    int c;
    for (c = 0; c < 3; c++) {
        if (d->plane[c]) stb_avif_free_internal(d->plane[c]);
        if (d->sao_src[c]) stb_avif_free_internal(d->sao_src[c]);
        d->plane[c] = 0;
        d->sao_src[c] = 0;
    }
    if (d->is_pcm) stb_avif_free_internal(d->is_pcm);
    if (d->qp_y_tab) stb_avif_free_internal(d->qp_y_tab);
    if (d->tab_ipm) stb_avif_free_internal(d->tab_ipm);
    if (d->tab_ct_depth) stb_avif_free_internal(d->tab_ct_depth);
    if (d->horizontal_bs) stb_avif_free_internal(d->horizontal_bs);
    if (d->vertical_bs) stb_avif_free_internal(d->vertical_bs);
    if (d->min_tb_addr_zs_base) stb_avif_free_internal(d->min_tb_addr_zs_base);
    if (d->sao) stb_avif_free_internal(d->sao);
    if (d->deblock_beta) stb_avif_free_internal(d->deblock_beta);
    if (d->deblock_tc) stb_avif_free_internal(d->deblock_tc);
    if (d->filter_slice_edges) stb_avif_free_internal(d->filter_slice_edges);
    if (d->tab_slice_address) stb_avif_free_internal(d->tab_slice_address);
    d->is_pcm = 0;
    d->qp_y_tab = 0;
    d->tab_ipm = 0;
    d->tab_ct_depth = 0;
    d->horizontal_bs = 0;
    d->vertical_bs = 0;
    d->min_tb_addr_zs_base = 0;
    d->min_tb_addr_zs = 0;
    d->sao = 0;
    d->deblock_beta = 0;
    d->deblock_tc = 0;
    d->filter_slice_edges = 0;
    d->tab_slice_address = 0;
}

static void stb_hevc_dec_free(struct stb_hevc_dec *d)
{
    int i;
    stb_hevc_clear_picture(d);
    for (i = 0; i < 16; i++) {
        if (d->sps_list[i]) {
            stb_avif_free_internal(d->sps_list[i]);
            d->sps_list[i] = 0;
        }
    }
    for (i = 0; i < 64; i++) {
        if (d->pps_list[i]) {
            stb_hevc_free_pps(d->pps_list[i]);
            d->pps_list[i] = 0;
        }
    }
    if (d->sh.entry_point_offset) {
        stb_avif_free_internal(d->sh.entry_point_offset);
        d->sh.entry_point_offset = 0;
    }
}

static int stb_hevc_alloc_picture(struct stb_hevc_dec *d,
                                  const struct stb_hevc_sps *sps,
                                  const struct stb_hevc_pps *pps)
{
    int c;
    int c_count;
    int min_tb_stride, log2_diff_tb;
    int x, y;

    stb_hevc_clear_picture(d);
    d->sps = sps;
    d->pps = pps;
    d->bit_depth = sps->bit_depth;
    d->chroma_format_idc = sps->chroma_format_idc;
    c_count = sps->chroma_format_idc ? 3 : 1;
    for (c = 0; c < 3; c++) {
        d->plane_w[c] = 0;
        d->plane_h[c] = 0;
        d->stride[c] = 0;
    }
    d->plane_w[0] = sps->width;
    d->plane_h[0] = sps->height;
    d->stride[0] = ((sps->width + 63) & ~63) + 64;
    for (c = 1; c < 3; c++) {
        if (c < c_count) {
            d->plane_w[c] = sps->width >> sps->hshift[c];
            d->plane_h[c] = sps->height >> sps->vshift[c];
            d->stride[c] = ((d->plane_w[c] + 63) & ~63) + 64;
        }
    }
    for (c = 0; c < c_count; c++) {
        size_t bytes = (size_t)d->stride[c] * (size_t)(d->plane_h[c] + 16);
        d->plane[c] = (stbv_u16 *)stb_avif_calloc(bytes, sizeof(stbv_u16));
        d->sao_src[c] = (stbv_u16 *)stb_avif_calloc(bytes, sizeof(stbv_u16));
        if (!d->plane[c] || !d->sao_src[c])
            goto oom;
    }
    d->is_pcm = (stbv_u8 *)stb_avif_calloc(
        (size_t)(sps->min_pu_width + 2) * (size_t)(sps->min_pu_height + 2), 1);
    d->qp_y_tab = (signed char *)stb_avif_calloc(
        (size_t)(sps->min_cb_width + 2) * (size_t)(sps->min_cb_height + 2), 1);
    d->tab_ipm = (stbv_u8 *)stb_avif_calloc(
        (size_t)sps->min_pu_width * (size_t)sps->min_pu_height, 1);
    d->tab_ct_depth = (stbv_u8 *)stb_avif_calloc(
        (size_t)sps->min_cb_width * (size_t)sps->min_cb_height, 1);
    d->bs_width = (sps->width >> 2) + 1;
    d->bs_height = (sps->height >> 2) + 1;
    d->horizontal_bs = (stbv_u8 *)stb_avif_calloc(
        (size_t)d->bs_width * (size_t)d->bs_height, 1);
    d->vertical_bs = (stbv_u8 *)stb_avif_calloc(
        (size_t)d->bs_width * (size_t)d->bs_height, 1);
    log2_diff_tb = sps->log2_ctb_size - sps->log2_min_tb_size;
    min_tb_stride = sps->tb_mask + 2;
    d->min_tb_zs_stride = min_tb_stride;
    d->min_tb_addr_zs_base = (int *)stb_avif_calloc(
        (size_t)min_tb_stride * (size_t)min_tb_stride, sizeof(int));
    d->sao = (struct stb_hevc_sao_params *)stb_avif_calloc(
        (size_t)sps->ctb_size, sizeof(struct stb_hevc_sao_params));
    d->deblock_beta = (int *)stb_avif_calloc((size_t)sps->ctb_size, sizeof(int));
    d->deblock_tc = (int *)stb_avif_calloc((size_t)sps->ctb_size, sizeof(int));
    d->filter_slice_edges = (stbv_u8 *)stb_avif_calloc((size_t)sps->ctb_size, 1);
    d->tab_slice_address = (int *)stb_avif_calloc((size_t)sps->ctb_size, sizeof(int));
    if (!d->is_pcm || !d->qp_y_tab || !d->tab_ipm || !d->tab_ct_depth ||
        !d->horizontal_bs || !d->vertical_bs || !d->min_tb_addr_zs_base ||
        !d->sao || !d->deblock_beta || !d->deblock_tc ||
        !d->filter_slice_edges || !d->tab_slice_address)
        goto oom;
    for (x = 0; x < sps->ctb_size; x++)
        d->tab_slice_address[x] = -1;
    {
        int *tab = d->min_tb_addr_zs_base;
        for (y = 0; y < min_tb_stride; y++) {
            tab[y * min_tb_stride] = -1;
            tab[y] = -1;
        }
        d->min_tb_addr_zs = tab + min_tb_stride + 1;
        if (!pps->mapping_ready)
            goto oom;
        for (y = 0; y <= sps->tb_mask; y++) {
            for (x = 0; x <= sps->tb_mask; x++) {
                int tb_x = x >> log2_diff_tb;
                int tb_y = y >> log2_diff_tb;
                int rs = sps->ctb_width * tb_y + tb_x;
                int val = pps->ctb_addr_rs_to_ts[rs] << (log2_diff_tb * 2);
                int k;
                for (k = 0; k < log2_diff_tb; k++) {
                    int m = 1 << k;
                    val += (m & x ? m * m : 0) + (m & y ? 2 * m * m : 0);
                }
                d->min_tb_addr_zs[y * min_tb_stride + x] = val;
            }
        }
    }
    return 0;
oom:
    stb_hevc_clear_picture(d);
    return -1;
}

/* ---- slice header ---- */

static int stb_hevc_is_irap(int nal_type)
{
    return nal_type >= 16 && nal_type <= 23;
}

static int stb_hevc_is_idr(int nal_type)
{
    return nal_type == 19 || nal_type == 20;
}

static int stb_hevc_parse_slice_header(struct stb_hevc_dec *d,
                                       struct stb_av1_getbits *gb,
                                       int nal_type)
{
    const struct stb_hevc_pps *pps;
    const struct stb_hevc_sps *sps;
    struct stb_hevc_slice sh;
    int slice_address_length;
    int i;

    memset(&sh, 0, sizeof(sh));
    sh.first_slice_in_pic_flag = (int)stb_av1_get_bit(gb);
    if (stb_hevc_is_irap(nal_type))
        sh.no_output_of_prior_pics_flag = (int)stb_av1_get_bit(gb);
    sh.pps_id = stb_hevc_gb_ue(gb);
    if (gb->error || sh.pps_id < 0 || sh.pps_id >= 64)
        return -1;
    pps = d->pps_list[sh.pps_id];
    if (!pps || !pps->mapping_ready)
        return -1;
    sps = d->sps_list[pps->sps_id];
    if (!sps)
        return -1;
    d->pps = pps;
    d->sps = sps;

    sh.dependent_slice_segment_flag = 0;
    if (!sh.first_slice_in_pic_flag) {
        int n = sps->ctb_width * sps->ctb_height;
        if (pps->dependent_slice_segments_enabled_flag)
            sh.dependent_slice_segment_flag = (int)stb_av1_get_bit(gb);
        if (sh.dependent_slice_segment_flag)
            return -1;
        slice_address_length = 0;
        while ((1 << slice_address_length) < n)
            slice_address_length++;
        sh.slice_segment_addr = stb_hevc_gb_u(gb, slice_address_length);
        if (sh.slice_segment_addr >= n)
            return -1;
        sh.slice_addr = sh.slice_segment_addr;
    } else {
        sh.slice_segment_addr = 0;
        sh.slice_addr = 0;
    }

    if (!sh.dependent_slice_segment_flag) {
        for (i = 0; i < pps->num_extra_slice_header_bits; i++)
            stb_av1_get_bit(gb);
        sh.slice_type = stb_hevc_gb_ue(gb);
        if (gb->error || sh.slice_type != 2)
            return -1; /* HEVC_SLICE_I only */
        if (pps->output_flag_present_flag)
            sh.pic_output_flag = (int)stb_av1_get_bit(gb);
        else
            sh.pic_output_flag = 1;
        if (sps->separate_colour_plane_flag)
            sh.colour_plane_id = (int)stb_av1_get_bits(gb, 2);
        if (!stb_hevc_is_idr(nal_type) || d->nuh_layer_id > 0) {
            /* Full POC / RPS parsing is only needed for non-IDR pictures. */
            if (!stb_hevc_is_idr(nal_type)) {
                return -1;
            }
        } else {
            sh.poc = 0;
            sh.pic_order_cnt_lsb = 0;
        }
        if (sps->sao_enabled) {
            sh.slice_sao_flag[0] = (int)stb_av1_get_bit(gb);
            if (sps->chroma_format_idc) {
                int v = (int)stb_av1_get_bit(gb);
                sh.slice_sao_flag[1] = v;
                sh.slice_sao_flag[2] = v;
            }
        }
        sh.slice_qp_delta = stb_hevc_gb_se(gb);
        if (gb->error)
            return -1;
        if (pps->pic_slice_level_chroma_qp_offsets_present_flag) {
            sh.slice_cb_qp_offset = stb_hevc_gb_se(gb);
            sh.slice_cr_qp_offset = stb_hevc_gb_se(gb);
            if (gb->error || sh.slice_cb_qp_offset < -12 ||
                sh.slice_cb_qp_offset > 12 || sh.slice_cr_qp_offset < -12 ||
                sh.slice_cr_qp_offset > 12)
                return -1;
        }
        if (pps->pps_slice_act_qp_offsets_present_flag) {
            (void)stb_hevc_gb_se(gb);
            (void)stb_hevc_gb_se(gb);
            (void)stb_hevc_gb_se(gb);
            if (gb->error)
                return -1;
        }
        if (pps->chroma_qp_offset_list_enabled_flag)
            sh.cu_chroma_qp_offset_enabled_flag = (int)stb_av1_get_bit(gb);
        if (pps->deblocking_filter_control_present_flag) {
            int override_flag = 0;
            if (pps->deblocking_filter_override_enabled_flag)
                override_flag = (int)stb_av1_get_bit(gb);
            if (override_flag) {
                sh.disable_deblocking_filter_flag = (int)stb_av1_get_bit(gb);
                if (!sh.disable_deblocking_filter_flag) {
                    int beta_div2 = stb_hevc_gb_se(gb);
                    int tc_div2 = stb_hevc_gb_se(gb);
                    if (gb->error || beta_div2 < -6 || beta_div2 > 6 ||
                        tc_div2 < -6 || tc_div2 > 6)
                        return -1;
                    sh.beta_offset = beta_div2 * 2;
                    sh.tc_offset = tc_div2 * 2;
                }
            } else {
                sh.disable_deblocking_filter_flag = pps->disable_dbf;
                sh.beta_offset = pps->beta_offset;
                sh.tc_offset = pps->tc_offset;
            }
        } else {
            sh.disable_deblocking_filter_flag = 0;
            sh.beta_offset = 0;
            sh.tc_offset = 0;
        }
        if (pps->seq_loop_filter_across_slices_enabled_flag &&
            (sh.slice_sao_flag[0] || sh.slice_sao_flag[1] ||
             !sh.disable_deblocking_filter_flag))
            sh.slice_loop_filter_across_slices_enabled_flag =
                (int)stb_av1_get_bit(gb);
        else
            sh.slice_loop_filter_across_slices_enabled_flag =
                pps->seq_loop_filter_across_slices_enabled_flag;
    }

    if (pps->tiles_enabled_flag || pps->entropy_coding_sync_enabled_flag) {
        int n = stb_hevc_gb_ue(gb);
        sh.num_entry_point_offsets = n;
        if (gb->error || n < 0)
            return -1;
        if (n > 0) {
            int offset_len = stb_hevc_gb_ue(gb) + 1;
            if (gb->error || offset_len < 1 || offset_len > 32)
                return -1;
            sh.entry_point_offset =
                (unsigned *)stb_avif_malloc((size_t)n * sizeof(unsigned));
            if (!sh.entry_point_offset)
                return -1;
            for (i = 0; i < n; i++) {
                stbv_u32 v;
                if (offset_len == 32) {
                    v = stb_av1_get_bits(gb, 32);
                } else {
                    v = (stbv_u32)stb_av1_get_bits(gb, offset_len);
                }
                sh.entry_point_offset[i] = v + 1;
            }
        }
    }
    if (pps->slice_header_extension_present_flag) {
        int len = stb_hevc_gb_ue(gb);
        if (gb->error || len < 0)
            return -1;
        for (i = 0; i < len; i++)
            stb_av1_get_bits(gb, 8);
    }
    {
        int align_bit = (int)stb_av1_get_bit(gb);
        if (!align_bit)
            return -1;
    }
    sh.data_offset = (int)stb_hevc_gb_align_byte(gb);
    if (gb->error)
        return -1;
    sh.slice_qp = 26 + pps->pic_init_qp_minus26 + sh.slice_qp_delta;
    if (sh.slice_qp > 51 || sh.slice_qp < -sps->qp_bd_offset)
        return -1;
    if (d->sh.entry_point_offset)
        stb_avif_free_internal(d->sh.entry_point_offset);
    d->sh = sh;
    d->slice_initialized = 1;
    return 0;
}

/* ---- picture decoding ---- */

static void stb_hevc_set_ct_depth(struct stb_hevc_dec *d,
                                  int x0, int y0, int log2_cb_size,
                                  int ct_depth)
{
    const struct stb_hevc_sps *sps = d->sps;
    int length = (1 << log2_cb_size) >> sps->log2_min_cb_size;
    int x_cb = x0 >> sps->log2_min_cb_size;
    int y_cb = y0 >> sps->log2_min_cb_size;
    int y;
    for (y = 0; y < length; y++)
        memset(&d->tab_ct_depth[(y_cb + y) * sps->min_cb_width + x_cb],
               ct_depth, (size_t)length);
}

static void stb_hevc_set_deblocking_bypass(struct stb_hevc_dec *d,
                                           int x0, int y0, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    int cb_size = 1 << log2_cb_size;
    int x_end = x0 + cb_size < sps->width ? x0 + cb_size : sps->width;
    int y_end = y0 + cb_size < sps->height ? y0 + cb_size : sps->height;
    int i, j;
    for (j = y0 >> sps->log2_min_pu_size;
         j < (y_end >> sps->log2_min_pu_size); j++)
        for (i = x0 >> sps->log2_min_pu_size;
             i < (x_end >> sps->log2_min_pu_size); i++)
            d->is_pcm[i + j * sps->min_pu_width] = 2;
}

static int stb_hevc_get_qpy_pred(struct stb_hevc_dec *d,
                                 int xBase, int yBase, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int ctb_size_mask = (1 << sps->log2_ctb_size) - 1;
    int min_cu_qp_delta_size_mask =
        (1 << (sps->log2_ctb_size - pps->diff_cu_qp_delta_depth)) - 1;
    int xQgBase = xBase - (xBase & min_cu_qp_delta_size_mask);
    int yQgBase = yBase - (yBase & min_cu_qp_delta_size_mask);
    int x_cb = xQgBase >> sps->log2_min_cb_size;
    int y_cb = yQgBase >> sps->log2_min_cb_size;
    int availableA = (xBase & ctb_size_mask) && (xQgBase & ctb_size_mask);
    int availableB = (yBase & ctb_size_mask) && (yQgBase & ctb_size_mask);
    int qPy_pred, qPy_a, qPy_b;
    (void)log2_cb_size;
    if (d->first_qp_group || (!xQgBase && !yQgBase)) {
        d->first_qp_group = !d->tu_is_cu_qp_delta_coded;
        qPy_pred = d->sh.slice_qp;
    } else {
        qPy_pred = d->qPy_pred;
    }
    if (!availableA)
        qPy_a = qPy_pred;
    else
        qPy_a = d->qp_y_tab[(x_cb - 1) + y_cb * sps->min_cb_width];
    if (!availableB)
        qPy_b = qPy_pred;
    else
        qPy_b = d->qp_y_tab[x_cb + (y_cb - 1) * sps->min_cb_width];
    return (qPy_a + qPy_b + 1) >> 1;
}

static void stb_hevc_set_qpy(struct stb_hevc_dec *d,
                             int xBase, int yBase, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    int qp_y = stb_hevc_get_qpy_pred(d, xBase, yBase, log2_cb_size);
    if (d->tu_cu_qp_delta != 0) {
        int off = sps->qp_bd_offset;
        int modulo = 52 + off;
        int v = qp_y + d->tu_cu_qp_delta + 52 + 2 * off;
        v = v % modulo;
        if (v < 0)
            v += modulo;
        d->qp_y = (signed char)(v - off);
    } else {
        d->qp_y = (signed char)qp_y;
    }
}

static void stb_hevc_intra_prediction_unit_default_value(struct stb_hevc_dec *d,
                                                         int x0, int y0,
                                                         int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    int pb_size = 1 << log2_cb_size;
    int size_in_pus = pb_size >> sps->log2_min_pu_size;
    int min_pu_width = sps->min_pu_width;
    int x_pu = x0 >> sps->log2_min_pu_size;
    int y_pu = y0 >> sps->log2_min_pu_size;
    int j, k;
    if (size_in_pus == 0)
        size_in_pus = 1;
    for (j = 0; j < size_in_pus; j++) {
        for (k = 0; k < size_in_pus; k++) {
            int px = x_pu + k, py = y_pu + j;
            if (px < sps->min_pu_width && py < sps->min_pu_height)
                d->tab_ipm[py * min_pu_width + px] = STB_HEVC_PRED_DC;
        }
    }
}

static void stb_hevc_intra_prediction_unit(struct stb_hevc_dec *d,
                                           int x0, int y0, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    static const int intra_chroma_table[4] = { 0, 26, 10, 1 };
    static const stbv_u8 tab_mode_idx[35] = {
        0, 1, 2, 2, 2, 2, 3, 5, 7, 8, 10, 12, 13, 15, 17, 18, 19, 20,
        21, 22, 23, 23, 24, 24, 25, 25, 26, 27, 27, 28, 28, 29, 29, 30, 31
    };
    int prev_flag[4];
    int split = (d->cu_part_mode == STB_HEVC_PART_NxN) ? 1 : 0;
    int pb_size = (1 << log2_cb_size) >> split;
    int side = split + 1;
    int i, j;

    for (i = 0; i < side; i++) {
        for (j = 0; j < side; j++)
            prev_flag[2 * i + j] = stb_hevc_prev_intra_luma_pred_flag(d);
    }
    for (i = 0; i < side; i++) {
        for (j = 0; j < side; j++) {
            int mpm = 0, rem = 0;
            if (prev_flag[2 * i + j])
                mpm = stb_hevc_mpm_idx_decode(d);
            else
                rem = stb_hevc_rem_intra_luma_pred_mode(d);
            d->pu_intra_pred_mode[2 * i + j] =
                stb_hevc_luma_intra_pred_mode(d,
                    x0 + pb_size * j, y0 + pb_size * i, pb_size,
                    prev_flag[2 * i + j], mpm, rem);
        }
    }
    if (sps->chroma_format_idc == 3) {
        for (i = 0; i < side; i++) {
            for (j = 0; j < side; j++) {
                int chroma_mode = stb_hevc_intra_chroma_pred_mode_decode(d);
                int luma_mode = d->pu_intra_pred_mode[2 * i + j];
                d->pu_chroma_mode_c[2 * i + j] = chroma_mode;
                if (chroma_mode != 4) {
                    if (luma_mode == intra_chroma_table[chroma_mode])
                        d->pu_intra_pred_mode_c[2 * i + j] = 34;
                    else
                        d->pu_intra_pred_mode_c[2 * i + j] =
                            intra_chroma_table[chroma_mode];
                } else {
                    d->pu_intra_pred_mode_c[2 * i + j] = luma_mode;
                }
            }
        }
    } else if (sps->chroma_format_idc == 2) {
        int chroma_mode = stb_hevc_intra_chroma_pred_mode_decode(d);
        int mode_idx;
        d->pu_chroma_mode_c[0] = chroma_mode;
        if (chroma_mode != 4) {
            if (d->pu_intra_pred_mode[0] == intra_chroma_table[chroma_mode])
                mode_idx = 34;
            else
                mode_idx = intra_chroma_table[chroma_mode];
        } else {
            mode_idx = d->pu_intra_pred_mode[0];
        }
        d->pu_intra_pred_mode_c[0] = tab_mode_idx[mode_idx];
    } else if (sps->chroma_format_idc != 0) {
        int chroma_mode = stb_hevc_intra_chroma_pred_mode_decode(d);
        d->pu_chroma_mode_c[0] = chroma_mode;
        if (chroma_mode != 4) {
            if (d->pu_intra_pred_mode[0] == intra_chroma_table[chroma_mode])
                d->pu_intra_pred_mode_c[0] = 34;
            else
                d->pu_intra_pred_mode_c[0] = intra_chroma_table[chroma_mode];
        } else {
            d->pu_intra_pred_mode_c[0] = d->pu_intra_pred_mode[0];
        }
    }
}

static int stb_hevc_hls_transform_unit(struct stb_hevc_dec *d,
                                       int x0, int y0,
                                       int xBase, int yBase,
                                       int cb_xBase, int cb_yBase,
                                       int log2_cb_size, int log2_trafo_size,
                                       int blk_idx, int cbf_luma,
                                       int *cbf_cb, int *cbf_cr)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int log2_trafo_size_c = log2_trafo_size - sps->hshift[1];
    int i;
    (void)cb_xBase; (void)cb_yBase; (void)log2_cb_size;
    if (d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
        int trafo_size = 1 << log2_trafo_size;
        stb_hevc_set_neighbour_available(d, x0, y0, trafo_size, trafo_size);
        stb_hevc_intra_pred(d, x0, y0, log2_trafo_size, 0);
    }
    if (cbf_luma || cbf_cb[0] || cbf_cr[0] ||
        (sps->chroma_format_idc == 2 && (cbf_cb[1] || cbf_cr[1]))) {
        int scan_idx = STB_HEVC_SCAN_DIAG;
        int scan_idx_c = STB_HEVC_SCAN_DIAG;
        int cbf_chroma = cbf_cb[0] || cbf_cr[0] ||
                         (sps->chroma_format_idc == 2 &&
                          (cbf_cb[1] || cbf_cr[1]));
        if (pps->cu_qp_delta_enabled_flag && !d->tu_is_cu_qp_delta_coded) {
            d->tu_cu_qp_delta = stb_hevc_cu_qp_delta_abs(d);
            if (d->tu_cu_qp_delta != 0)
                if (stb_hevc_cu_qp_delta_sign_flag(d) == 1)
                    d->tu_cu_qp_delta = -d->tu_cu_qp_delta;
            d->tu_is_cu_qp_delta_coded = 1;
            if (d->tu_cu_qp_delta < -(26 + sps->qp_bd_offset / 2) ||
                d->tu_cu_qp_delta >  (25 + sps->qp_bd_offset / 2))
                return -1;
            stb_hevc_set_qpy(d, cb_xBase, cb_yBase, log2_cb_size);
        }
        if (d->sh.cu_chroma_qp_offset_enabled_flag && cbf_chroma &&
            !d->cu_transquant_bypass_flag &&
            !d->tu_is_cu_chroma_qp_offset_coded) {
            int flag = stb_hevc_cu_chroma_qp_offset_flag(d);
            if (flag) {
                int idx = 0;
                if (pps->chroma_qp_offset_list_len_minus1 > 0)
                    idx = stb_hevc_cu_chroma_qp_offset_idx(d,
                        pps->chroma_qp_offset_list_len_minus1);
                d->cu_qp_offset_cb = (signed char)pps->cb_qp_offset_list[idx];
                d->cu_qp_offset_cr = (signed char)pps->cr_qp_offset_list[idx];
            } else {
                d->cu_qp_offset_cb = 0;
                d->cu_qp_offset_cr = 0;
            }
            d->tu_is_cu_chroma_qp_offset_coded = 1;
        }
        if (d->cu_pred_mode == STB_HEVC_MODE_INTRA && log2_trafo_size < 4) {
            if (d->tu_intra_pred_mode >= 6 && d->tu_intra_pred_mode <= 14)
                scan_idx = STB_HEVC_SCAN_VERT;
            else if (d->tu_intra_pred_mode >= 22 && d->tu_intra_pred_mode <= 30)
                scan_idx = STB_HEVC_SCAN_HORIZ;
            if (d->tu_intra_pred_mode_c >= 6 && d->tu_intra_pred_mode_c <= 14)
                scan_idx_c = STB_HEVC_SCAN_VERT;
            else if (d->tu_intra_pred_mode_c >= 22 &&
                     d->tu_intra_pred_mode_c <= 30)
                scan_idx_c = STB_HEVC_SCAN_HORIZ;
        }
        d->tu_cross_pf = 0;
        if (cbf_luma)
            stb_hevc_residual_coding(d, x0, y0, log2_trafo_size, scan_idx, 0);
        if (sps->chroma_format_idc &&
            (log2_trafo_size > 2 || sps->chroma_format_idc == 3)) {
            int trafo_size_h = 1 << (log2_trafo_size_c + sps->hshift[1]);
            int trafo_size_v = 1 << (log2_trafo_size_c + sps->vshift[1]);
            for (i = 0; i < (sps->chroma_format_idc == 2 ? 2 : 1); i++) {
                if (d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
                    stb_hevc_set_neighbour_available(d, x0,
                        y0 + (i << log2_trafo_size_c),
                        trafo_size_h, trafo_size_v);
                    stb_hevc_intra_pred(d, x0, y0 + (i << log2_trafo_size_c),
                                        log2_trafo_size_c, 1);
                }
                if (cbf_cb[i])
                    stb_hevc_residual_coding(d, x0,
                        y0 + (i << log2_trafo_size_c),
                        log2_trafo_size_c, scan_idx_c, 1);
            }
            for (i = 0; i < (sps->chroma_format_idc == 2 ? 2 : 1); i++) {
                if (d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
                    stb_hevc_set_neighbour_available(d, x0,
                        y0 + (i << log2_trafo_size_c),
                        trafo_size_h, trafo_size_v);
                    stb_hevc_intra_pred(d, x0, y0 + (i << log2_trafo_size_c),
                                        log2_trafo_size_c, 2);
                }
                if (cbf_cr[i])
                    stb_hevc_residual_coding(d, x0,
                        y0 + (i << log2_trafo_size_c),
                        log2_trafo_size_c, scan_idx_c, 2);
            }
        } else if (sps->chroma_format_idc && blk_idx == 3) {
            int trafo_size_h = 1 << (log2_trafo_size + 1);
            int trafo_size_v = 1 << (log2_trafo_size + sps->vshift[1]);
            for (i = 0; i < (sps->chroma_format_idc == 2 ? 2 : 1); i++) {
                if (d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
                    stb_hevc_set_neighbour_available(d, xBase,
                        yBase + (i << log2_trafo_size),
                        trafo_size_h, trafo_size_v);
                    stb_hevc_intra_pred(d, xBase,
                        yBase + (i << log2_trafo_size), log2_trafo_size, 1);
                }
                if (cbf_cb[i])
                    stb_hevc_residual_coding(d, xBase,
                        yBase + (i << log2_trafo_size),
                        log2_trafo_size, scan_idx_c, 1);
            }
            for (i = 0; i < (sps->chroma_format_idc == 2 ? 2 : 1); i++) {
                if (d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
                    stb_hevc_set_neighbour_available(d, xBase,
                        yBase + (i << log2_trafo_size),
                        trafo_size_h, trafo_size_v);
                    stb_hevc_intra_pred(d, xBase,
                        yBase + (i << log2_trafo_size), log2_trafo_size, 2);
                }
                if (cbf_cr[i])
                    stb_hevc_residual_coding(d, xBase,
                        yBase + (i << log2_trafo_size),
                        log2_trafo_size, scan_idx_c, 2);
            }
        }
    } else if (sps->chroma_format_idc &&
               d->cu_pred_mode == STB_HEVC_MODE_INTRA) {
        /* chroma prediction when there is no residual */
        if (log2_trafo_size > 2 || sps->chroma_format_idc == 3) {
            int trafo_size_h = 1 << (log2_trafo_size_c + sps->hshift[1]);
            int trafo_size_v = 1 << (log2_trafo_size_c + sps->vshift[1]);
            stb_hevc_set_neighbour_available(d, x0, y0,
                                             trafo_size_h, trafo_size_v);
            stb_hevc_intra_pred(d, x0, y0, log2_trafo_size_c, 1);
            stb_hevc_intra_pred(d, x0, y0, log2_trafo_size_c, 2);
            if (sps->chroma_format_idc == 2) {
                stb_hevc_set_neighbour_available(d, x0,
                    y0 + (1 << log2_trafo_size_c),
                    trafo_size_h, trafo_size_v);
                stb_hevc_intra_pred(d, x0, y0 + (1 << log2_trafo_size_c),
                                    log2_trafo_size_c, 1);
                stb_hevc_intra_pred(d, x0, y0 + (1 << log2_trafo_size_c),
                                    log2_trafo_size_c, 2);
            }
        } else if (blk_idx == 3) {
            int trafo_size_h = 1 << (log2_trafo_size + 1);
            int trafo_size_v = 1 << (log2_trafo_size + sps->vshift[1]);
            stb_hevc_set_neighbour_available(d, xBase, yBase,
                                             trafo_size_h, trafo_size_v);
            stb_hevc_intra_pred(d, xBase, yBase, log2_trafo_size, 1);
            stb_hevc_intra_pred(d, xBase, yBase, log2_trafo_size, 2);
            if (sps->chroma_format_idc == 2) {
                stb_hevc_set_neighbour_available(d, xBase,
                    yBase + (1 << log2_trafo_size),
                    trafo_size_h, trafo_size_v);
                stb_hevc_intra_pred(d, xBase, yBase + (1 << log2_trafo_size),
                                    log2_trafo_size, 1);
                stb_hevc_intra_pred(d, xBase, yBase + (1 << log2_trafo_size),
                                    log2_trafo_size, 2);
            }
        }

    }
    return 0;
}

static int stb_hevc_hls_transform_tree(struct stb_hevc_dec *d,
                                       int x0, int y0,
                                       int xBase, int yBase,
                                       int cb_xBase, int cb_yBase,
                                       int log2_cb_size, int log2_trafo_size,
                                       int trafo_depth, int blk_idx,
                                       const int *base_cbf_cb,
                                       const int *base_cbf_cr)
{
    const struct stb_hevc_sps *sps = d->sps;
    int cbf_cb[2], cbf_cr[2];
    int split_transform_flag;
    const struct stb_hevc_pps *pps = d->pps;

    cbf_cb[0] = base_cbf_cb[0];
    cbf_cb[1] = base_cbf_cb[1];
    cbf_cr[0] = base_cbf_cr[0];
    cbf_cr[1] = base_cbf_cr[1];

    if (d->cu_intra_split_flag) {
        if (trafo_depth == 1) {
            d->tu_intra_pred_mode = d->pu_intra_pred_mode[blk_idx];
            if (sps->chroma_format_idc == 3) {
                d->tu_intra_pred_mode_c = d->pu_intra_pred_mode_c[blk_idx];
                d->tu_chroma_mode_c = d->pu_chroma_mode_c[blk_idx];
            } else {
                d->tu_intra_pred_mode_c = d->pu_intra_pred_mode_c[0];
                d->tu_chroma_mode_c = d->pu_chroma_mode_c[0];
            }
        }
    } else {
        d->tu_intra_pred_mode = d->pu_intra_pred_mode[0];
        d->tu_intra_pred_mode_c = d->pu_intra_pred_mode_c[0];
        d->tu_chroma_mode_c = d->pu_chroma_mode_c[0];
    }

    if (log2_trafo_size <= sps->log2_max_trafo_size &&
        log2_trafo_size > sps->log2_min_tb_size &&
        trafo_depth < d->cu_max_trafo_depth &&
        !(d->cu_intra_split_flag && trafo_depth == 0)) {
        split_transform_flag = stb_hevc_split_transform_flag_decode(d, log2_trafo_size);
    } else {
        split_transform_flag = (log2_trafo_size > sps->log2_max_trafo_size) ||
                               (d->cu_intra_split_flag && trafo_depth == 0);
    }

    if (sps->chroma_format_idc &&
        (log2_trafo_size > 2 || sps->chroma_format_idc == 3)) {
        if (trafo_depth == 0 || cbf_cb[0]) {
            cbf_cb[0] = stb_hevc_cbf_cb_cr_decode(d, trafo_depth);
            if (sps->chroma_format_idc == 2 &&
                (!split_transform_flag || log2_trafo_size == 3))
                cbf_cb[1] = stb_hevc_cbf_cb_cr_decode(d, trafo_depth);
        }
        if (trafo_depth == 0 || cbf_cr[0]) {
            cbf_cr[0] = stb_hevc_cbf_cb_cr_decode(d, trafo_depth);
            if (sps->chroma_format_idc == 2 &&
                (!split_transform_flag || log2_trafo_size == 3))
                cbf_cr[1] = stb_hevc_cbf_cb_cr_decode(d, trafo_depth);
        }
    }

    if (split_transform_flag) {
        int trafo_size_split = 1 << (log2_trafo_size - 1);
        int x1 = x0 + trafo_size_split;
        int y1 = y0 + trafo_size_split;
        if (stb_hevc_hls_transform_tree(d, x0, y0, x0, y0, cb_xBase, cb_yBase,
                                        log2_cb_size, log2_trafo_size - 1,
                                        trafo_depth + 1, 0, cbf_cb, cbf_cr) < 0)
            return -1;
        if (stb_hevc_hls_transform_tree(d, x1, y0, x0, y0, cb_xBase, cb_yBase,
                                        log2_cb_size, log2_trafo_size - 1,
                                        trafo_depth + 1, 1, cbf_cb, cbf_cr) < 0)
            return -1;
        if (stb_hevc_hls_transform_tree(d, x0, y1, x0, y0, cb_xBase, cb_yBase,
                                        log2_cb_size, log2_trafo_size - 1,
                                        trafo_depth + 1, 2, cbf_cb, cbf_cr) < 0)
            return -1;
        if (stb_hevc_hls_transform_tree(d, x1, y1, x0, y0, cb_xBase, cb_yBase,
                                        log2_cb_size, log2_trafo_size - 1,
                                        trafo_depth + 1, 3, cbf_cb, cbf_cr) < 0)
            return -1;
    } else {
        int cbf_luma = 1;
        if (d->cu_pred_mode == STB_HEVC_MODE_INTRA || trafo_depth != 0 ||
            cbf_cb[0] || cbf_cr[0] ||
            (sps->chroma_format_idc == 2 && (cbf_cb[1] || cbf_cr[1])))
            cbf_luma = stb_hevc_cbf_luma_decode(d, trafo_depth);
        if (stb_hevc_hls_transform_unit(d, x0, y0, xBase, yBase,
                                        cb_xBase, cb_yBase, log2_cb_size,
                                        log2_trafo_size, blk_idx, cbf_luma,
                                        cbf_cb, cbf_cr) < 0)
            return -1;
        if (!d->sh.disable_deblocking_filter_flag) {
            stb_hevc_deblocking_boundary_strengths(d, x0, y0, log2_trafo_size);
            if (pps->transquant_bypass_enable_flag &&
                d->cu_transquant_bypass_flag)
                stb_hevc_set_deblocking_bypass(d, x0, y0, log2_trafo_size);
        }
    }
    return 0;
}

static int stb_hevc_cabac_skip_bytes(struct stb_hevc_dec *d, int n,
                                     const stbv_u8 **out_ptr)
{
    const stbv_u8 *ptr = d->cabac.bytestream;
    if (d->cabac.low & 1)
        ptr--;
    if (d->cabac.low & 0x1FF)
        ptr--;
    if (ptr < d->cabac.bytestream_start || ptr > d->cabac.bytestream_end)
        return -1;
    if ((size_t)(d->cabac.bytestream_end - ptr) < (size_t)n)
        return -1;
    *out_ptr = ptr;
    /* Re-init the CABAC engine after the raw PCM bytes.  The input buffer
       has zero padding, so this is safe even when few bytes remain. */
    stb_hevc_cabac_init(&d->cabac, ptr + n,
                        (size_t)(d->cabac.bytestream_end - (ptr + n)));
    return 0;
}

static int stb_hevc_hls_pcm_sample(struct stb_hevc_dec *d,
                                   int x0, int y0, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    int cb_size = 1 << log2_cb_size;
    int length, nbytes;
    const stbv_u8 *pcm_ptr = 0;
    struct stb_av1_getbits gb;
    int plane;

    length = cb_size * cb_size * sps->pcm_bit_depth;
    if (sps->chroma_format_idc) {
        int cw = cb_size >> sps->hshift[1];
        int ch = cb_size >> sps->vshift[1];
        length += (cw * ch + cw * ch) * sps->pcm_bit_depth_chroma;
    }
    nbytes = (length + 7) >> 3;
    if (stb_hevc_cabac_skip_bytes(d, nbytes, &pcm_ptr) < 0)
        return -1;
    stb_av1_getbits_init(&gb, pcm_ptr, (size_t)nbytes);
    for (plane = 0; plane < (sps->chroma_format_idc ? 3 : 1); plane++) {
        int w, h, bd;
        int xs = (plane == 0) ? x0 : (x0 >> sps->hshift[plane]);
        int ys = (plane == 0) ? y0 : (y0 >> sps->vshift[plane]);
        int stride = d->stride[plane];
        stbv_u16 *dst = d->plane[plane] + ys * stride + xs;
        int yy, xx;
        if (plane == 0) {
            w = cb_size; h = cb_size; bd = sps->pcm_bit_depth;
        } else {
            w = cb_size >> sps->hshift[plane];
            h = cb_size >> sps->vshift[plane];
            bd = sps->pcm_bit_depth_chroma;
        }
        for (yy = 0; yy < h; yy++) {
            for (xx = 0; xx < w; xx++) {
                unsigned v = stb_av1_get_bits(&gb, bd);
                dst[yy * stride + xx] =
                    (stbv_u16)(v << (sps->bit_depth - bd));
            }
        }
    }
    return 0;
}

static int stb_hevc_hls_coding_unit(struct stb_hevc_dec *d,
                                    int x0, int y0, int log2_cb_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int cb_size = 1 << log2_cb_size;
    int log2_min_cb_size = sps->log2_min_cb_size;
    int length = cb_size >> log2_min_cb_size;
    int min_cb_width = sps->min_cb_width;
    int x_cb = x0 >> log2_min_cb_size;
    int y_cb = y0 >> log2_min_cb_size;
    int qp_block_mask = (1 << (sps->log2_ctb_size - pps->diff_cu_qp_delta_depth)) - 1;
    int x, y, i;
    int pcm_flag = 0;

    d->cu_x = x0;
    d->cu_y = y0;
    d->cu_pred_mode = STB_HEVC_MODE_INTRA;
    d->cu_part_mode = STB_HEVC_PART_2Nx2N;
    d->cu_intra_split_flag = 0;
    for (i = 0; i < 4; i++)
        d->pu_intra_pred_mode[i] = STB_HEVC_PRED_DC;

    if (pps->transquant_bypass_enable_flag) {
        d->cu_transquant_bypass_flag = stb_hevc_cu_transquant_bypass_flag(d);
        if (d->cu_transquant_bypass_flag)
            stb_hevc_set_deblocking_bypass(d, x0, y0, log2_cb_size);
    } else {
        d->cu_transquant_bypass_flag = 0;
    }

    if (d->cu_pred_mode != STB_HEVC_MODE_INTRA ||
        log2_cb_size == sps->log2_min_cb_size) {
        d->cu_part_mode = stb_hevc_part_mode_decode(d, log2_cb_size);
        d->cu_intra_split_flag = (d->cu_part_mode == STB_HEVC_PART_NxN);
    }

    if (d->cu_part_mode == STB_HEVC_PART_2Nx2N && sps->pcm_enabled &&
        log2_cb_size >= sps->pcm_log2_min &&
        log2_cb_size <= sps->pcm_log2_max)
        pcm_flag = stb_hevc_pcm_flag(d);

    if (pcm_flag) {
        stb_hevc_intra_prediction_unit_default_value(d, x0, y0, log2_cb_size);
        if (stb_hevc_hls_pcm_sample(d, x0, y0, log2_cb_size) < 0)
            return -1;
        if (sps->pcm_loop_filter_disabled)
            stb_hevc_set_deblocking_bypass(d, x0, y0, log2_cb_size);
    } else {
        stb_hevc_intra_prediction_unit(d, x0, y0, log2_cb_size);
    }

    if (!pcm_flag) {
        const int cbf[2] = { 0, 0 };
        d->cu_max_trafo_depth = sps->max_transform_hierarchy_depth_intra +
                                d->cu_intra_split_flag;
        if (stb_hevc_hls_transform_tree(d, x0, y0, x0, y0, x0, y0,
                                        log2_cb_size, log2_cb_size, 0, 0,
                                        cbf, cbf) < 0)
            return -1;
    }

    if (pps->cu_qp_delta_enabled_flag && d->tu_is_cu_qp_delta_coded == 0)
        stb_hevc_set_qpy(d, x0, y0, log2_cb_size);

    x = y_cb * min_cb_width + x_cb;
    for (y = 0; y < length; y++) {
        memset(&d->qp_y_tab[x], d->qp_y, (size_t)length);
        x += min_cb_width;
    }
    if (((x0 + cb_size) & qp_block_mask) == 0 &&
        ((y0 + cb_size) & qp_block_mask) == 0)
        d->qPy_pred = d->qp_y;
    stb_hevc_set_ct_depth(d, x0, y0, log2_cb_size, d->ct_depth);
    return 0;
}

static int stb_hevc_hls_coding_quadtree(struct stb_hevc_dec *d,
                                        int x0, int y0,
                                        int log2_cb_size, int cb_depth)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int cb_size = 1 << log2_cb_size;
    int split_cu;
    int ret;
    d->ct_depth = cb_depth;

    if (x0 + cb_size <= sps->width && y0 + cb_size <= sps->height &&
        log2_cb_size > sps->log2_min_cb_size)
        split_cu = stb_hevc_split_coding_unit_flag(d, x0, y0, cb_depth);
    else
        split_cu = (log2_cb_size > sps->log2_min_cb_size);

    if (pps->cu_qp_delta_enabled_flag &&
        log2_cb_size >= sps->log2_ctb_size - pps->diff_cu_qp_delta_depth) {
        d->tu_is_cu_qp_delta_coded = 0;
        d->tu_cu_qp_delta = 0;
    }
    if (d->sh.cu_chroma_qp_offset_enabled_flag &&
        log2_cb_size >= sps->log2_ctb_size - pps->diff_cu_chroma_qp_offset_depth)
        d->tu_is_cu_chroma_qp_offset_coded = 0;

    if (split_cu) {
        int qp_block_mask = (1 << (sps->log2_ctb_size - pps->diff_cu_qp_delta_depth)) - 1;
        int cb_size_split = cb_size >> 1;
        int x1 = x0 + cb_size_split;
        int y1 = y0 + cb_size_split;
        int more_data = 0;
        more_data = stb_hevc_hls_coding_quadtree(d, x0, y0,
                                                 log2_cb_size - 1, cb_depth + 1);
        if (more_data < 0) return more_data;
        if (more_data && x1 < sps->width) {
            more_data = stb_hevc_hls_coding_quadtree(d, x1, y0,
                                                     log2_cb_size - 1, cb_depth + 1);
            if (more_data < 0) return more_data;
        }
        if (more_data && y1 < sps->height) {
            more_data = stb_hevc_hls_coding_quadtree(d, x0, y1,
                                                     log2_cb_size - 1, cb_depth + 1);
            if (more_data < 0) return more_data;
        }
        if (more_data && x1 < sps->width && y1 < sps->height) {
            more_data = stb_hevc_hls_coding_quadtree(d, x1, y1,
                                                     log2_cb_size - 1, cb_depth + 1);
            if (more_data < 0) return more_data;
        }
        if (((x0 + cb_size) & qp_block_mask) == 0 &&
            ((y0 + cb_size) & qp_block_mask) == 0)
            d->qPy_pred = d->qp_y;
        if (more_data)
            return ((x1 + cb_size_split) < sps->width ||
                    (y1 + cb_size_split) < sps->height);
        return 0;
    } else {
        ret = stb_hevc_hls_coding_unit(d, x0, y0, log2_cb_size);
        if (ret < 0)
            return ret;
        if ((!((x0 + cb_size) % (1 << sps->log2_ctb_size)) ||
             (x0 + cb_size >= sps->width)) &&
            (!((y0 + cb_size) % (1 << sps->log2_ctb_size)) ||
             (y0 + cb_size >= sps->height))) {
            int end_of_slice_flag = stb_hevc_end_of_slice_flag(d);
            return !end_of_slice_flag;
        }
        return 1;
    }
}

static void stb_hevc_decode_neighbour(struct stb_hevc_dec *d,
                                      int x_ctb, int y_ctb,
                                      int ctb_addr_rs, int ctb_addr_ts)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int ctb_size = 1 << sps->log2_ctb_size;
    int ctb_addr_in_slice = ctb_addr_rs - d->sh.slice_addr;

    d->tab_slice_address[ctb_addr_rs] = d->sh.slice_addr;
    if (pps->entropy_coding_sync_enabled_flag) {
        if (x_ctb == 0 && (y_ctb & (ctb_size - 1)) == 0)
            d->first_qp_group = 1;
        d->end_of_tiles_x = sps->width;
    } else if (pps->tiles_enabled_flag) {
        if (ctb_addr_ts &&
            pps->tile_id[ctb_addr_ts] != pps->tile_id[ctb_addr_ts - 1]) {
            int idxX = pps->col_idxX[x_ctb >> sps->log2_ctb_size];
            d->end_of_tiles_x = x_ctb + (pps->column_width[idxX] << sps->log2_ctb_size);
            d->first_qp_group = 1;
        }
    } else {
        d->end_of_tiles_x = sps->width;
    }
    d->end_of_tiles_y = y_ctb + ctb_size;
    if (d->end_of_tiles_y > sps->height)
        d->end_of_tiles_y = sps->height;
    d->boundary_flags = 0;
    if (pps->tiles_enabled_flag) {
        if (x_ctb > 0 &&
            pps->tile_id[ctb_addr_ts] !=
            pps->tile_id[pps->ctb_addr_rs_to_ts[ctb_addr_rs - 1]])
            d->boundary_flags |= STB_HEVC_BOUNDARY_LEFT_TILE;
        if (x_ctb > 0 &&
            d->tab_slice_address[ctb_addr_rs] !=
            d->tab_slice_address[ctb_addr_rs - 1])
            d->boundary_flags |= STB_HEVC_BOUNDARY_LEFT_SLICE;
        if (y_ctb > 0 &&
            pps->tile_id[ctb_addr_ts] !=
            pps->tile_id[pps->ctb_addr_rs_to_ts[ctb_addr_rs - sps->ctb_width]])
            d->boundary_flags |= STB_HEVC_BOUNDARY_UPPER_TILE;
        if (y_ctb > 0 &&
            d->tab_slice_address[ctb_addr_rs] !=
            d->tab_slice_address[ctb_addr_rs - sps->ctb_width])
            d->boundary_flags |= STB_HEVC_BOUNDARY_UPPER_SLICE;
    } else {
        if (ctb_addr_in_slice <= 0)
            d->boundary_flags |= STB_HEVC_BOUNDARY_LEFT_SLICE;
        if (ctb_addr_in_slice < sps->ctb_width)
            d->boundary_flags |= STB_HEVC_BOUNDARY_UPPER_SLICE;
    }
    d->ctb_left_flag = (x_ctb > 0) && (ctb_addr_in_slice > 0) &&
                       !(d->boundary_flags & STB_HEVC_BOUNDARY_LEFT_TILE);
    d->ctb_up_flag = (y_ctb > 0) &&
                     (ctb_addr_in_slice >= sps->ctb_width) &&
                     !(d->boundary_flags & STB_HEVC_BOUNDARY_UPPER_TILE);
    d->ctb_up_right_flag = (y_ctb > 0) &&
                           (ctb_addr_in_slice + 1 >= sps->ctb_width) &&
                           (pps->tile_id[ctb_addr_ts] ==
                            pps->tile_id[pps->ctb_addr_rs_to_ts[
                                ctb_addr_rs + 1 - sps->ctb_width]]);
    d->ctb_up_left_flag = (x_ctb > 0) && (y_ctb > 0) &&
                          (ctb_addr_in_slice - 1 >= sps->ctb_width) &&
                          (pps->tile_id[ctb_addr_ts] ==
                           pps->tile_id[pps->ctb_addr_rs_to_ts[
                               ctb_addr_rs - 1 - sps->ctb_width]]);
}

static int stb_hevc_decode_ctb(struct stb_hevc_dec *d,
                               int ctb_addr_rs, int ctb_addr_ts)
{
    const struct stb_hevc_sps *sps = d->sps;
    int x_ctb = (ctb_addr_rs % sps->ctb_width) << sps->log2_ctb_size;
    int y_ctb = (ctb_addr_rs / sps->ctb_width) << sps->log2_ctb_size;
    int ret;
    stb_hevc_decode_neighbour(d, x_ctb, y_ctb, ctb_addr_rs, ctb_addr_ts);
    stb_hevc_parse_sao_params(d, x_ctb >> sps->log2_ctb_size,
                              y_ctb >> sps->log2_ctb_size);
    d->deblock_beta[ctb_addr_rs] = d->sh.beta_offset;
    d->deblock_tc[ctb_addr_rs] = d->sh.tc_offset;
    d->filter_slice_edges[ctb_addr_rs] =
        (stbv_u8)(d->sh.slice_loop_filter_across_slices_enabled_flag ? 1 : 0);
    ret = stb_hevc_hls_coding_quadtree(d, x_ctb, y_ctb, sps->log2_ctb_size, 0);
    if (ret < 0) {
        d->tab_slice_address[ctb_addr_rs] = -1;
        return ret;
    }
    return ret;
}

static int stb_hevc_cabac_reinit(struct stb_hevc_dec *d)
{
    const stbv_u8 *ptr = d->cabac.bytestream;
    if (d->cabac.low & 1)
        ptr--;
    if (d->cabac.low & 0x1FF)
        ptr--;
    if (ptr < d->cabac.bytestream_start || ptr > d->cabac.bytestream_end)
        return -1;
    return stb_hevc_cabac_init(&d->cabac, ptr,
                               (size_t)(d->cabac.bytestream_end - ptr));
}

static int stb_hevc_decode_slice_data(struct stb_hevc_dec *d,
                                      const stbv_u8 *data, size_t size)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int ctb_addr_ts;
    int more_data = 1;
    int ret;
    int first_ts;

    if (!pps->mapping_ready)
        return -1;
    d->first_qp_group = 1;
    d->qPy_pred = d->sh.slice_qp;
    d->qp_y = (signed char)d->sh.slice_qp;
    d->cu_qp_offset_cb = 0;
    d->cu_qp_offset_cr = 0;
    if (pps->tiles_enabled_flag && pps->num_tile_columns > 0)
        d->end_of_tiles_x = pps->column_width[0] << sps->log2_ctb_size;
    else
        d->end_of_tiles_x = sps->width;

    first_ts = pps->ctb_addr_rs_to_ts[d->sh.slice_segment_addr];
    ctb_addr_ts = first_ts;
    while (more_data && ctb_addr_ts < sps->ctb_size) {
        int ctb_addr_rs = pps->ctb_addr_ts_to_rs[ctb_addr_ts];
        if (ctb_addr_ts == first_ts) {
            if (stb_hevc_cabac_init(&d->cabac, data, size) < 0)
                return -1;
            stb_hevc_cabac_init_states(&d->cstate, d->sh.slice_qp);
            if (!d->sh.first_slice_in_pic_flag &&
                pps->entropy_coding_sync_enabled_flag) {
                if (ctb_addr_ts % sps->ctb_width == 0) {
                    if (sps->ctb_width == 1)
                        stb_hevc_cabac_init_states(&d->cstate, d->sh.slice_qp);
                }
            }
        } else {
            if (pps->tiles_enabled_flag &&
                pps->tile_id[ctb_addr_ts] != pps->tile_id[ctb_addr_ts - 1]) {
                if (stb_hevc_cabac_reinit(d) < 0)
                    return -1;
                stb_hevc_cabac_init_states(&d->cstate, d->sh.slice_qp);
            }
            if (pps->entropy_coding_sync_enabled_flag &&
                ctb_addr_ts % sps->ctb_width == 0) {
                stb_hevc_cabac_terminate(&d->cabac);
                if (stb_hevc_cabac_reinit(d) < 0)
                    return -1;
                if (sps->ctb_width == 1) {
                    stb_hevc_cabac_init_states(&d->cstate, d->sh.slice_qp);
                } else {
                    memcpy(d->cstate.state, d->common_cstate.state, 199);
                    if (sps->persistent_rice_adaptation_enabled)
                        memcpy(d->cstate.stat_coeff,
                               d->common_cstate.stat_coeff, 4);
                }
            }
        }
        ret = stb_hevc_decode_ctb(d, ctb_addr_rs, ctb_addr_ts);
        if (ret < 0)
            return ret;
        more_data = ret;
        if (pps->entropy_coding_sync_enabled_flag) {
            int next_ts = ctb_addr_ts + 1;
            if (next_ts % sps->ctb_width == 2 ||
                (sps->ctb_width == 2 &&
                 next_ts % sps->ctb_width == 0)) {
                memcpy(d->common_cstate.state, d->cstate.state, 199);
                if (sps->persistent_rice_adaptation_enabled)
                    memcpy(d->common_cstate.stat_coeff,
                           d->cstate.stat_coeff, 4);
            }
        }
        ctb_addr_ts++;
    }
    return 0;
}

static int stb_hevc_finish_picture(struct stb_hevc_dec *d)
{
    const struct stb_hevc_sps *sps = d->sps;
    int ctb;
    int c, y;
    int c_count = sps->chroma_format_idc ? 3 : 1;
    if (!d->picture_first_slice_seen)
        return -1;

    /* Deblock all CTBs in raster order. */
#ifndef STB_HEVC_NO_DEBLOCK
    for (ctb = 0; ctb < sps->ctb_size; ctb++) {
        int x = (ctb % sps->ctb_width) << sps->log2_ctb_size;
        int y2 = (ctb / sps->ctb_width) << sps->log2_ctb_size;
        stb_hevc_deblocking_filter_ctb(d, x, y2);
    }
#endif
#ifndef STB_HEVC_NO_SAO
    if (sps->sao_enabled) {
        for (c = 0; c < c_count; c++) {
            int bytes = d->stride[c] * d->plane_h[c];
            memcpy(d->sao_src[c], d->plane[c], (size_t)bytes * sizeof(stbv_u16));
        }
        for (ctb = 0; ctb < sps->ctb_size; ctb++) {
            int x = ctb % sps->ctb_width;
            int y2 = ctb / sps->ctb_width;
            stb_hevc_sao_filter_ctb(d, x, y2);
        }
    }
#endif
    (void)y;
    return 0;
}

/* ---- NAL feeding / unescape ---- */

static int stb_hevc_unescape_nal(const stbv_u8 *src, size_t size,
                                 stbv_u8 *dst, size_t *dst_size)
{
    size_t i, o = 0;
    int zeros = 0;
    memset(dst, 0, size + 64);
    for (i = 0; i < size; i++) {
        stbv_u8 b = src[i];
        if (zeros >= 2 && b == 3) {
            zeros = 0;
            continue;
        }
        dst[o++] = b;
        if (b == 0)
            zeros++;
        else
            zeros = 0;
    }
    *dst_size = o;
    return 0;
}

static int stb_hevc_parse_nal(struct stb_hevc_dec *d,
                              const stbv_u8 *raw, size_t raw_size);

static int stb_hevc_feed_nal_unescaped(struct stb_hevc_dec *d,
                                       const stbv_u8 *buf, size_t size)
{
    struct stb_av1_getbits gb;
    int first16;
    int nal_type, layer, tid_plus1;
    stb_av1_getbits_init(&gb, buf, size);
    if (size < 2)
        return -1;
    first16 = (int)stb_av1_get_bits(&gb, 16);
    if (first16 & 0x8000)
        return -1;
    nal_type = (first16 >> 9) & 0x3f;
    layer = ((first16 >> 8) & 1) << 5 | ((first16 >> 3) & 0x1f);
    tid_plus1 = first16 & 7;
    if (!tid_plus1)
        return -1;
    d->nal_unit_type = nal_type;
    d->nuh_layer_id = layer;
    d->temporal_id = tid_plus1 - 1;

    if (nal_type == 32 || nal_type == 39 || nal_type == 40) {
        return 0; /* VPS / SEI ignored */
    } else if (nal_type == 33) {
        struct stb_hevc_sps *sps =
            (struct stb_hevc_sps *)stb_avif_malloc(sizeof(*sps));
        if (!sps) return -1;
        memset(sps, 0, sizeof(*sps));
        if (stb_hevc_parse_sps(sps, &gb) < 0 || gb.error) {
            stb_avif_free_internal(sps);
            return -1;
        }
        if (d->sps_list[sps->id])
            stb_avif_free_internal(d->sps_list[sps->id]);
        d->sps_list[sps->id] = sps;
        return 0;
    } else if (nal_type == 34) {
        int pps_id;
        struct stb_hevc_pps *pps;
        struct stb_av1_getbits peek;
        stb_av1_getbits_init(&peek, buf, size);
        stb_av1_get_bits(&peek, 16);
        pps_id = stb_hevc_gb_ue(&peek);
        if (peek.error || pps_id < 0 || pps_id >= 64)
            return -1;
        {
            struct stb_av1_getbits pps_gb;
            int sps_id;
            stb_av1_getbits_init(&pps_gb, buf, size);
            stb_av1_get_bits(&pps_gb, 16);
            (void)stb_hevc_gb_ue(&pps_gb);
            sps_id = stb_hevc_gb_ue(&pps_gb);
            if (pps_gb.error || sps_id < 0 || sps_id >= 16 ||
                !d->sps_list[sps_id])
                return -1;
            pps = (struct stb_hevc_pps *)stb_avif_malloc(sizeof(*pps));
            if (!pps) return -1;
            memset(pps, 0, sizeof(*pps));
            if (stb_hevc_parse_pps(pps, &gb, d->sps_list[sps_id]) < 0 ||
                gb.error) {
                int k;
                if (pps->ctb_addr_rs_to_ts) stb_avif_free_internal(pps->ctb_addr_rs_to_ts);
                if (pps->ctb_addr_ts_to_rs) stb_avif_free_internal(pps->ctb_addr_ts_to_rs);
                if (pps->tile_id) stb_avif_free_internal(pps->tile_id);
                if (pps->col_idxX) stb_avif_free_internal(pps->col_idxX);
                stb_avif_free_internal(pps);
                (void)k;
                return -1;
            }
            if (d->pps_list[pps_id])
                stb_hevc_free_pps(d->pps_list[pps_id]);
            d->pps_list[pps_id] = pps;
            return 0;
        }
    } else if (nal_type == 19 || nal_type == 20) {
        if (stb_hevc_parse_slice_header(d, &gb, nal_type) < 0)
            return -1;
        if (d->sh.first_slice_in_pic_flag) {
            if (!d->sps || !d->pps)
                return -1;
            if (stb_hevc_alloc_picture(d, d->sps, d->pps) < 0)
                return -1;
            d->picture_first_slice_seen = 1;
        } else if (!d->picture_first_slice_seen) {
            return -1;
        }
        if ((size_t)d->sh.data_offset >= size)
            return -1;
        if (stb_hevc_decode_slice_data(d, buf + d->sh.data_offset,
                                       size - (size_t)d->sh.data_offset) < 0)
            return -1;
        return 0;
    }
    return 0;
}

static int stb_hevc_parse_nal(struct stb_hevc_dec *d,
                              const stbv_u8 *raw, size_t raw_size)
{
    stbv_u8 *buf;
    size_t unescaped = 0;
    int ret;
    buf = (stbv_u8 *)stb_avif_malloc(raw_size + 64);
    if (!buf)
        return -1;
    stb_hevc_unescape_nal(raw, raw_size, buf, &unescaped);
    ret = stb_hevc_feed_nal_unescaped(d, buf, unescaped);
    stb_avif_free_internal(buf);
    return ret;
}

static int stb_hevc_decode_hevc(const stbv_u8 *hvcc, size_t hvcc_size,
                                const stbv_u8 *data, size_t data_size,
                                struct stb_hevc_dec *d)
{
    int length_size = 4;
    int num_arrays = 0;
    size_t p;
    int ai;
    memset(d, 0, sizeof(*d));
    d->slice_initialized = 0;

    if (hvcc && hvcc_size >= 23) {
        int r;
        length_size = (hvcc[21] & 3) + 1;
        num_arrays = hvcc[22];
        p = 23;
        for (ai = 0; ai < num_arrays; ai++) {
            int nals, ni;
            if (p + 3 > hvcc_size)
                goto bad;
            /* array_completeness + reserved + NAL_unit_type */
            nals = (hvcc[p + 1] << 8) | hvcc[p + 2];
            p += 3;
            for (ni = 0; ni < nals; ni++) {
                int len;
                if (p + 2 > hvcc_size)
                    goto bad;
                len = (hvcc[p] << 8) | hvcc[p + 1];
                p += 2;
                if ((size_t)len > hvcc_size - p)
                    goto bad;
                r = stb_hevc_parse_nal(d, hvcc + p, (size_t)len);
                if (r < 0)
                    goto bad;
                p += (size_t)len;
            }
        }
    }
    if (data && data_size) {
        p = 0;
        while (p + (size_t)length_size <= data_size) {
            stbv_u32 len = 0;
            int i;
            for (i = 0; i < length_size; i++)
                len = (len << 8) | data[p + (size_t)i];
            p += (size_t)length_size;
            if (len == 0) {
                /* trailing padding / zero-length NAL */
                continue;
            }
            if ((size_t)len > data_size - p)
                goto bad;
            if (stb_hevc_parse_nal(d, data + p, (size_t)len) < 0)
                goto bad;
            p += (size_t)len;
        }
    }
    if (!d->picture_first_slice_seen)
        goto bad;
    if (stb_hevc_finish_picture(d) < 0)
        goto bad;
    return 0;
bad:
    stb_hevc_dec_free(d);
    return -1;
}

#endif /* STB_HEVC_DECODE_H */
