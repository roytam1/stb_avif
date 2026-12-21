/*
 * stb_hevc_bits.h - bit reader helpers for the HEVC still-image decoder.
 *
 * Uses the shared stb_av1_getbits raw-bit reader and adds Exp-Golomb
 * helpers used by H.265 syntax.
 */
#ifndef STB_HEVC_BITS_H
#define STB_HEVC_BITS_H

static int stb_hevc_gb_u(struct stb_av1_getbits *gb, int n)
{
    if (n <= 0)
        return 0;
    if (n > 32) {
        gb->error = 1;
        return 0;
    }
    return (int)stb_av1_get_bits(gb, n);
}

static int stb_hevc_gb_ue(struct stb_av1_getbits *gb)
{
    int zeros = 0;
    int v;
    while (!stb_av1_get_bit(gb)) {
        if (gb->error || zeros >= 31) {
            gb->error = 1;
            return 0;
        }
        zeros++;
    }
    if (zeros == 0)
        return 0;
    v = (int)stb_av1_get_bits(gb, zeros);
    if (gb->error)
        return 0;
    /* Be conservative: syntax elements we consume fit in signed 31 bits. */
    if (v > 0x7fffffff - ((1 << zeros) - 1)) {
        gb->error = 1;
        return 0;
    }
    return v + ((1 << zeros) - 1);
}

static int stb_hevc_gb_se(struct stb_av1_getbits *gb)
{
    int v = stb_hevc_gb_ue(gb);
    if (v & 1)
        return (v + 1) >> 1;
    return -(v >> 1);
}

/* Consume zero bits until the next byte boundary; returns that byte offset. */
static size_t stb_hevc_gb_align_byte(struct stb_av1_getbits *gb)
{
    unsigned int pos = stb_av1_get_bits_pos(gb);
    unsigned int rem = pos & 7U;
    if (rem) {
        stb_av1_get_bits(gb, (int)(8U - rem));
        pos += 8U - rem;
    }
    return (size_t)(pos >> 3);
}

#endif /* STB_HEVC_BITS_H */
