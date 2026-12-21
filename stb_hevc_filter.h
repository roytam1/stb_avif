/*
 * stb_hevc_filter.h - HEVC deblocking and sample adaptive offset filters.
 */
#ifndef STB_HEVC_FILTER_H
#define STB_HEVC_FILTER_H

#include "stb_hevc_internal.h"
#include "stb_hevc_residual.h"

static int stb_hevc_clip_int(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int stb_hevc_abs(int v)
{
    return v < 0 ? -v : v;
}

/* ---- deblocking ---- */

static void stb_hevc_lf_luma_strong(stbv_u16 *pix, int xstride, int ystride,
                                    int tc, int bd)
{
    int d;
    int maxv = (1 << bd) - 1;
    for (d = 0; d < 4; d++) {
        int p3 = pix[-4 * xstride];
        int p2 = pix[-3 * xstride];
        int p1 = pix[-2 * xstride];
        int p0 = pix[-1 * xstride];
        int q0 = pix[0];
        int q1 = pix[1 * xstride];
        int q2 = pix[2 * xstride];
        int q3 = pix[3 * xstride];
        int v;
        v = p0 + stb_hevc_clip_int(((p2 + 2 * p1 + 2 * p0 + 2 * q0 + q1 + 4) >> 3) - p0, -tc, tc);
        v = stb_hevc_clip_int(v, 0, maxv);
        pix[-1 * xstride] = (stbv_u16)v;
        v = p1 + stb_hevc_clip_int(((p2 + p1 + p0 + q0 + 2) >> 2) - p1, -tc, tc);
        v = stb_hevc_clip_int(v, 0, maxv);
        pix[-2 * xstride] = (stbv_u16)v;
        v = p2 + stb_hevc_clip_int(((2 * p3 + 3 * p2 + p1 + p0 + q0 + 4) >> 3) - p2, -tc, tc);
        v = stb_hevc_clip_int(v, 0, maxv);
        pix[-3 * xstride] = (stbv_u16)v;
        v = q0 + stb_hevc_clip_int(((p1 + 2 * p0 + 2 * q0 + 2 * q1 + q2 + 4) >> 3) - q0, -tc, tc);
        v = stb_hevc_clip_int(v, 0, maxv);
        pix[0] = (stbv_u16)v;
        v = q1 + stb_hevc_clip_int(((p0 + q0 + q1 + q2 + 2) >> 2) - q1, -tc, tc);
        v = stb_hevc_clip_int(v, 0, maxv);
        pix[1 * xstride] = (stbv_u16)v;
        v = q2 + stb_hevc_clip_int(((2 * q3 + 3 * q2 + q1 + q0 + p0 + 4) >> 3) - q2, -tc, tc);
        v = stb_hevc_clip_int(v, 0, maxv);
        pix[2 * xstride] = (stbv_u16)v;
        pix += ystride;
    }
}

static void stb_hevc_lf_luma_weak(stbv_u16 *pix, int xstride, int ystride,
                                  int tc, int nd_p, int nd_q,
                                  int no_p, int no_q, int bd)
{
    int d;
    int tc_2 = tc >> 1;
    int maxv = (1 << bd) - 1;
    for (d = 0; d < 4; d++) {
        int p2 = pix[-3 * xstride];
        int p1 = pix[-2 * xstride];
        int p0 = pix[-1 * xstride];
        int q0 = pix[0];
        int q1 = pix[1 * xstride];
        int q2 = pix[2 * xstride];
        int delta0 = (9 * (q0 - p0) - 3 * (q1 - p1) + 8) >> 4;
        if (stb_hevc_abs(delta0) < 10 * tc) {
            delta0 = stb_hevc_clip_int(delta0, -tc, tc);
            if (!no_p) {
                int v = p0 + delta0;
                v = stb_hevc_clip_int(v, 0, maxv);
                pix[-1 * xstride] = (stbv_u16)v;
            }
            if (!no_q) {
                int v = q0 - delta0;
                v = stb_hevc_clip_int(v, 0, maxv);
                pix[0] = (stbv_u16)v;
            }
            if (!no_p && nd_p > 1) {
                int deltap1 = stb_hevc_clip_int((((p2 + p0 + 1) >> 1) - p1 + delta0) >> 1,
                                                -tc_2, tc_2);
                int v = p1 + deltap1;
                v = stb_hevc_clip_int(v, 0, maxv);
                pix[-2 * xstride] = (stbv_u16)v;
            }
            if (!no_q && nd_q > 1) {
                int deltaq1 = stb_hevc_clip_int((((q2 + q0 + 1) >> 1) - q1 - delta0) >> 1,
                                                -tc_2, tc_2);
                int v = q1 + deltaq1;
                v = stb_hevc_clip_int(v, 0, maxv);
                pix[1 * xstride] = (stbv_u16)v;
            }
        }
        pix += ystride;
    }
}

static void stb_hevc_lf_luma(stbv_u16 *pix, int xstride, int ystride,
                             int beta, const int tc_arr[2],
                             const int no_p[2], const int no_q[2], int bd)
{
    int j;
    beta <<= bd - 8;
    for (j = 0; j < 2; j++) {
        stbv_u16 *p = pix + j * 4 * ystride;
        int d0, d3, dp0, dq0, dp3, dq3;
        int tc = tc_arr[j] << (bd - 8);
        int np = no_p[j];
        int nq = no_q[j];
        dp0 = stb_hevc_abs((int)p[-3 * xstride] - 2 * (int)p[-2 * xstride] +
                           (int)p[-1 * xstride]);
        dq0 = stb_hevc_abs((int)p[2 * xstride] - 2 * (int)p[1 * xstride] +
                           (int)p[0]);
        dp3 = stb_hevc_abs((int)p[-3 * xstride + 3 * ystride] -
                           2 * (int)p[-2 * xstride + 3 * ystride] +
                           (int)p[-1 * xstride + 3 * ystride]);
        dq3 = stb_hevc_abs((int)p[2 * xstride + 3 * ystride] -
                           2 * (int)p[1 * xstride + 3 * ystride] +
                           (int)p[3 * ystride]);
        d0 = dp0 + dq0;
        d3 = dp3 + dq3;
        if (d0 + d3 < beta) {
            int beta_3 = beta >> 3;
            int beta_2 = beta >> 2;
            int tc25 = ((tc * 5 + 1) >> 1);
            int strong =
                stb_hevc_abs((int)p[-4 * xstride] - (int)p[-1 * xstride]) +
                stb_hevc_abs((int)p[3 * xstride] - (int)p[0]) < beta_3 &&
                stb_hevc_abs((int)p[-1 * xstride] - (int)p[0]) < tc25 &&
                stb_hevc_abs((int)p[-4 * xstride + 3 * ystride] -
                             (int)p[-1 * xstride + 3 * ystride]) +
                stb_hevc_abs((int)p[3 * xstride + 3 * ystride] -
                             (int)p[3 * ystride]) < beta_3 &&
                stb_hevc_abs((int)p[-1 * xstride + 3 * ystride] -
                             (int)p[3 * ystride]) < tc25 &&
                (d0 << 1) < beta_2 && (d3 << 1) < beta_2;
            if (strong) {
                stb_hevc_lf_luma_strong(p, xstride, ystride, tc << 1, bd);
            } else {
                int nd_p = 1, nd_q = 1;
                if (dp0 + dp3 < ((beta + (beta >> 1)) >> 3))
                    nd_p = 2;
                if (dq0 + dq3 < ((beta + (beta >> 1)) >> 3))
                    nd_q = 2;
                stb_hevc_lf_luma_weak(p, xstride, ystride, tc, nd_p, nd_q,
                                      np, nq, bd);
            }
        }
    }
}

static void stb_hevc_lf_chroma(stbv_u16 *pix, int xstride, int ystride,
                               const int tc_arr[2],
                               const int no_p[2], const int no_q[2], int bd)
{
    int j;
    int maxv = (1 << bd) - 1;
    for (j = 0; j < 2; j++) {
        stbv_u16 *p = pix + j * 4 * ystride;
        int tc = tc_arr[j] << (bd - 8);
        int np = no_p[j];
        int nq = no_q[j];
        int d;
        if (tc <= 0)
            continue;
        for (d = 0; d < 4; d++) {
            int p1 = p[-2 * xstride];
            int p0 = p[-1 * xstride];
            int q0 = p[0];
            int q1 = p[1 * xstride];
            int delta0 = stb_hevc_clip_int((((q0 - p0) * 4) + p1 - q1 + 4) >> 3,
                                           -tc, tc);
            if (!np) {
                int v = p0 + delta0;
                v = stb_hevc_clip_int(v, 0, maxv);
                p[-1 * xstride] = (stbv_u16)v;
            }
            if (!nq) {
                int v = q0 - delta0;
                v = stb_hevc_clip_int(v, 0, maxv);
                p[0] = (stbv_u16)v;
            }
            p += ystride;
        }
    }
}

static int stb_hevc_chroma_tc(const struct stb_hevc_pps *pps,
                              const struct stb_hevc_sps *sps,
                              int qp_y, int c_idx, int tc_offset)
{
    static const int qp_c[14] = {
        29, 30, 31, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37
    };
    int offset = (c_idx == 1) ? pps->cb_qp_offset : pps->cr_qp_offset;
    int qp_i = stb_hevc_clip_int(qp_y + offset, 0, 57);
    int qp;
    int idxt;
    if (sps->chroma_format_idc == 1) {
        if (qp_i < 30)
            qp = qp_i;
        else if (qp_i > 43)
            qp = qp_i - 6;
        else
            qp = qp_c[qp_i - 30];
    } else {
        qp = stb_hevc_clip_int(qp_i, 0, 51);
    }
    idxt = stb_hevc_clip_int(qp + 2 + tc_offset, 0, 53);
    return stb_hevc_tctable[idxt];
}

static int stb_hevc_get_qpy(struct stb_hevc_dec *d, int x, int y)
{
    const struct stb_hevc_sps *sps = d->sps;
    int x_cb = x >> sps->log2_min_cb_size;
    int y_cb = y >> sps->log2_min_cb_size;
    return d->qp_y_tab[x_cb + y_cb * sps->min_cb_width];
}

static int stb_hevc_get_pcm(struct stb_hevc_dec *d, int x, int y)
{
    const struct stb_hevc_sps *sps = d->sps;
    int x_pu, y_pu;
    if (x < 0 || y < 0)
        return 2;
    x_pu = x >> sps->log2_min_pu_size;
    y_pu = y >> sps->log2_min_pu_size;
    if (x_pu >= sps->min_pu_width || y_pu >= sps->min_pu_height)
        return 2;
    return d->is_pcm[y_pu * sps->min_pu_width + x_pu];
}

static void stb_hevc_deblocking_filter_ctb(struct stb_hevc_dec *d,
                                           int x0, int y0)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int log2_ctb = sps->log2_ctb_size;
    int ctb_size = 1 << log2_ctb;
    int x_end, x_end2, y_end;
    int ctb;
    int cur_tc_offset, cur_beta_offset;
    int left_tc_offset, left_beta_offset;
    int pcmf;
    int y, x;
    int luma_tc[2], tc[2];
    int no_p[2], no_q[2];
    int chroma, h, v;

    ctb = (x0 >> log2_ctb) + (y0 >> log2_ctb) * sps->ctb_width;
    cur_tc_offset = d->deblock_tc[ctb];
    cur_beta_offset = d->deblock_beta[ctb];
    if (x0) {
        left_tc_offset = d->deblock_tc[ctb - 1];
        left_beta_offset = d->deblock_beta[ctb - 1];
    } else {
        left_tc_offset = 0;
        left_beta_offset = 0;
    }
    pcmf = ((sps->pcm_enabled && sps->pcm_loop_filter_disabled) ||
            pps->transquant_bypass_enable_flag) ? 1 : 0;
    x_end = x0 + ctb_size;
    if (x_end > sps->width) x_end = sps->width;
    y_end = y0 + ctb_size;
    if (y_end > sps->height) y_end = sps->height;
    x_end2 = x_end;
    if (x_end2 != sps->width)
        x_end2 -= 8;

    for (y = y0; y < y_end; y += 8) {
        int tc_offset = cur_tc_offset;
        int beta_offset = cur_beta_offset;
        for (x = x0 ? x0 : 8; x < x_end; x += 8) {
            int bs0 = d->vertical_bs[(x >> 2) + (y >> 2) * d->bs_width];
            int bs1 = d->vertical_bs[(x >> 2) + ((y + 4) >> 2) * d->bs_width];
            if (bs0 || bs1) {
                int qp = (stb_hevc_get_qpy(d, x - 1, y) +
                          stb_hevc_get_qpy(d, x, y) + 1) >> 1;
                int beta = stb_hevc_betatable[stb_hevc_clip_int(qp + beta_offset, 0, 51)];
                int tcidx;
                tcidx = stb_hevc_clip_int(qp + 2 * (bs0 - 1) + (tc_offset & -2), 0, 53);
                tc[0] = bs0 ? stb_hevc_tctable[tcidx] : 0;
                tcidx = stb_hevc_clip_int(qp + 2 * (bs1 - 1) + (tc_offset & -2), 0, 53);
                tc[1] = bs1 ? stb_hevc_tctable[tcidx] : 0;
                no_p[0] = no_p[1] = 0;
                no_q[0] = no_q[1] = 0;
                if (pcmf) {
                    no_p[0] = stb_hevc_get_pcm(d, x - 1, y);
                    no_p[1] = stb_hevc_get_pcm(d, x - 1, y + 4);
                    no_q[0] = stb_hevc_get_pcm(d, x, y);
                    no_q[1] = stb_hevc_get_pcm(d, x, y + 4);
                }
                stb_hevc_lf_luma(d->plane[0] + y * d->stride[0] + x,
                                 1, d->stride[0], beta, tc, no_p, no_q,
                                 sps->bit_depth);
            }
        }
        if (!y)
            continue;
        for (x = x0 ? x0 - 8 : 0; x < x_end2; x += 8) {
            int bs0 = d->horizontal_bs[(x >> 2) + (y >> 2) * d->bs_width];
            int bs1 = d->horizontal_bs[((x + 4) >> 2) + (y >> 2) * d->bs_width];
            if (bs0 || bs1) {
                int qp = (stb_hevc_get_qpy(d, x, y - 1) +
                          stb_hevc_get_qpy(d, x, y) + 1) >> 1;
                int tco = x >= x0 ? cur_tc_offset : left_tc_offset;
                int bo = x >= x0 ? cur_beta_offset : left_beta_offset;
                int beta = stb_hevc_betatable[stb_hevc_clip_int(qp + bo, 0, 51)];
                int tcidx;
                tcidx = stb_hevc_clip_int(qp + 2 * (bs0 - 1) + (tco & -2), 0, 53);
                tc[0] = bs0 ? stb_hevc_tctable[tcidx] : 0;
                tcidx = stb_hevc_clip_int(qp + 2 * (bs1 - 1) + (tco & -2), 0, 53);
                tc[1] = bs1 ? stb_hevc_tctable[tcidx] : 0;
                no_p[0] = no_p[1] = 0;
                no_q[0] = no_q[1] = 0;
                if (pcmf) {
                    no_p[0] = stb_hevc_get_pcm(d, x, y - 1);
                    no_p[1] = stb_hevc_get_pcm(d, x + 4, y - 1);
                    no_q[0] = stb_hevc_get_pcm(d, x, y);
                    no_q[1] = stb_hevc_get_pcm(d, x + 4, y);
                }
                stb_hevc_lf_luma(d->plane[0] + y * d->stride[0] + x,
                                 d->stride[0], 1, beta, tc, no_p, no_q,
                                 sps->bit_depth);
            }
        }
    }

    if (sps->chroma_format_idc) {
        for (chroma = 1; chroma <= 2; chroma++) {
            h = 1 << sps->hshift[chroma];
            v = 1 << sps->vshift[chroma];
            for (y = y0; y < y_end; y += 8 * v) {
                for (x = x0 ? x0 : 8 * h; x < x_end; x += 8 * h) {
                    int bs0 = d->vertical_bs[(x >> 2) + (y >> 2) * d->bs_width];
                    int bs1 = d->vertical_bs[(x >> 2) + ((y + 4 * v) >> 2) * d->bs_width];
                    if (bs0 == 2 || bs1 == 2) {
                        int qp0 = (stb_hevc_get_qpy(d, x - 1, y) +
                                   stb_hevc_get_qpy(d, x, y) + 1) >> 1;
                        int qp1 = (stb_hevc_get_qpy(d, x - 1, y + 4 * v) +
                                   stb_hevc_get_qpy(d, x, y + 4 * v) + 1) >> 1;
                        luma_tc[0] = (bs0 == 2) ? stb_hevc_chroma_tc(pps, sps, qp0, chroma, cur_tc_offset) : 0;
                        luma_tc[1] = (bs1 == 2) ? stb_hevc_chroma_tc(pps, sps, qp1, chroma, cur_tc_offset) : 0;
                        no_p[0] = no_p[1] = 0;
                        no_q[0] = no_q[1] = 0;
                        if (pcmf) {
                            no_p[0] = stb_hevc_get_pcm(d, x - 1, y);
                            no_p[1] = stb_hevc_get_pcm(d, x - 1, y + 4 * v);
                            no_q[0] = stb_hevc_get_pcm(d, x, y);
                            no_q[1] = stb_hevc_get_pcm(d, x, y + 4 * v);
                        }
                        stb_hevc_lf_chroma(
                            d->plane[chroma] +
                            (y >> sps->vshift[chroma]) * d->stride[chroma] +
                            (x >> sps->hshift[chroma]),
                            1, d->stride[chroma], luma_tc, no_p, no_q,
                            sps->bit_depth);
                    }
                }
                if (!y)
                    continue;
                x_end2 = x_end;
                if (x_end != sps->width)
                    x_end2 = x_end - 8 * h;
                for (x = x0 ? x0 - 8 * h : 0; x < x_end2; x += 8 * h) {
                    int bs0 = d->horizontal_bs[(x >> 2) + (y >> 2) * d->bs_width];
                    int bs1 = d->horizontal_bs[((x + 4 * h) >> 2) + (y >> 2) * d->bs_width];
                    if (bs0 == 2 || bs1 == 2) {
                        int off = x >= x0 ? cur_tc_offset : left_tc_offset;
                        int qp0 = 0, qp1 = 0;
                        if (bs0 == 2)
                            qp0 = (stb_hevc_get_qpy(d, x, y - 1) +
                                   stb_hevc_get_qpy(d, x, y) + 1) >> 1;
                        if (bs1 == 2)
                            qp1 = (stb_hevc_get_qpy(d, x + 4 * h, y - 1) +
                                   stb_hevc_get_qpy(d, x + 4 * h, y) + 1) >> 1;
                        luma_tc[0] = bs0 == 2 ? stb_hevc_chroma_tc(pps, sps, qp0, chroma, off) : 0;
                        luma_tc[1] = bs1 == 2 ? stb_hevc_chroma_tc(pps, sps, qp1, chroma, off) : 0;
                        no_p[0] = no_p[1] = 0;
                        no_q[0] = no_q[1] = 0;
                        if (pcmf) {
                            no_p[0] = stb_hevc_get_pcm(d, x, y - 1);
                            no_p[1] = stb_hevc_get_pcm(d, x + 4 * h, y - 1);
                            no_q[0] = stb_hevc_get_pcm(d, x, y);
                            no_q[1] = stb_hevc_get_pcm(d, x + 4 * h, y);
                        }
                        stb_hevc_lf_chroma(
                            d->plane[chroma] +
                            (y >> sps->vshift[chroma]) * d->stride[chroma] +
                            (x >> sps->hshift[chroma]),
                            d->stride[chroma], 1, luma_tc, no_p, no_q,
                            sps->bit_depth);
                    }
                }
            }
        }
    }
}

/* ---- SAO ---- */

static void stb_hevc_parse_sao_params(struct stb_hevc_dec *d, int rx, int ry)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    struct stb_hevc_sao_params *sao =
        &d->sao[ry * sps->ctb_width + rx];
    int merge_left = 0, merge_up = 0;
    int c_idx, i;
    if (d->sh.slice_sao_flag[0] || d->sh.slice_sao_flag[1]) {
        if (rx > 0 && d->ctb_left_flag)
            merge_left = stb_hevc_sao_merge_flag(d);
        if (ry > 0 && !merge_left && d->ctb_up_flag)
            merge_up = stb_hevc_sao_merge_flag(d);
    }
    if (merge_left || merge_up) {
        if (merge_left)
            *sao = d->sao[ry * sps->ctb_width + rx - 1];
        else
            *sao = d->sao[(ry - 1) * sps->ctb_width + rx];
        return;
    }
    memset(sao, 0, sizeof(*sao));
    for (c_idx = 0; c_idx < (sps->chroma_format_idc ? 3 : 1); c_idx++) {
        int scale = (c_idx == 0) ? pps->log2_sao_offset_scale_luma :
                                   pps->log2_sao_offset_scale_chroma;
        if (!d->sh.slice_sao_flag[c_idx]) {
            sao->type_idx[c_idx] = 0;
            continue;
        }
        if (c_idx == 2) {
            sao->type_idx[2] = sao->type_idx[1];
            sao->eo_class[2] = sao->eo_class[1];
        } else {
            sao->type_idx[c_idx] = stb_hevc_sao_type_idx(d);
        }
        if (sao->type_idx[c_idx] == 0)
            continue;
        for (i = 0; i < 4; i++)
            sao->offset_abs[c_idx][i] =
                stb_hevc_sao_offset_abs(d, sps->bit_depth);
        if (sao->type_idx[c_idx] == 1) {
            for (i = 0; i < 4; i++) {
                if (sao->offset_abs[c_idx][i])
                    sao->offset_sign[c_idx][i] = stb_hevc_sao_offset_sign(d);
                else
                    sao->offset_sign[c_idx][i] = 0;
            }
            sao->band_position[c_idx] = stb_hevc_sao_band_position(d);
        } else if (c_idx != 2) {
            sao->eo_class[c_idx] = stb_hevc_sao_eo_class(d);
        }
        sao->offset_val[c_idx][0] = 0;
        for (i = 0; i < 4; i++) {
            int val = sao->offset_abs[c_idx][i];
            if (sao->type_idx[c_idx] == 2) {
                if (i > 1)
                    val = -val;
            } else if (sao->offset_sign[c_idx][i]) {
                val = -val;
            }
            sao->offset_val[c_idx][i + 1] = val << scale;
        }
    }
}

static int stb_hevc_sao_cmp(int a, int b)
{
    return (a > b) - (a < b);
}

static void stb_hevc_sao_filter_ctb(struct stb_hevc_dec *d,
                                    int x_ctb, int y_ctb)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    struct stb_hevc_sao_params *sao =
        &d->sao[y_ctb * sps->ctb_width + x_ctb];
    int c_count = sps->chroma_format_idc ? 3 : 1;
    int pcmf = ((sps->pcm_enabled && sps->pcm_loop_filter_disabled) ||
                pps->transquant_bypass_enable_flag) ? 1 : 0;
    int c_idx;
    for (c_idx = 0; c_idx < c_count; c_idx++) {
        int type = sao->type_idx[c_idx];
        int hshift = sps->hshift[c_idx];
        int vshift = sps->vshift[c_idx];
        int pw = d->plane_w[c_idx];
        int ph = d->plane_h[c_idx];
        int stride = d->stride[c_idx];
        int x0 = (x_ctb << sps->log2_ctb_size) >> hshift;
        int y0 = (y_ctb << sps->log2_ctb_size) >> vshift;
        int width = (1 << (sps->log2_ctb_size - hshift));
        int height = (1 << (sps->log2_ctb_size - vshift));
        stbv_u16 *dst;
        const stbv_u16 *src;
        int xx, yy;
        if (width > pw - x0) width = pw - x0;
        if (height > ph - y0) height = ph - y0;
        if (width <= 0 || height <= 0 || type == 0)
            continue;
        dst = d->plane[c_idx] + y0 * stride + x0;
        src = d->sao_src[c_idx] + y0 * stride + x0;
        if (type == 1) {
            int offset_table[32];
            int shift = sps->bit_depth - 5;
            int k;
            for (k = 0; k < 32; k++)
                offset_table[k] = 0;
            for (k = 0; k < 4; k++)
                offset_table[(k + sao->band_position[c_idx]) & 31] =
                    sao->offset_val[c_idx][k + 1];
            for (yy = 0; yy < height; yy++) {
                for (xx = 0; xx < width; xx++) {
                    int v = src[yy * stride + xx];
                    int off = offset_table[(v >> shift) & 31];
                    dst[yy * stride + xx] =
                        (stbv_u16)stb_hevc_clip_pixel(v + off, sps->bit_depth);
                }
            }
        } else if (type == 2) {
            static const int pos[4][2][2] = {
                { { -1, 0 }, { 1, 0 } },
                { { 0, -1 }, { 0, 1 } },
                { { -1, -1 }, { 1, 1 } },
                { { 1, -1 }, { -1, 1 } }
            };
            static const int edge_idx[5] = { 1, 2, 0, 3, 4 };
            int eo = sao->eo_class[c_idx];
            int dx0 = pos[eo][0][0], dy0 = pos[eo][0][1];
            int dx1 = pos[eo][1][0], dy1 = pos[eo][1][1];
            int gx = x0, gy = y0;
            int luma_h = 1 << hshift;
            int luma_v = 1 << vshift;
            for (yy = 0; yy < height; yy++) {
                for (xx = 0; xx < width; xx++) {
                    int px = gx + xx;
                    int py = gy + yy;
                    int nx0 = px + dx0, ny0 = py + dy0;
                    int nx1 = px + dx1, ny1 = py + dy1;
                    int rx0 = xx + dx0, ry0 = yy + dy0;
                    int rx1 = xx + dx1, ry1 = yy + dy1;
                    int v = src[yy * stride + xx];
                    int outv = v;
                    int lx, ly;
                    if (pcmf) {
                        lx = px << hshift;
                        ly = py << vshift;
                        (void)luma_h; (void)luma_v;
                        if (stb_hevc_get_pcm(d, lx, ly)) {
                            dst[yy * stride + xx] = (stbv_u16)v;
                            continue;
                        }
                    }
                    if (nx0 >= 0 && nx0 < pw && ny0 >= 0 && ny0 < ph &&
                        nx1 >= 0 && nx1 < pw && ny1 >= 0 && ny1 < ph) {
                        int v0 = src[ry0 * stride + rx0];
                        int v1 = src[ry1 * stride + rx1];
                        int diff0 = stb_hevc_sao_cmp(v, v0);
                        int diff1 = stb_hevc_sao_cmp(v, v1);
                        int off = sao->offset_val[c_idx][edge_idx[2 + diff0 + diff1]];
                        outv = stb_hevc_clip_pixel(v + off, sps->bit_depth);
                    }
                    dst[yy * stride + xx] = (stbv_u16)outv;
                }
            }
        }
        if (type == 1 && pcmf) {
            int luma_h = 1 << hshift;
            int luma_v = 1 << vshift;
            for (yy = 0; yy < height; yy++) {
                for (xx = 0; xx < width; xx++) {
                    int lx = (x0 + xx) << hshift;
                    int ly = (y0 + yy) << vshift;
                    (void)luma_h; (void)luma_v;
                    if (stb_hevc_get_pcm(d, lx, ly))
                        dst[yy * stride + xx] = src[yy * stride + xx];
                }
            }
        }
    }
}

static void stb_hevc_deblocking_boundary_strengths(struct stb_hevc_dec *d,
                                                   int x0, int y0,
                                                   int log2_trafo_size)
{
    const struct stb_hevc_sps *sps = d->sps;
    const struct stb_hevc_pps *pps = d->pps;
    int boundary_upper, boundary_left;
    int skip_upper, skip_left;
    int size = 1 << log2_trafo_size;
    int i;
    int ctb_size = 1 << sps->log2_ctb_size;

    boundary_upper = y0 > 0 && !(y0 & 7);
    skip_upper = 0;
    if (!d->sh.slice_loop_filter_across_slices_enabled_flag &&
        (d->boundary_flags & STB_HEVC_BOUNDARY_UPPER_SLICE) &&
        (y0 % ctb_size) == 0)
        skip_upper = 1;
    if (!pps->loop_filter_across_tiles_enabled_flag &&
        (d->boundary_flags & STB_HEVC_BOUNDARY_UPPER_TILE) &&
        (y0 % ctb_size) == 0)
        skip_upper = 1;
    if (boundary_upper && skip_upper)
        boundary_upper = 0;
    if (boundary_upper) {
        for (i = 0; i < size; i += 4)
            d->horizontal_bs[((x0 + i) >> 2) + (y0 >> 2) * d->bs_width] = 2;
    }
    boundary_left = x0 > 0 && !(x0 & 7);
    skip_left = 0;
    if (!d->sh.slice_loop_filter_across_slices_enabled_flag &&
        (d->boundary_flags & STB_HEVC_BOUNDARY_LEFT_SLICE) &&
        (x0 % ctb_size) == 0)
        skip_left = 1;
    if (!pps->loop_filter_across_tiles_enabled_flag &&
        (d->boundary_flags & STB_HEVC_BOUNDARY_LEFT_TILE) &&
        (x0 % ctb_size) == 0)
        skip_left = 1;
    if (boundary_left && skip_left)
        boundary_left = 0;
    if (boundary_left) {
        for (i = 0; i < size; i += 4)
            d->vertical_bs[(x0 >> 2) + ((y0 + i) >> 2) * d->bs_width] = 2;
    }
}

#endif /* STB_HEVC_FILTER_H */
