/*
 * stb_hevc_pred.h - HEVC intra prediction.
 */
#ifndef STB_HEVC_PRED_H
#define STB_HEVC_PRED_H

#include "stb_hevc_internal.h"

static int stb_hevc_abs_int(int v)
{
    return v < 0 ? -v : v;
}

static int stb_hevc_min_int(int a, int b)
{
    return a < b ? a : b;
}

#define STB_HEVC_MIN_TB_ADDR_ZS(d, x, y) \
    ((d)->min_tb_addr_zs[(y) * (d)->min_tb_zs_stride + (x)])

static void stb_hevc_set_neighbour_available(struct stb_hevc_dec *d,
                                             int x0, int y0,
                                             int npbw, int npbh)
{
    const struct stb_hevc_sps *sps = d->sps;
    int log2_ctb = sps->log2_ctb_size;
    int ctb_mask = (1 << log2_ctb) - 1;
    int x0b = x0 & ctb_mask;
    int y0b = y0 & ctb_mask;

    d->na_cand_up = (d->ctb_up_flag || y0b) ? 1 : 0;
    d->na_cand_left = (d->ctb_left_flag || x0b) ? 1 : 0;
    d->na_cand_up_left = (x0b || y0b) ?
                         (d->na_cand_left && d->na_cand_up) :
                         d->ctb_up_left_flag;
    d->na_cand_up_right_sap = (x0b + npbw == (1 << log2_ctb)) ?
                              (d->ctb_up_right_flag && !y0b) :
                              d->na_cand_up;
    d->na_cand_up_right = d->na_cand_up_right_sap &&
                          (x0 + npbw) < d->end_of_tiles_x;
    d->na_cand_bottom_left = ((y0 + npbh) >= d->end_of_tiles_y) ? 0 :
                             d->na_cand_left;
}

static void stb_hevc_ref_filter_3tap(int *filtered_left, int *filtered_top,
                                     const int *left, const int *top,
                                     int size)
{
    int i;
    int n = 2 * size;
    filtered_left[n - 1] = left[n - 1];
    filtered_top[n - 1] = top[n - 1];
    for (i = n - 2; i >= 0; i--)
        filtered_left[i] = (left[i + 1] + 2 * left[i] + left[i - 1] + 2) >> 2;
    filtered_top[-1] = filtered_left[-1] =
        (left[0] + 2 * left[-1] + top[0] + 2) >> 2;
    for (i = n - 2; i >= 0; i--)
        filtered_top[i] = (top[i + 1] + 2 * top[i] + top[i - 1] + 2) >> 2;
}

static void stb_hevc_ref_filter_strong(int *filtered_top, int *left,
                                       const int *top)
{
    int i;
    filtered_top[-1] = top[-1];
    filtered_top[63] = top[63];
    for (i = 0; i < 63; i++)
        filtered_top[i] = ((64 - (i + 1)) * top[-1] +
                           (i + 1) * top[63] + 32) >> 6;
    for (i = 0; i < 63; i++)
        left[i] = ((64 - (i + 1)) * left[-1] +
                   (i + 1) * left[63] + 32) >> 6;
}

static void stb_hevc_intra_pred(struct stb_hevc_dec *d,
                                int x0, int y0, int log2_size, int c_idx)
{
    const struct stb_hevc_sps *sps = d->sps;
    int hshift = sps->hshift[c_idx];
    int vshift = sps->vshift[c_idx];
    int size = 1 << log2_size;
    int size_in_luma_h = size << hshift;
    int size_in_luma_v = size << vshift;
    int size_in_tbs_h = size_in_luma_h >> sps->log2_min_tb_size;
    int size_in_tbs_v = size_in_luma_v >> sps->log2_min_tb_size;
    int x = x0 >> hshift;
    int y = y0 >> vshift;
    int x_tb = (x0 >> sps->log2_min_tb_size) & sps->tb_mask;
    int y_tb = (y0 >> sps->log2_min_tb_size) & sps->tb_mask;
    int spin = c_idx && !size_in_tbs_v &&
               ((2 * y0) & (1 << sps->log2_min_tb_size));
    int cur_tb_addr = STB_HEVC_MIN_TB_ADDR_ZS(d, x_tb, y_tb);
    int stride = d->stride[c_idx];
    int *plane = (int *)0;
    stbv_u16 *src = d->plane[c_idx] + y * stride + x;
    int mode = c_idx ? d->tu_intra_pred_mode_c : d->tu_intra_pred_mode;
    int left_buf[192], top_buf[192], fl_buf[192], ft_buf[192];
    int *left = left_buf + 64;
    int *top = top_buf + 64;
    int *filtered_left = fl_buf + 64;
    int *filtered_top = ft_buf + 64;
    int cand_bottom_left;
    int cand_left;
    int cand_up_left;
    int cand_up;
    int cand_up_right;
    int bottom_left_size;
    int top_right_size;
    int i, xx, yy;
    (void)plane;

    cand_bottom_left = d->na_cand_bottom_left &&
        cur_tb_addr > STB_HEVC_MIN_TB_ADDR_ZS(d, x_tb - 1,
            (y_tb + size_in_tbs_v + spin) & sps->tb_mask);
    cand_left = d->na_cand_left;
    cand_up_left = d->na_cand_up_left;
    cand_up = d->na_cand_up;
    cand_up_right = d->na_cand_up_right && !spin &&
        cur_tb_addr > STB_HEVC_MIN_TB_ADDR_ZS(d,
            (x_tb + size_in_tbs_h) & sps->tb_mask, y_tb - 1);

    bottom_left_size = (stb_hevc_min_int(y0 + 2 * size_in_luma_v, sps->height) -
                        (y0 + size_in_luma_v)) >> vshift;
    top_right_size = (stb_hevc_min_int(x0 + 2 * size_in_luma_h, sps->width) -
                      (x0 + size_in_luma_h)) >> hshift;
    if (bottom_left_size < 0) bottom_left_size = 0;
    if (top_right_size < 0) top_right_size = 0;

    if (cand_up_left) {
        left[-1] = src[-stride - 1];
        top[-1] = left[-1];
    }
    if (cand_up) {
        for (i = 0; i < size; i++)
            top[i] = src[-stride + i];
    }
    if (cand_up_right) {
        int copy = top_right_size;
        if (copy > size) copy = size;
        for (i = 0; i < copy; i++)
            top[size + i] = src[-stride + size + i];
        if (copy < size) {
            int ext = top[size + copy - 1];
            for (i = size + copy; i < 2 * size; i++)
                top[i] = ext;
        }
    }
    if (cand_left) {
        for (i = 0; i < size; i++)
            left[i] = src[i * stride - 1];
    }
    if (cand_bottom_left) {
        int copy = bottom_left_size;
        if (copy > size) copy = size;
        for (i = 0; i < copy; i++)
            left[size + i] = src[(size + i) * stride - 1];
        if (copy < size) {
            int ext = left[size + copy - 1];
            for (i = size + copy; i < 2 * size; i++)
                left[i] = ext;
        }
    }

    /* Infer the unavailable reference samples. */
    if (!cand_bottom_left) {
        if (cand_left) {
            for (i = size; i < 2 * size; i++)
                left[i] = left[size - 1];
        } else if (cand_up_left) {
            for (i = 0; i < 2 * size; i++)
                left[i] = left[-1];
            cand_left = 1;
        } else if (cand_up) {
            left[-1] = top[0];
            for (i = 0; i < 2 * size; i++)
                left[i] = left[-1];
            cand_up_left = 1;
            cand_left = 1;
        } else if (cand_up_right) {
            for (i = 0; i < size; i++)
                top[i] = top[size];
            left[-1] = top[size];
            for (i = 0; i < 2 * size; i++)
                left[i] = left[-1];
            cand_up = 1;
            cand_up_left = 1;
            cand_left = 1;
        } else {
            left[-1] = 1 << (sps->bit_depth - 1);
            for (i = 0; i < 2 * size; i++) {
                top[i] = left[-1];
                left[i] = left[-1];
            }
        }
    }
    if (!cand_left) {
        for (i = 0; i < size; i++)
            left[i] = left[size];
    }
    if (!cand_up_left)
        left[-1] = left[0];
    if (!cand_up) {
        for (i = 0; i < size; i++)
            top[i] = left[-1];
    }
    if (!cand_up_right) {
        int last = top[size - 1];
        for (i = 0; i < size; i++)
            top[size + i] = last;
    }
    top[-1] = left[-1];

    /* Reference sample filtering. */
    if (!sps->intra_smoothing_disabled &&
        (c_idx == 0 || sps->chroma_format_idc == 3)) {
        if (mode != STB_HEVC_PRED_DC && size != 4) {
            static const int dist_thresh[3] = { 7, 1, 0 };
            int min_dist = stb_hevc_abs_int(mode - 26);
            int d2 = stb_hevc_abs_int(mode - 10);
            if (d2 < min_dist)
                min_dist = d2;
            if (log2_size >= 3 && log2_size <= 5 &&
                min_dist > dist_thresh[log2_size - 3]) {
                int threshold = 1 << (sps->bit_depth - 5);
                if (sps->strong_intra_smoothing_enabled && c_idx == 0 &&
                    log2_size == 5 &&
                    stb_hevc_abs_int(top[-1] + top[63] - 2 * top[31]) < threshold &&
                    stb_hevc_abs_int(left[-1] + left[63] - 2 * left[31]) < threshold) {
                    stb_hevc_ref_filter_strong(filtered_top, left, top);
                    top = filtered_top;
                } else {
                    stb_hevc_ref_filter_3tap(filtered_left, filtered_top,
                                             left, top, size);
                    left = filtered_left;
                    top = filtered_top;
                }
            }
        }
    }

    if (mode == STB_HEVC_PRED_PLANAR) {
        int shift = log2_size + 1;
        for (yy = 0; yy < size; yy++) {
            for (xx = 0; xx < size; xx++) {
                int val = ((size - 1 - xx) * left[yy] +
                           (xx + 1) * top[size] +
                           (size - 1 - yy) * top[xx] +
                           (yy + 1) * left[size] + size) >> shift;
                src[yy * stride + xx] = (stbv_u16)val;
            }
        }
    } else if (mode == STB_HEVC_PRED_DC) {
        int dc = size;
        int shift = log2_size + 1;
        for (i = 0; i < size; i++)
            dc += left[i] + top[i];
        dc >>= shift;
        for (yy = 0; yy < size; yy++)
            for (xx = 0; xx < size; xx++)
                src[yy * stride + xx] = (stbv_u16)dc;
        if (c_idx == 0 && size < 32) {
            src[0] = (stbv_u16)((left[0] + 2 * dc + top[0] + 2) >> 2);
            for (xx = 1; xx < size; xx++)
                src[xx] = (stbv_u16)((top[xx] + 3 * dc + 2) >> 2);
            for (yy = 1; yy < size; yy++)
                src[yy * stride] = (stbv_u16)((left[yy] + 3 * dc + 2) >> 2);
        }
    } else {
        static const int intra_pred_angle[33] = {
            32, 26, 21, 17, 13, 9, 5, 2, 0, -2, -5, -9, -13, -17, -21, -26,
            -32, -26, -21, -17, -13, -9, -5, -2, 0, 2, 5, 9, 13, 17, 21, 26, 32
        };
        static const int inv_angle[15] = {
            -4096, -1638, -910, -630, -482, -390, -315, -256, -315,
            -390, -482, -630, -910, -1638, -4096
        };
        int angle = intra_pred_angle[mode - 2];
        int ref_buf[256];
        int *ref_tmp = ref_buf + 64;
        const int *ref;
        int last = (size * angle) >> 5;

        if (mode >= 18) {
            ref = top - 1;
            if (angle < 0 && last < -1) {
                int inv = inv_angle[mode - 11];
                for (xx = 0; xx <= size; xx++)
                    ref_tmp[xx] = top[xx - 1];
                for (xx = last; xx <= -1; xx++)
                    ref_tmp[xx] = left[-1 + ((xx * inv + 128) >> 8)];
                ref = ref_tmp;
            }
            for (yy = 0; yy < size; yy++) {
                int idx = ((yy + 1) * angle) >> 5;
                int fact = ((yy + 1) * angle) & 31;
                if (fact) {
                    for (xx = 0; xx < size; xx++) {
                        int val = ((32 - fact) * ref[xx + idx + 1] +
                                   fact * ref[xx + idx + 2] + 16) >> 5;
                        src[yy * stride + xx] = (stbv_u16)val;
                    }
                } else {
                    for (xx = 0; xx < size; xx++)
                        src[yy * stride + xx] =
                            (stbv_u16)ref[xx + idx + 1];
                }
            }
            if (mode == 26 && c_idx == 0 && size < 32) {
                for (yy = 0; yy < size; yy++)
                    src[yy * stride] = (stbv_u16)stb_hevc_clip_pixel(
                        top[0] + ((left[yy] - left[-1]) >> 1), sps->bit_depth);
            }
        } else {
            ref = left - 1;
            if (angle < 0 && last < -1) {
                int inv = inv_angle[mode - 11];
                for (xx = 0; xx <= size; xx++)
                    ref_tmp[xx] = left[xx - 1];
                for (xx = last; xx <= -1; xx++)
                    ref_tmp[xx] = top[-1 + ((xx * inv + 128) >> 8)];
                ref = ref_tmp;
            }
            for (xx = 0; xx < size; xx++) {
                int idx = ((xx + 1) * angle) >> 5;
                int fact = ((xx + 1) * angle) & 31;
                if (fact) {
                    for (yy = 0; yy < size; yy++) {
                        int val = ((32 - fact) * ref[yy + idx + 1] +
                                   fact * ref[yy + idx + 2] + 16) >> 5;
                        src[yy * stride + xx] = (stbv_u16)val;
                    }
                } else {
                    for (yy = 0; yy < size; yy++)
                        src[yy * stride + xx] =
                            (stbv_u16)ref[yy + idx + 1];
                }
            }
            if (mode == 10 && c_idx == 0 && size < 32) {
                for (xx = 0; xx < size; xx++)
                    src[xx] = (stbv_u16)stb_hevc_clip_pixel(
                        left[0] + ((top[xx] - top[-1]) >> 1), sps->bit_depth);
            }
        }
    }
}

static int stb_hevc_luma_intra_pred_mode(struct stb_hevc_dec *d,
                                         int x0, int y0, int pu_size,
                                         int prev_flag, int mpm_idx,
                                         int rem_mode)
{
    const struct stb_hevc_sps *sps = d->sps;
    int x_pu = x0 >> sps->log2_min_pu_size;
    int y_pu = y0 >> sps->log2_min_pu_size;
    int min_pu_width = sps->min_pu_width;
    int size_in_pus = pu_size >> sps->log2_min_pu_size;
    int ctb_mask = (1 << sps->log2_ctb_size) - 1;
    int x0b = x0 & ctb_mask;
    int y0b = y0 & ctb_mask;
    int cand_up;
    int cand_left;
    int candidate[3];
    int intra_pred_mode;
    int i, j;
    int y_ctb = (y0 >> sps->log2_ctb_size) << sps->log2_ctb_size;

    cand_up = (d->ctb_up_flag || y0b) ?
              d->tab_ipm[(y_pu - 1) * min_pu_width + x_pu] : STB_HEVC_PRED_DC;
    cand_left = (d->ctb_left_flag || x0b) ?
                d->tab_ipm[y_pu * min_pu_width + x_pu - 1] : STB_HEVC_PRED_DC;
    if ((y0 - 1) < y_ctb)
        cand_up = STB_HEVC_PRED_DC;

    if (cand_left == cand_up) {
        if (cand_left < 2) {
            candidate[0] = STB_HEVC_PRED_PLANAR;
            candidate[1] = STB_HEVC_PRED_DC;
            candidate[2] = 26;
        } else {
            candidate[0] = cand_left;
            candidate[1] = 2 + ((cand_left - 2 - 1 + 32) & 31);
            candidate[2] = 2 + ((cand_left - 2 + 1) & 31);
        }
    } else {
        candidate[0] = cand_left;
        candidate[1] = cand_up;
        if (candidate[0] != STB_HEVC_PRED_PLANAR &&
            candidate[1] != STB_HEVC_PRED_PLANAR) {
            candidate[2] = STB_HEVC_PRED_PLANAR;
        } else if (candidate[0] != STB_HEVC_PRED_DC &&
                   candidate[1] != STB_HEVC_PRED_DC) {
            candidate[2] = STB_HEVC_PRED_DC;
        } else {
            candidate[2] = 26;
        }
    }

    if (prev_flag) {
        intra_pred_mode = candidate[mpm_idx];
    } else {
        int tmp;
        if (candidate[0] > candidate[1]) { tmp = candidate[0]; candidate[0] = candidate[1]; candidate[1] = tmp; }
        if (candidate[0] > candidate[2]) { tmp = candidate[0]; candidate[0] = candidate[2]; candidate[2] = tmp; }
        if (candidate[1] > candidate[2]) { tmp = candidate[1]; candidate[1] = candidate[2]; candidate[2] = tmp; }
        intra_pred_mode = rem_mode;
        for (i = 0; i < 3; i++)
            if (intra_pred_mode >= candidate[i])
                intra_pred_mode++;
    }

    if (!size_in_pus)
        size_in_pus = 1;
    for (i = 0; i < size_in_pus; i++) {
        for (j = 0; j < size_in_pus; j++) {
            int px = x_pu + j;
            int py = y_pu + i;
            if (px < sps->min_pu_width && py < sps->min_pu_height)
                d->tab_ipm[py * min_pu_width + px] = (stbv_u8)intra_pred_mode;
        }
    }
    return intra_pred_mode;
}

#endif /* STB_HEVC_PRED_H */
