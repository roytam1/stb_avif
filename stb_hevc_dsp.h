/*
 * stb_hevc_dsp.h - HEVC inverse transforms and dequantisation.
 */
#ifndef STB_HEVC_DSP_H
#define STB_HEVC_DSP_H

static int stb_hevc_clip_pixel(int v, int bit_depth)
{
    int maxv = (1 << bit_depth) - 1;
    if (v < 0) return 0;
    if (v > maxv) return maxv;
    return v;
}

static stbv_i16 stb_hevc_clip_i16(int v)
{
    if (v < -32768) return -32768;
    if (v > 32767) return 32767;
    return (stbv_i16)v;
}

static void stb_hevc_tr4_vals(int *out, const int *src, int sstep)
{
    int e0, e1, o0, o1;
    e0 = 64 * src[0] + 64 * src[2 * sstep];
    e1 = 64 * src[0] - 64 * src[2 * sstep];
    o0 = 83 * src[1 * sstep] + 36 * src[3 * sstep];
    o1 = 36 * src[1 * sstep] - 83 * src[3 * sstep];
    out[0] = e0 + o0;
    out[1] = e1 + o1;
    out[2] = e1 - o1;
    out[3] = e0 - o0;
}

static void stb_hevc_tr8_vals(int *out, const int *src, int sstep, int end)
{
    int even[4];
    int odd[4];
    int i, j;
    for (i = 0; i < 4; i++)
        odd[i] = 0;
    for (i = 0; i < 4; i++) {
        for (j = 1; j < end; j += 2)
            odd[i] += (int)stb_hevc_transform[4 * j][i] * src[j * sstep];
    }
    stb_hevc_tr4_vals(even, src, 2 * sstep);
    for (i = 0; i < 4; i++) {
        out[i] = even[i] + odd[i];
        out[7 - i] = even[i] - odd[i];
    }
}

static void stb_hevc_tr16_vals(int *out, const int *src, int sstep, int end)
{
    int even[8];
    int odd[8];
    int i, j;
    for (i = 0; i < 8; i++)
        odd[i] = 0;
    for (i = 0; i < 8; i++) {
        for (j = 1; j < end; j += 2)
            odd[i] += (int)stb_hevc_transform[2 * j][i] * src[j * sstep];
    }
    stb_hevc_tr8_vals(even, src, 2 * sstep, 8);
    for (i = 0; i < 8; i++) {
        out[i] = even[i] + odd[i];
        out[15 - i] = even[i] - odd[i];
    }
}

static void stb_hevc_tr32_vals(int *out, const int *src, int sstep, int end)
{
    int even[16];
    int odd[16];
    int i, j;
    for (i = 0; i < 16; i++)
        odd[i] = 0;
    for (i = 0; i < 16; i++) {
        for (j = 1; j < end; j += 2)
            odd[i] += (int)stb_hevc_transform[j][i] * src[j * sstep];
    }
    stb_hevc_tr16_vals(even, src, 2 * sstep, end / 2);
    for (i = 0; i < 16; i++) {
        out[i] = even[i] + odd[i];
        out[31 - i] = even[i] - odd[i];
    }
}

static void stb_hevc_idct(stbv_i16 *coeffs, int log2_size, int col_limit,
                          int bit_depth)
{
    int h = 1 << log2_size;
    int limit, limit2;
    int shift, add;
    int i, k;
    int in[32];
    int out[32];

    if (h == 4) {
        limit = 4;
        limit2 = col_limit + 4;
        if (limit2 > 4) limit2 = 4;
    } else {
        limit = col_limit < h ? col_limit : h;
        limit2 = col_limit + 4;
        if (limit2 > h) limit2 = h;
    }

    shift = 7;
    add = 1 << (shift - 1);
    for (i = 0; i < h; i++) {
        for (k = 0; k < h; k++)
            in[k] = coeffs[k * h + i];
        if (h == 4)
            stb_hevc_tr4_vals(out, in, 1);
        else if (h == 8)
            stb_hevc_tr8_vals(out, in, 1, limit2);
        else if (h == 16)
            stb_hevc_tr16_vals(out, in, 1, limit2);
        else
            stb_hevc_tr32_vals(out, in, 1, limit2);
        for (k = 0; k < h; k++)
            coeffs[k * h + i] = stb_hevc_clip_i16((out[k] + add) >> shift);
        if (limit2 < h && (i & 3) == 0 && i)
            limit2 -= 4;
    }

    shift = 20 - bit_depth;
    add = 1 << (shift - 1);
    for (i = 0; i < h; i++) {
        for (k = 0; k < h; k++)
            in[k] = coeffs[i * h + k];
        if (h == 4)
            stb_hevc_tr4_vals(out, in, 1);
        else if (h == 8)
            stb_hevc_tr8_vals(out, in, 1, limit);
        else if (h == 16)
            stb_hevc_tr16_vals(out, in, 1, limit);
        else
            stb_hevc_tr32_vals(out, in, 1, limit);
        for (k = 0; k < h; k++)
            coeffs[i * h + k] = stb_hevc_clip_i16((out[k] + add) >> shift);
    }
}

static void stb_hevc_idct_dc(stbv_i16 *coeffs, int log2_size, int bit_depth)
{
    int h = 1 << log2_size;
    int shift = 14 - bit_depth;
    int add = 1 << (shift - 1);
    int coeff = ((((int)coeffs[0] + 1) >> 1) + add) >> shift;
    int i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < h; i++)
            coeffs[j * h + i] = (stbv_i16)coeff;
}

static void stb_hevc_transform_4x4_luma(stbv_i16 *coeffs, int bit_depth)
{
    int i;
    int shift, add;
    int mid[4][4];

    shift = 7;
    add = 1 << (shift - 1);
    for (i = 0; i < 4; i++) {
        int c0 = (int)coeffs[0 * 4 + i] + (int)coeffs[2 * 4 + i];
        int c1 = (int)coeffs[2 * 4 + i] + (int)coeffs[3 * 4 + i];
        int c2 = (int)coeffs[0 * 4 + i] - (int)coeffs[3 * 4 + i];
        int c3 = 74 * (int)coeffs[1 * 4 + i];
        mid[0][i] = (29 * c0 + 55 * c1 + c3 + add) >> shift;
        mid[1][i] = (55 * c2 - 29 * c1 + c3 + add) >> shift;
        mid[2][i] = (74 * ((int)coeffs[0 * 4 + i] -
                           (int)coeffs[2 * 4 + i] +
                           (int)coeffs[3 * 4 + i]) + add) >> shift;
        mid[3][i] = (55 * c0 + 29 * c2 - c3 + add) >> shift;
    }
    shift = 20 - bit_depth;
    add = 1 << (shift - 1);
    for (i = 0; i < 4; i++) {
        int s0 = mid[i][0];
        int s1 = mid[i][1];
        int s2 = mid[i][2];
        int s3 = mid[i][3];
        int c0 = s0 + s2;
        int c1 = s2 + s3;
        int c2 = s0 - s3;
        int c3 = 74 * s1;
        coeffs[i * 4 + 0] = stb_hevc_clip_i16((29 * c0 + 55 * c1 + c3 + add) >> shift);
        coeffs[i * 4 + 1] = stb_hevc_clip_i16((55 * c2 - 29 * c1 + c3 + add) >> shift);
        coeffs[i * 4 + 2] = stb_hevc_clip_i16((74 * (s0 - s2 + s3) + add) >> shift);
        coeffs[i * 4 + 3] = stb_hevc_clip_i16((55 * c0 + 29 * c2 - c3 + add) >> shift);
    }
}

static void stb_hevc_dequant_transform_skip(stbv_i16 *coeffs, int log2_size,
                                            int bit_depth)
{
    int shift = 15 - bit_depth - log2_size;
    int size = 1 << (log2_size << 1);
    int i;
    if (shift > 0) {
        int offset = 1 << (shift - 1);
        for (i = 0; i < size; i++)
            coeffs[i] = (stbv_i16)(((int)coeffs[i] + offset) >> shift);
    } else if (shift < 0) {
        int sh = -shift;
        for (i = 0; i < size; i++)
            coeffs[i] = (stbv_i16)((int)coeffs[i] << sh);
    }
}

#endif /* STB_HEVC_DSP_H */
