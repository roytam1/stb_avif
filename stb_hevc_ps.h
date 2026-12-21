/*
 * stb_hevc_ps.h - HEVC VPS/SPS/PPS parsing for still pictures.
 */
#ifndef STB_HEVC_PS_H
#define STB_HEVC_PS_H

#include "stb_hevc_bits.h"
#include "stb_hevc_tables.h"

#define STB_HEVC_MAX_SHORT_TERM_RPS 64
#define STB_HEVC_MAX_LONG_TERM_PICS 32
#define STB_HEVC_MAX_TILES 64

struct stb_hevc_scaling_list {
    stbv_u8 sl[4][6][64];
    stbv_u8 sl_dc[2][6];
};

struct stb_hevc_short_term_rps {
    int num_negative_pics;
    int num_positive_pics;
    int num_delta_pocs;
    int delta_poc[32];
    stbv_u32 used;
};

struct stb_hevc_sps {
    int id;
    int vps_id;
    int max_sub_layers;
    int profile_idc;
    int chroma_format_idc;
    int separate_colour_plane_flag;
    int width;
    int height;
    int conformance_window_flag;
    int conf_left, conf_right, conf_top, conf_bottom;
    int def_disp_window_flag;
    int def_disp_left, def_disp_right, def_disp_top, def_disp_bottom;
    int bit_depth;
    int bit_depth_chroma;
    int log2_max_poc_lsb;
    int log2_min_cb_size;
    int log2_diff_max_min_coding_block_size;
    int log2_ctb_size;
    int log2_min_tb_size;
    int log2_diff_max_min_transform_block_size;
    int log2_max_trafo_size;
    int max_transform_hierarchy_depth_inter;
    int max_transform_hierarchy_depth_intra;
    int scaling_list_enabled;
    struct stb_hevc_scaling_list scaling_list;
    int amp_enabled;
    int sao_enabled;
    int pcm_enabled;
    int pcm_loop_filter_disabled;
    int pcm_bit_depth;
    int pcm_bit_depth_chroma;
    int pcm_log2_min;
    int pcm_log2_max;
    int nb_st_rps;
    struct stb_hevc_short_term_rps st_rps[STB_HEVC_MAX_SHORT_TERM_RPS];
    int long_term_ref_pics_present;
    int temporal_mvp_enabled;
    int strong_intra_smoothing_enabled;
    int vui_present;
    int video_signal_type_present_flag;
    int video_full_range_flag;
    int colour_description_present_flag;
    int colour_primaries;
    int transfer_characteristics;
    int matrix_coeffs;
    int range_extension;
    int transform_skip_rotation_enabled;
    int transform_skip_context_enabled;
    int implicit_rdpcm_enabled;
    int explicit_rdpcm_enabled;
    int extended_precision_processing;
    int intra_smoothing_disabled;
    int high_precision_offsets_enabled;
    int persistent_rice_adaptation_enabled;
    int cabac_bypass_alignment_enabled;
    int multilayer_extension;
    int sps_3d_extension;
    int scc_extension;
    int curr_pic_ref_enabled;
    int palette_mode_enabled;
    int motion_vector_resolution_control_idc;
    int intra_boundary_filtering_disabled;

    /* derived */
    int ctb_width;
    int ctb_height;
    int ctb_size;
    int min_cb_width;
    int min_cb_height;
    int min_tb_width;
    int min_tb_height;
    int min_pu_width;
    int min_pu_height;
    int log2_min_pu_size;
    int tb_mask;
    int qp_bd_offset;
    int hshift[3];
    int vshift[3];
};

struct stb_hevc_pps {
    int pps_id;
    int sps_id;
    int dependent_slice_segments_enabled_flag;
    int output_flag_present_flag;
    int num_extra_slice_header_bits;
    int sign_data_hiding_flag;
    int cabac_init_present_flag;
    int num_ref_idx_l0_default_active;
    int num_ref_idx_l1_default_active;
    int pic_init_qp_minus26;
    int constrained_intra_pred_flag;
    int transform_skip_enabled_flag;
    int cu_qp_delta_enabled_flag;
    int diff_cu_qp_delta_depth;
    int cb_qp_offset;
    int cr_qp_offset;
    int pic_slice_level_chroma_qp_offsets_present_flag;
    int weighted_pred_flag;
    int weighted_bipred_flag;
    int transquant_bypass_enable_flag;
    int tiles_enabled_flag;
    int entropy_coding_sync_enabled_flag;
    int num_tile_columns;
    int num_tile_rows;
    int uniform_spacing_flag;
    int loop_filter_across_tiles_enabled_flag;
    int column_width[STB_HEVC_MAX_TILES];
    int row_height[STB_HEVC_MAX_TILES];
    int seq_loop_filter_across_slices_enabled_flag;
    int deblocking_filter_control_present_flag;
    int deblocking_filter_override_enabled_flag;
    int disable_dbf;
    int beta_offset;
    int tc_offset;
    int scaling_list_data_present_flag;
    struct stb_hevc_scaling_list scaling_list;
    int lists_modification_present_flag;
    int log2_parallel_merge_level;
    int slice_header_extension_present_flag;
    int pps_extension_present_flag;
    int pps_range_extensions_flag;
    int pps_multilayer_extension_flag;
    int pps_3d_extension_flag;
    int pps_scc_extension_flag;
    int log2_max_transform_skip_block_size;
    int cross_component_prediction_enabled_flag;
    int chroma_qp_offset_list_enabled_flag;
    int diff_cu_chroma_qp_offset_depth;
    int chroma_qp_offset_list_len_minus1;
    int cb_qp_offset_list[6];
    int cr_qp_offset_list[6];
    int log2_sao_offset_scale_luma;
    int log2_sao_offset_scale_chroma;
    int pps_slice_act_qp_offsets_present_flag;
    int pps_curr_pic_ref_enabled_flag;
    int residual_adaptive_colour_transform_enabled_flag;

    /* derived tile mapping */
    int mapping_ready;
    int *ctb_addr_rs_to_ts;
    int *ctb_addr_ts_to_rs;
    int *tile_id;
    int *col_idxX;
};

static void stb_hevc_set_default_scaling_list(struct stb_hevc_scaling_list *sl)
{
    int matrix_id;
    int i;
    for (matrix_id = 0; matrix_id < 6; matrix_id++) {
        for (i = 0; i < 16; i++)
            sl->sl[0][matrix_id][i] = 16;
        sl->sl_dc[0][matrix_id] = 16;
        sl->sl_dc[1][matrix_id] = 16;
    }
    for (i = 0; i < 3; i++) {
        int m;
        for (m = 0; m < 6; m++) {
            const stbv_u8 *src = (m < 3) ? stb_hevc_default_scaling_list_intra
                                         : stb_hevc_default_scaling_list_inter;
            int j;
            for (j = 0; j < 64; j++)
                sl->sl[i + 1][m][j] = src[j];
        }
    }
    /* matrix ids 0..2 intra, 3..5 inter for sizes 1..3 already copied. */
    for (i = 0; i < 2; i++) {
        int m;
        for (m = 0; m < 6; m++)
            sl->sl_dc[i][m] = 16;
    }
}

static int stb_hevc_parse_scaling_list_data(struct stb_av1_getbits *gb,
                                            struct stb_hevc_scaling_list *sl,
                                            int chroma_format_idc)
{
    int size_id, matrix_id, i;
    for (size_id = 0; size_id < 4; size_id++) {
        for (matrix_id = 0; matrix_id < 6;
             matrix_id += (size_id == 3) ? 3 : 1) {
            int pred_mode = (int)stb_av1_get_bit(gb);
            if (!pred_mode) {
                unsigned int delta = (unsigned int)stb_hevc_gb_ue(gb);
                if (gb->error)
                    return -1;
                if (delta) {
                    delta *= (unsigned int)((size_id == 3) ? 3 : 1);
                    if ((unsigned int)matrix_id < delta)
                        return -1;
                    {
                        int len = size_id > 0 ? 64 : 16;
                        int srcm = matrix_id - (int)delta;
                        for (i = 0; i < len; i++)
                            sl->sl[size_id][matrix_id][i] =
                                sl->sl[size_id][srcm][i];
                        if (size_id > 1)
                            sl->sl_dc[size_id - 2][matrix_id] =
                                sl->sl_dc[size_id - 2][srcm];
                    }
                }
            } else {
                int next_coef = 8;
                int coef_num = 1 << (4 + (size_id << 1));
                if (coef_num > 64)
                    coef_num = 64;
                if (size_id > 1) {
                    int v = stb_hevc_gb_se(gb);
                    if (gb->error || v < -7 || v > 247)
                        return -1;
                    sl->sl_dc[size_id - 2][matrix_id] = (stbv_u8)(v + 8);
                    next_coef = v + 8;
                }
                for (i = 0; i < coef_num; i++) {
                    int pos;
                    int delta_coef = stb_hevc_gb_se(gb);
                    if (gb->error)
                        return -1;
                    if (size_id == 0)
                        pos = 4 * stb_hevc_diag_scan4x4_y[i] +
                              stb_hevc_diag_scan4x4_x[i];
                    else
                        pos = 8 * stb_hevc_diag_scan8x8_y[i] +
                              stb_hevc_diag_scan8x8_x[i];
                    next_coef = (next_coef + 256 + delta_coef) % 256;
                    sl->sl[size_id][matrix_id][pos] = (stbv_u8)next_coef;
                }
            }
        }
    }
    if (chroma_format_idc == 3) {
        for (i = 0; i < 64; i++) {
            sl->sl[3][1][i] = sl->sl[2][1][i];
            sl->sl[3][2][i] = sl->sl[2][2][i];
            sl->sl[3][4][i] = sl->sl[2][4][i];
            sl->sl[3][5][i] = sl->sl[2][5][i];
        }
        sl->sl_dc[1][1] = sl->sl_dc[0][1];
        sl->sl_dc[1][2] = sl->sl_dc[0][2];
        sl->sl_dc[1][4] = sl->sl_dc[0][4];
        sl->sl_dc[1][5] = sl->sl_dc[0][5];
    }
    return gb->error ? -1 : 0;
}

static int stb_hevc_skip_short_term_rps(struct stb_av1_getbits *gb,
                                        struct stb_hevc_sps *sps, int idx,
                                        int is_slice_header)
{
    struct stb_hevc_short_term_rps *rps = &sps->st_rps[idx];
    int rps_predict = 0;
    int i;
    int k = 0;
    int k0 = 0;
    stbv_u8 used[32];
    int delta_rps;
    int delta_rps_sign;
    int abs_delta_rps;

    for (i = 0; i < 32; i++)
        used[i] = 0;
    rps->used = 0;
    rps->num_negative_pics = 0;
    rps->num_positive_pics = 0;
    rps->num_delta_pocs = 0;

    if (idx > 0)
        rps_predict = (int)stb_av1_get_bit(gb);
    if (rps_predict) {
        struct stb_hevc_short_term_rps *ridx = &sps->st_rps[idx - 1];
        int delta_idx = 0;
        if (is_slice_header) {
            delta_idx = stb_hevc_gb_ue(gb) + 1;
            if (gb->error || delta_idx > sps->nb_st_rps)
                return -1;
            ridx = &sps->st_rps[sps->nb_st_rps - delta_idx];
        }
        rps->used = 0;
        delta_rps_sign = (int)stb_av1_get_bit(gb);
        abs_delta_rps = stb_hevc_gb_ue(gb) + 1;
        if (gb->error || abs_delta_rps > 32768)
            return -1;
        delta_rps = (1 - (delta_rps_sign << 1)) * abs_delta_rps;
        for (i = 0; i <= ridx->num_delta_pocs; i++) {
            int u = (int)stb_av1_get_bit(gb);
            int use_delta = 0;
            if (!u)
                use_delta = (int)stb_av1_get_bit(gb);
            if (u || use_delta) {
                int delta_poc;
                if (i < ridx->num_delta_pocs)
                    delta_poc = delta_rps + ridx->delta_poc[i];
                else
                    delta_poc = delta_rps;
                if (k >= 32)
                    return -1;
                rps->delta_poc[k] = delta_poc;
                used[k] = (stbv_u8)u;
                if (delta_poc < 0)
                    k0++;
                k++;
            }
        }
        rps->num_delta_pocs = k;
        rps->num_negative_pics = k0;
        rps->num_positive_pics = k - k0;
        for (i = 0; i < k; i++) {
            if (used[i])
                rps->used |= ((stbv_u32)1) << i;
        }
    } else {
        int nb_negative = stb_hevc_gb_ue(gb);
        int nb_positive = stb_hevc_gb_ue(gb);
        if (gb->error || nb_negative >= 16 || nb_positive >= 16)
            return -1;
        rps->num_negative_pics = nb_negative;
        rps->num_positive_pics = nb_positive;
        rps->num_delta_pocs = nb_negative + nb_positive;
        for (i = 0; i < rps->num_delta_pocs; i++) {
            int delta_poc = stb_hevc_gb_ue(gb) + 1;
            int u = (int)stb_av1_get_bit(gb);
            if (gb->error || delta_poc < 1 || delta_poc > 32768)
                return -1;
            (void)delta_poc;
            if (u)
                rps->used |= ((stbv_u32)1) << i;
        }
    }
    return gb->error ? -1 : 0;
}

static void stb_hevc_skip_profile_tier_level_profile(struct stb_av1_getbits *gb)
{
    int i;
    int profile_space = (int)stb_av1_get_bits(gb, 2);
    int profile_idc;
    int compat[32];
    (void)profile_space;
    stb_av1_get_bit(gb); /* tier_flag */
    profile_idc = (int)stb_av1_get_bits(gb, 5);
    for (i = 0; i < 32; i++) {
        compat[i] = (int)stb_av1_get_bit(gb);
        if (profile_idc == 0 && i > 0 && compat[i])
            profile_idc = i;
    }
    stb_av1_get_bit(gb); /* progressive_source_flag */
    stb_av1_get_bit(gb); /* interlaced_source_flag */
    stb_av1_get_bit(gb); /* non_packed_constraint_flag */
    stb_av1_get_bit(gb); /* frame_only_constraint_flag */

    {
        int check4_10 = (profile_idc == 4 || compat[4] ||
                         profile_idc == 5 || compat[5] ||
                         profile_idc == 6 || compat[6] ||
                         profile_idc == 7 || compat[7] ||
                         profile_idc == 8 || compat[8] ||
                         profile_idc == 9 || compat[9] ||
                         profile_idc == 10 || compat[10]);
        int check2 = (profile_idc == 2 || compat[2]);
        if (check4_10) {
            int j;
            for (j = 0; j < 9; j++)
                stb_av1_get_bit(gb);
            if (profile_idc == 5 || compat[5] ||
                profile_idc == 9 || compat[9] ||
                profile_idc == 10 || compat[10]) {
                stb_av1_get_bit(gb);
                stb_av1_get_bits(gb, 32);
                stb_av1_get_bit(gb);
            } else {
                stb_av1_get_bits(gb, 32);
                stb_av1_get_bits(gb, 2);
            }
        } else if (check2) {
            stb_av1_get_bits(gb, 7);
            stb_av1_get_bit(gb);
            stb_av1_get_bits(gb, 32);
            stb_av1_get_bits(gb, 3);
        } else {
            stb_av1_get_bits(gb, 32);
            stb_av1_get_bits(gb, 11);
        }
        if (profile_idc == 1 || compat[1] ||
            profile_idc == 2 || compat[2] ||
            profile_idc == 3 || compat[3] ||
            profile_idc == 4 || compat[4] ||
            profile_idc == 5 || compat[5] ||
            profile_idc == 9 || compat[9])
            stb_av1_get_bit(gb);
        else
            stb_av1_get_bit(gb);
    }
}

static void stb_hevc_parse_ptl(struct stb_av1_getbits *gb,
                               int profile_present, int max_sub_layers)
{
    int i;
    stbv_u8 sub_profile[8];
    stbv_u8 sub_level[8];
    if (profile_present)
        stb_hevc_skip_profile_tier_level_profile(gb);
    stb_av1_get_bits(gb, 8); /* general_level_idc */
    for (i = 0; i < 8; i++) {
        sub_profile[i] = 0;
        sub_level[i] = 0;
    }
    for (i = 0; i < max_sub_layers - 1; i++) {
        sub_profile[i] = (stbv_u8)stb_av1_get_bit(gb);
        sub_level[i] = (stbv_u8)stb_av1_get_bit(gb);
    }
    if (max_sub_layers - 1 > 0) {
        for (i = max_sub_layers - 1; i < 8; i++)
            stb_av1_get_bits(gb, 2);
    }
    for (i = 0; i < max_sub_layers - 1; i++) {
        if (sub_profile[i])
            stb_hevc_skip_profile_tier_level_profile(gb);
        if (sub_level[i])
            stb_av1_get_bits(gb, 8);
    }
}

static void stb_hevc_skip_hrd(struct stb_av1_getbits *gb, int common_present,
                              int max_sub_layers)
{
    int nal_hrd = 0, vcl_hrd = 0, sub_pic = 0;
    int cpb_cnt[8];
    int i;
    for (i = 0; i < 8; i++)
        cpb_cnt[i] = 0;
    if (common_present) {
        nal_hrd = (int)stb_av1_get_bit(gb);
        vcl_hrd = (int)stb_av1_get_bit(gb);
        if (nal_hrd || vcl_hrd) {
            sub_pic = (int)stb_av1_get_bit(gb);
            if (sub_pic) {
                stb_av1_get_bits(gb, 8);
                stb_av1_get_bits(gb, 5);
                stb_av1_get_bit(gb);
                stb_av1_get_bits(gb, 5);
            }
            stb_av1_get_bits(gb, 4);
            stb_av1_get_bits(gb, 4);
            if (sub_pic)
                stb_av1_get_bits(gb, 4);
            stb_av1_get_bits(gb, 5);
            stb_av1_get_bits(gb, 5);
            stb_av1_get_bits(gb, 5);
        }
    }
    for (i = 0; i < max_sub_layers; i++) {
        int fixed_general = (int)stb_av1_get_bit(gb);
        int fixed_within = 0;
        int low_delay = 0;
        int cpb;
        if (!fixed_general)
            fixed_within = (int)stb_av1_get_bit(gb);
        if (fixed_within || fixed_general) {
            (void)stb_hevc_gb_ue(gb);
        } else {
            low_delay = (int)stb_av1_get_bit(gb);
        }
        if (!low_delay) {
            cpb_cnt[i] = stb_hevc_gb_ue(gb);
            if (gb->error || cpb_cnt[i] > 31)
                return;
        }
        cpb = cpb_cnt[i] + 1;
        if (nal_hrd) {
            int j;
            for (j = 0; j < cpb; j++) {
                (void)stb_hevc_gb_ue(gb);
                (void)stb_hevc_gb_ue(gb);
                if (sub_pic) {
                    (void)stb_hevc_gb_ue(gb);
                    (void)stb_hevc_gb_ue(gb);
                }
                stb_av1_get_bit(gb);
            }
        }
        if (vcl_hrd) {
            int j;
            for (j = 0; j < cpb; j++) {
                (void)stb_hevc_gb_ue(gb);
                (void)stb_hevc_gb_ue(gb);
                if (sub_pic) {
                    (void)stb_hevc_gb_ue(gb);
                    (void)stb_hevc_gb_ue(gb);
                }
                stb_av1_get_bit(gb);
            }
        }
    }
}

static void stb_hevc_parse_vui(struct stb_av1_getbits *gb,
                               struct stb_hevc_sps *sps)
{
    int aspect_present, overscan_present, chroma_loc_present;
    aspect_present = (int)stb_av1_get_bit(gb);
    if (aspect_present) {
        int idc = (int)stb_av1_get_bits(gb, 8);
        if (idc == 255) {
            stb_av1_get_bits(gb, 16);
            stb_av1_get_bits(gb, 16);
        }
    }
    overscan_present = (int)stb_av1_get_bit(gb);
    if (overscan_present)
        stb_av1_get_bit(gb);
    sps->video_signal_type_present_flag = (int)stb_av1_get_bit(gb);
    if (sps->video_signal_type_present_flag) {
        stb_av1_get_bits(gb, 3); /* video_format */
        sps->video_full_range_flag = (int)stb_av1_get_bit(gb);
        sps->colour_description_present_flag = (int)stb_av1_get_bit(gb);
        if (sps->colour_description_present_flag) {
            sps->colour_primaries = (int)stb_av1_get_bits(gb, 8);
            sps->transfer_characteristics = (int)stb_av1_get_bits(gb, 8);
            sps->matrix_coeffs = (int)stb_av1_get_bits(gb, 8);
        }
    }
    chroma_loc_present = (int)stb_av1_get_bit(gb);
    if (chroma_loc_present) {
        (void)stb_hevc_gb_ue(gb);
        (void)stb_hevc_gb_ue(gb);
    }
    stb_av1_get_bit(gb); /* neutral_chroma_indication_flag */
    stb_av1_get_bit(gb); /* field_seq_flag */
    stb_av1_get_bit(gb); /* frame_field_info_present_flag */
    sps->def_disp_window_flag = (int)stb_av1_get_bit(gb);
    if (sps->def_disp_window_flag) {
        int hmult = (sps->chroma_format_idc == 1 || sps->chroma_format_idc == 2) ? 2 : 1;
        int vmult = (sps->chroma_format_idc == 1) ? 2 : 1;
        sps->def_disp_left = stb_hevc_gb_ue(gb) * hmult;
        sps->def_disp_right = stb_hevc_gb_ue(gb) * hmult;
        sps->def_disp_top = stb_hevc_gb_ue(gb) * vmult;
        sps->def_disp_bottom = stb_hevc_gb_ue(gb) * vmult;
    }
    if (stb_av1_get_bit(gb)) { /* vui_timing_info_present_flag */
        stb_av1_get_bits(gb, 32);
        stb_av1_get_bits(gb, 32);
        if (stb_av1_get_bit(gb))
            (void)stb_hevc_gb_ue(gb);
        if (stb_av1_get_bit(gb)) /* vui_hrd_parameters_present_flag */
            stb_hevc_skip_hrd(gb, 1, sps->max_sub_layers);
    }
    if (stb_av1_get_bit(gb)) { /* bitstream_restriction_flag */
        stb_av1_get_bit(gb);
        stb_av1_get_bit(gb);
        stb_av1_get_bit(gb);
        (void)stb_hevc_gb_ue(gb);
        (void)stb_hevc_gb_ue(gb);
        (void)stb_hevc_gb_ue(gb);
        (void)stb_hevc_gb_ue(gb);
        (void)stb_hevc_gb_ue(gb);
    }
}

static int stb_hevc_parse_sps(struct stb_hevc_sps *sps,
                              struct stb_av1_getbits *gb)
{
    int i;
    int start;
    int vps_id;
    int max_sub_layers;
    memset(sps, 0, sizeof(*sps));
    vps_id = (int)stb_av1_get_bits(gb, 4);
    sps->vps_id = vps_id;
    max_sub_layers = (int)stb_av1_get_bits(gb, 3) + 1;
    sps->max_sub_layers = max_sub_layers;
    if (max_sub_layers > 7)
        return -1;
    stb_av1_get_bit(gb); /* temporal_id_nesting_flag */
    {
        int save_profile_idc;
        /* Need profile_idc out of PT level parser for PPS extension checks. */
        save_profile_idc = 0;
        /* parse_ptl with profile_present=1: capture profile idc separately */
        {
            struct stb_av1_getbits tmp = *gb;
            int profile_space = (int)stb_av1_get_bits(&tmp, 2);
            int tier = (int)stb_av1_get_bit(&tmp);
            int pidc = (int)stb_av1_get_bits(&tmp, 5);
            int compat[32];
            int k;
            (void)profile_space;
            (void)tier;
            for (k = 0; k < 32; k++) {
                compat[k] = (int)stb_av1_get_bit(&tmp);
                if (pidc == 0 && k > 0 && compat[k])
                    pidc = k;
            }
            save_profile_idc = pidc;
        }
        sps->profile_idc = save_profile_idc;
        stb_hevc_parse_ptl(gb, 1, max_sub_layers);
    }
    sps->id = stb_hevc_gb_ue(gb);
    if (gb->error || sps->id < 0 || sps->id >= 16)
        return -1;
    sps->chroma_format_idc = stb_hevc_gb_ue(gb);
    if (gb->error || sps->chroma_format_idc > 3)
        return -1;
    if (sps->chroma_format_idc == 3)
        sps->separate_colour_plane_flag = (int)stb_av1_get_bit(gb);
    if (sps->separate_colour_plane_flag)
        sps->chroma_format_idc = 0;
    sps->width = stb_hevc_gb_ue(gb);
    sps->height = stb_hevc_gb_ue(gb);
    if (gb->error || sps->width <= 0 || sps->height <= 0 ||
        sps->width > 16888 || sps->height > 16888)
        return -1;
    sps->conformance_window_flag = (int)stb_av1_get_bit(gb);
    if (sps->conformance_window_flag) {
        int hmult = (sps->chroma_format_idc == 1 || sps->chroma_format_idc == 2) ? 2 : 1;
        int vmult = (sps->chroma_format_idc == 1) ? 2 : 1;
        sps->conf_left = stb_hevc_gb_ue(gb) * hmult;
        sps->conf_right = stb_hevc_gb_ue(gb) * hmult;
        sps->conf_top = stb_hevc_gb_ue(gb) * vmult;
        sps->conf_bottom = stb_hevc_gb_ue(gb) * vmult;
        if (gb->error || sps->conf_left < 0 || sps->conf_right < 0 ||
            sps->conf_top < 0 || sps->conf_bottom < 0 ||
            sps->width <= sps->conf_left + sps->conf_right ||
            sps->height <= sps->conf_top + sps->conf_bottom)
            return -1;
    }
    sps->bit_depth = stb_hevc_gb_ue(gb) + 8;
    sps->bit_depth_chroma = stb_hevc_gb_ue(gb) + 8;
    if (gb->error || sps->bit_depth < 8 || sps->bit_depth > 16 ||
        sps->bit_depth_chroma < 8 || sps->bit_depth_chroma > 16)
        return -1;
    if (sps->chroma_format_idc &&
        sps->bit_depth != sps->bit_depth_chroma)
        return -1;
    sps->log2_max_poc_lsb = stb_hevc_gb_ue(gb) + 4;
    if (gb->error || sps->log2_max_poc_lsb > 16)
        return -1;
    if (stb_av1_get_bit(gb)) { /* sub_layer_ordering_info_present_flag */
        start = 0;
    } else {
        start = max_sub_layers - 1;
    }
    for (i = start; i < max_sub_layers; i++) {
        int a = stb_hevc_gb_ue(gb);
        int b = stb_hevc_gb_ue(gb);
        int c = stb_hevc_gb_ue(gb);
        (void)a; (void)b; (void)c;
        if (gb->error)
            return -1;
    }
    sps->log2_min_cb_size = stb_hevc_gb_ue(gb) + 3;
    sps->log2_diff_max_min_coding_block_size = stb_hevc_gb_ue(gb);
    sps->log2_min_tb_size = stb_hevc_gb_ue(gb) + 2;
    sps->log2_diff_max_min_transform_block_size = stb_hevc_gb_ue(gb);
    sps->log2_max_trafo_size = sps->log2_diff_max_min_transform_block_size +
                               sps->log2_min_tb_size;
    if (gb->error || sps->log2_min_cb_size < 3 || sps->log2_min_cb_size > 30 ||
        sps->log2_diff_max_min_coding_block_size < 0 ||
        sps->log2_diff_max_min_coding_block_size > 30 ||
        sps->log2_min_tb_size < 2 ||
        sps->log2_min_tb_size >= sps->log2_min_cb_size ||
        sps->log2_diff_max_min_transform_block_size < 0 ||
        sps->log2_diff_max_min_transform_block_size > 30)
        return -1;
    sps->max_transform_hierarchy_depth_inter = stb_hevc_gb_ue(gb);
    sps->max_transform_hierarchy_depth_intra = stb_hevc_gb_ue(gb);
    if (gb->error)
        return -1;
    sps->scaling_list_enabled = (int)stb_av1_get_bit(gb);
    if (sps->scaling_list_enabled) {
        stb_hevc_set_default_scaling_list(&sps->scaling_list);
        if (stb_av1_get_bit(gb)) {
            if (stb_hevc_parse_scaling_list_data(gb, &sps->scaling_list,
                                                 sps->chroma_format_idc) < 0)
                return -1;
        }
    }
    sps->amp_enabled = (int)stb_av1_get_bit(gb);
    sps->sao_enabled = (int)stb_av1_get_bit(gb);
    sps->pcm_enabled = (int)stb_av1_get_bit(gb);
    if (sps->pcm_enabled) {
        sps->pcm_bit_depth = (int)stb_av1_get_bits(gb, 4) + 1;
        sps->pcm_bit_depth_chroma = (int)stb_av1_get_bits(gb, 4) + 1;
        sps->pcm_log2_min = stb_hevc_gb_ue(gb) + 3;
        sps->pcm_log2_max = sps->pcm_log2_min + stb_hevc_gb_ue(gb);
        if (gb->error || sps->pcm_bit_depth > sps->bit_depth ||
            sps->pcm_bit_depth_chroma > sps->bit_depth_chroma)
            return -1;
        sps->pcm_loop_filter_disabled = (int)stb_av1_get_bit(gb);
    }
    sps->nb_st_rps = stb_hevc_gb_ue(gb);
    if (gb->error || sps->nb_st_rps < 0 ||
        sps->nb_st_rps > STB_HEVC_MAX_SHORT_TERM_RPS)
        return -1;
    for (i = 0; i < sps->nb_st_rps; i++) {
        if (stb_hevc_skip_short_term_rps(gb, sps, i, 0) < 0)
            return -1;
    }
    sps->long_term_ref_pics_present = (int)stb_av1_get_bit(gb);
    if (sps->long_term_ref_pics_present) {
        int n = stb_hevc_gb_ue(gb);
        if (gb->error || n > STB_HEVC_MAX_LONG_TERM_PICS)
            return -1;
        for (i = 0; i < n; i++) {
            stb_av1_get_bits(gb, sps->log2_max_poc_lsb);
            stb_av1_get_bit(gb);
        }
    }
    sps->temporal_mvp_enabled = (int)stb_av1_get_bit(gb);
    sps->strong_intra_smoothing_enabled = (int)stb_av1_get_bit(gb);
    sps->vui_present = (int)stb_av1_get_bit(gb);
    if (sps->vui_present)
        stb_hevc_parse_vui(gb, sps);
    if (stb_av1_get_bit(gb)) { /* extension_present_flag */
        int range_ext = (int)stb_av1_get_bit(gb);
        int multilayer_ext = (int)stb_av1_get_bit(gb);
        int ext3d = (int)stb_av1_get_bit(gb);
        int scc_ext = (int)stb_av1_get_bit(gb);
        stb_av1_get_bits(gb, 4);
        if (range_ext) {
            sps->range_extension = 1;
            sps->transform_skip_rotation_enabled = (int)stb_av1_get_bit(gb);
            sps->transform_skip_context_enabled = (int)stb_av1_get_bit(gb);
            sps->implicit_rdpcm_enabled = (int)stb_av1_get_bit(gb);
            sps->explicit_rdpcm_enabled = (int)stb_av1_get_bit(gb);
            sps->extended_precision_processing = (int)stb_av1_get_bit(gb);
            sps->intra_smoothing_disabled = (int)stb_av1_get_bit(gb);
            sps->high_precision_offsets_enabled = (int)stb_av1_get_bit(gb);
            sps->persistent_rice_adaptation_enabled = (int)stb_av1_get_bit(gb);
            sps->cabac_bypass_alignment_enabled = (int)stb_av1_get_bit(gb);
        }
        if (multilayer_ext) {
            sps->multilayer_extension = 1;
            stb_av1_get_bit(gb);
        }
        if (ext3d) {
            int k;
            sps->sps_3d_extension = 1;
            for (k = 0; k <= 1; k++) {
                stb_av1_get_bit(gb);
                stb_av1_get_bit(gb);
                if (k == 0) {
                    (void)stb_hevc_gb_ue(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                } else {
                    stb_av1_get_bit(gb);
                    (void)stb_hevc_gb_ue(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                    stb_av1_get_bit(gb);
                }
            }
        }
        if (scc_ext) {
            int palette_present = 0;
            int num_init = 0;
            int comps, comp;
            sps->scc_extension = 1;
            sps->curr_pic_ref_enabled = (int)stb_av1_get_bit(gb);
            sps->palette_mode_enabled = (int)stb_av1_get_bit(gb);
            if (sps->palette_mode_enabled) {
                (void)stb_hevc_gb_ue(gb);
                (void)stb_hevc_gb_ue(gb);
                palette_present = (int)stb_av1_get_bit(gb);
                if (palette_present) {
                    num_init = stb_hevc_gb_ue(gb) + 1;
                    comps = sps->chroma_format_idc ? 3 : 1;
                    for (comp = 0; comp < comps; comp++) {
                        int bd = comp ? sps->bit_depth_chroma : sps->bit_depth;
                        int j;
                        for (j = 0; j < num_init; j++)
                            stb_av1_get_bits(gb, bd);
                    }
                }
            }
            sps->motion_vector_resolution_control_idc = (int)stb_av1_get_bits(gb, 2);
            sps->intra_boundary_filtering_disabled = (int)stb_av1_get_bit(gb);
        }
    }
    if (gb->error || gb->ptr > gb->ptr_end)
        return -1;
    if (sps->log2_min_cb_size < 3 || sps->log2_min_cb_size > 30)
        return -1;
    sps->log2_ctb_size = sps->log2_min_cb_size +
                         sps->log2_diff_max_min_coding_block_size;
    sps->log2_min_pu_size = sps->log2_min_cb_size - 1;
    if (sps->log2_ctb_size > 6 || sps->log2_ctb_size < 4)
        return -1;
    sps->ctb_width = (sps->width + (1 << sps->log2_ctb_size) - 1) >>
                     sps->log2_ctb_size;
    sps->ctb_height = (sps->height + (1 << sps->log2_ctb_size) - 1) >>
                      sps->log2_ctb_size;
    sps->ctb_size = sps->ctb_width * sps->ctb_height;
    sps->min_cb_width = sps->width >> sps->log2_min_cb_size;
    sps->min_cb_height = sps->height >> sps->log2_min_cb_size;
    sps->min_tb_width = sps->width >> sps->log2_min_tb_size;
    sps->min_tb_height = sps->height >> sps->log2_min_tb_size;
    sps->min_pu_width = sps->width >> sps->log2_min_pu_size;
    sps->min_pu_height = sps->height >> sps->log2_min_pu_size;
    sps->tb_mask = (1 << (sps->log2_ctb_size - sps->log2_min_tb_size)) - 1;
    sps->qp_bd_offset = 6 * (sps->bit_depth - 8);
    if (sps->max_transform_hierarchy_depth_inter >
        sps->log2_ctb_size - sps->log2_min_tb_size)
        return -1;
    if (sps->max_transform_hierarchy_depth_intra >
        sps->log2_ctb_size - sps->log2_min_tb_size)
        return -1;
    if (sps->log2_max_trafo_size >
        ((sps->log2_ctb_size < 5) ? sps->log2_ctb_size : 5))
        return -1;
    sps->hshift[0] = sps->vshift[0] = 0;
    if (sps->chroma_format_idc == 0) {
        sps->hshift[1] = sps->hshift[2] = 0;
        sps->vshift[1] = sps->vshift[2] = 0;
    } else if (sps->chroma_format_idc == 1) {
        sps->hshift[1] = sps->hshift[2] = 1;
        sps->vshift[1] = sps->vshift[2] = 1;
    } else if (sps->chroma_format_idc == 2) {
        sps->hshift[1] = sps->hshift[2] = 1;
        sps->vshift[1] = sps->vshift[2] = 0;
    } else {
        sps->hshift[1] = sps->hshift[2] = 0;
        sps->vshift[1] = sps->vshift[2] = 0;
    }
    return 0;
}

static int stb_hevc_setup_pps(struct stb_hevc_pps *pps,
                              const struct stb_hevc_sps *sps)
{
    int i, j;
    int pic_area;
    int *rs_to_ts, *ts_to_rs, *tile_id, *col_idxX;
    int col_width[STB_HEVC_MAX_TILES];
    int row_height[STB_HEVC_MAX_TILES];
    int col_bd[STB_HEVC_MAX_TILES + 1];
    int row_bd[STB_HEVC_MAX_TILES + 1];

    if (pps->mapping_ready)
        return 0;
    if (pps->num_tile_columns < 1 || pps->num_tile_columns > STB_HEVC_MAX_TILES ||
        pps->num_tile_rows < 1 || pps->num_tile_rows > STB_HEVC_MAX_TILES)
        return -1;
    for (i = 0; i < pps->num_tile_columns; i++)
        col_width[i] = pps->column_width[i];
    for (i = 0; i < pps->num_tile_rows; i++)
        row_height[i] = pps->row_height[i];
    if (pps->uniform_spacing_flag) {
        for (i = 0; i < pps->num_tile_columns; i++)
            col_width[i] = ((i + 1) * sps->ctb_width) / pps->num_tile_columns -
                           (i * sps->ctb_width) / pps->num_tile_columns;
        for (i = 0; i < pps->num_tile_rows; i++)
            row_height[i] = ((i + 1) * sps->ctb_height) / pps->num_tile_rows -
                            (i * sps->ctb_height) / pps->num_tile_rows;
    }
    for (i = 0; i < pps->num_tile_columns; i++)
        pps->column_width[i] = col_width[i];
    for (i = 0; i < pps->num_tile_rows; i++)
        pps->row_height[i] = row_height[i];
    col_bd[0] = 0;
    for (i = 0; i < pps->num_tile_columns; i++)
        col_bd[i + 1] = col_bd[i] + col_width[i];
    row_bd[0] = 0;
    for (i = 0; i < pps->num_tile_rows; i++)
        row_bd[i + 1] = row_bd[i] + row_height[i];
    if (col_bd[pps->num_tile_columns] != sps->ctb_width ||
        row_bd[pps->num_tile_rows] != sps->ctb_height)
        return -1;
    pic_area = sps->ctb_width * sps->ctb_height;
    rs_to_ts = (int *)stb_avif_calloc((size_t)pic_area, sizeof(int));
    ts_to_rs = (int *)stb_avif_calloc((size_t)pic_area, sizeof(int));
    tile_id = (int *)stb_avif_calloc((size_t)pic_area, sizeof(int));
    col_idxX = (int *)stb_avif_calloc((size_t)sps->ctb_width, sizeof(int));
    if (!rs_to_ts || !ts_to_rs || !tile_id || !col_idxX) {
        if (rs_to_ts) stb_avif_free_internal(rs_to_ts);
        if (ts_to_rs) stb_avif_free_internal(ts_to_rs);
        if (tile_id) stb_avif_free_internal(tile_id);
        if (col_idxX) stb_avif_free_internal(col_idxX);
        return -1;
    }
    for (i = 0, j = 0; i < sps->ctb_width; i++) {
        while (j < pps->num_tile_columns - 1 && i >= col_bd[j + 1])
            j++;
        col_idxX[i] = j;
    }
    for (i = 0; i < pic_area; i++) {
        int tb_x = i % sps->ctb_width;
        int tb_y = i / sps->ctb_width;
        int tile_x = 0, tile_y = 0, val = 0;
        int k;
        for (k = 0; k < pps->num_tile_columns; k++) {
            if (tb_x < col_bd[k + 1]) {
                tile_x = k;
                break;
            }
        }
        for (k = 0; k < pps->num_tile_rows; k++) {
            if (tb_y < row_bd[k + 1]) {
                tile_y = k;
                break;
            }
        }
        for (k = 0; k < tile_x; k++)
            val += row_height[tile_y] * col_width[k];
        for (k = 0; k < tile_y; k++)
            val += sps->ctb_width * row_height[k];
        val += (tb_y - row_bd[tile_y]) * col_width[tile_x] +
               tb_x - col_bd[tile_x];
        rs_to_ts[i] = val;
        ts_to_rs[val] = i;
    }
    {
        int tid = 0;
        for (j = 0; j < pps->num_tile_rows; j++) {
            for (i = 0; i < pps->num_tile_columns; i++, tid++) {
                int y, x;
                for (y = row_bd[j]; y < row_bd[j + 1]; y++)
                    for (x = col_bd[i]; x < col_bd[i + 1]; x++)
                        tile_id[rs_to_ts[y * sps->ctb_width + x]] = tid;
            }
        }
    }
    pps->ctb_addr_rs_to_ts = rs_to_ts;
    pps->ctb_addr_ts_to_rs = ts_to_rs;
    pps->tile_id = tile_id;
    pps->col_idxX = col_idxX;
    pps->mapping_ready = 1;
    return 0;
}

static void stb_hevc_free_pps(struct stb_hevc_pps *pps)
{
    if (!pps) return;
    if (pps->ctb_addr_rs_to_ts) stb_avif_free_internal(pps->ctb_addr_rs_to_ts);
    if (pps->ctb_addr_ts_to_rs) stb_avif_free_internal(pps->ctb_addr_ts_to_rs);
    if (pps->tile_id) stb_avif_free_internal(pps->tile_id);
    if (pps->col_idxX) stb_avif_free_internal(pps->col_idxX);
    stb_avif_free_internal(pps);
}

static int stb_hevc_parse_pps(struct stb_hevc_pps *pps,
                              struct stb_av1_getbits *gb,
                              const struct stb_hevc_sps *sps)
{
    int i;
    memset(pps, 0, sizeof(*pps));
    pps->loop_filter_across_tiles_enabled_flag = 1;
    pps->num_tile_columns = 1;
    pps->num_tile_rows = 1;
    pps->uniform_spacing_flag = 1;
    pps->disable_dbf = 0;
    pps->beta_offset = 0;
    pps->tc_offset = 0;
    pps->log2_max_transform_skip_block_size = 2;
    pps->pps_id = stb_hevc_gb_ue(gb);
    pps->sps_id = stb_hevc_gb_ue(gb);
    if (gb->error || pps->pps_id < 0 || pps->pps_id >= 64 ||
        pps->sps_id < 0 || pps->sps_id >= 16)
        return -1;
    pps->dependent_slice_segments_enabled_flag = (int)stb_av1_get_bit(gb);
    pps->output_flag_present_flag = (int)stb_av1_get_bit(gb);
    pps->num_extra_slice_header_bits = (int)stb_av1_get_bits(gb, 3);
    pps->sign_data_hiding_flag = (int)stb_av1_get_bit(gb);
    pps->cabac_init_present_flag = (int)stb_av1_get_bit(gb);
    pps->num_ref_idx_l0_default_active = stb_hevc_gb_ue(gb) + 1;
    pps->num_ref_idx_l1_default_active = stb_hevc_gb_ue(gb) + 1;
    if (gb->error || pps->num_ref_idx_l0_default_active >= 16 ||
        pps->num_ref_idx_l1_default_active >= 16)
        return -1;
    pps->pic_init_qp_minus26 = stb_hevc_gb_se(gb);
    pps->constrained_intra_pred_flag = (int)stb_av1_get_bit(gb);
    pps->transform_skip_enabled_flag = (int)stb_av1_get_bit(gb);
    pps->cu_qp_delta_enabled_flag = (int)stb_av1_get_bit(gb);
    if (pps->cu_qp_delta_enabled_flag) {
        pps->diff_cu_qp_delta_depth = stb_hevc_gb_ue(gb);
        if (pps->diff_cu_qp_delta_depth < 0 ||
            pps->diff_cu_qp_delta_depth >
            sps->log2_diff_max_min_coding_block_size)
            return -1;
    }
    pps->cb_qp_offset = stb_hevc_gb_se(gb);
    pps->cr_qp_offset = stb_hevc_gb_se(gb);
    if (gb->error || pps->cb_qp_offset < -12 || pps->cb_qp_offset > 12 ||
        pps->cr_qp_offset < -12 || pps->cr_qp_offset > 12)
        return -1;
    pps->pic_slice_level_chroma_qp_offsets_present_flag =
        (int)stb_av1_get_bit(gb);
    pps->weighted_pred_flag = (int)stb_av1_get_bit(gb);
    pps->weighted_bipred_flag = (int)stb_av1_get_bit(gb);
    pps->transquant_bypass_enable_flag = (int)stb_av1_get_bit(gb);
    pps->tiles_enabled_flag = (int)stb_av1_get_bit(gb);
    pps->entropy_coding_sync_enabled_flag = (int)stb_av1_get_bit(gb);
    if (pps->tiles_enabled_flag) {
        int ncols = stb_hevc_gb_ue(gb) + 1;
        int nrows = stb_hevc_gb_ue(gb) + 1;
        if (gb->error || ncols < 1 || ncols > STB_HEVC_MAX_TILES ||
            nrows < 1 || nrows > STB_HEVC_MAX_TILES ||
            ncols > sps->ctb_width || nrows > sps->ctb_height)
            return -1;
        pps->num_tile_columns = ncols;
        pps->num_tile_rows = nrows;
        pps->uniform_spacing_flag = (int)stb_av1_get_bit(gb);
        if (!pps->uniform_spacing_flag) {
            int sum = 0;
            for (i = 0; i < ncols - 1; i++) {
                int w = stb_hevc_gb_ue(gb) + 1;
                if (gb->error || w < 1) return -1;
                pps->column_width[i] = w;
                sum += w;
            }
            if (sum >= sps->ctb_width)
                return -1;
            pps->column_width[ncols - 1] = sps->ctb_width - sum;
            sum = 0;
            for (i = 0; i < nrows - 1; i++) {
                int h = stb_hevc_gb_ue(gb) + 1;
                if (gb->error || h < 1) return -1;
                pps->row_height[i] = h;
                sum += h;
            }
            if (sum >= sps->ctb_height)
                return -1;
            pps->row_height[nrows - 1] = sps->ctb_height - sum;
        }
        pps->loop_filter_across_tiles_enabled_flag = (int)stb_av1_get_bit(gb);
    } else {
        pps->uniform_spacing_flag = 1;
        pps->column_width[0] = sps->ctb_width;
        pps->row_height[0] = sps->ctb_height;
    }
    pps->seq_loop_filter_across_slices_enabled_flag = (int)stb_av1_get_bit(gb);
    pps->deblocking_filter_control_present_flag = (int)stb_av1_get_bit(gb);
    if (pps->deblocking_filter_control_present_flag) {
        pps->deblocking_filter_override_enabled_flag = (int)stb_av1_get_bit(gb);
        pps->disable_dbf = (int)stb_av1_get_bit(gb);
        if (!pps->disable_dbf) {
            int beta_div2 = stb_hevc_gb_se(gb);
            int tc_div2 = stb_hevc_gb_se(gb);
            if (gb->error || beta_div2 < -6 || beta_div2 > 6 ||
                tc_div2 < -6 || tc_div2 > 6)
                return -1;
            pps->beta_offset = 2 * beta_div2;
            pps->tc_offset = 2 * tc_div2;
        }
    }
    pps->scaling_list_data_present_flag = (int)stb_av1_get_bit(gb);
    if (pps->scaling_list_data_present_flag) {
        stb_hevc_set_default_scaling_list(&pps->scaling_list);
        if (stb_hevc_parse_scaling_list_data(gb, &pps->scaling_list,
                                             sps->chroma_format_idc) < 0)
            return -1;
    }
    pps->lists_modification_present_flag = (int)stb_av1_get_bit(gb);
    pps->log2_parallel_merge_level = stb_hevc_gb_ue(gb) + 2;
    if (gb->error || pps->log2_parallel_merge_level > sps->log2_ctb_size + 2)
        return -1;
    pps->slice_header_extension_present_flag = (int)stb_av1_get_bit(gb);
    pps->pps_extension_present_flag = (int)stb_av1_get_bit(gb);
    if (pps->pps_extension_present_flag) {
        pps->pps_range_extensions_flag = (int)stb_av1_get_bit(gb);
        pps->pps_multilayer_extension_flag = (int)stb_av1_get_bit(gb);
        pps->pps_3d_extension_flag = (int)stb_av1_get_bit(gb);
        pps->pps_scc_extension_flag = (int)stb_av1_get_bit(gb);
        stb_av1_get_bits(gb, 4);
        if (sps->profile_idc >= 4 && pps->pps_range_extensions_flag) {
            if (pps->transform_skip_enabled_flag)
                pps->log2_max_transform_skip_block_size =
                    stb_hevc_gb_ue(gb) + 2;
            pps->cross_component_prediction_enabled_flag =
                (int)stb_av1_get_bit(gb);
            pps->chroma_qp_offset_list_enabled_flag =
                (int)stb_av1_get_bit(gb);
            if (pps->chroma_qp_offset_list_enabled_flag) {
                pps->diff_cu_chroma_qp_offset_depth = stb_hevc_gb_ue(gb);
                pps->chroma_qp_offset_list_len_minus1 = stb_hevc_gb_ue(gb);
                if (gb->error ||
                    pps->chroma_qp_offset_list_len_minus1 > 5)
                    return -1;
                for (i = 0; i <= pps->chroma_qp_offset_list_len_minus1; i++) {
                    pps->cb_qp_offset_list[i] = stb_hevc_gb_se(gb);
                    pps->cr_qp_offset_list[i] = stb_hevc_gb_se(gb);
                    if (gb->error ||
                        pps->cb_qp_offset_list[i] < -12 ||
                        pps->cb_qp_offset_list[i] > 12 ||
                        pps->cr_qp_offset_list[i] < -12 ||
                        pps->cr_qp_offset_list[i] > 12)
                        return -1;
                }
            }
            pps->log2_sao_offset_scale_luma = stb_hevc_gb_ue(gb);
            pps->log2_sao_offset_scale_chroma = stb_hevc_gb_ue(gb);
            if (gb->error ||
                pps->log2_sao_offset_scale_luma >
                    (sps->bit_depth > 10 ? sps->bit_depth - 10 : 0) ||
                pps->log2_sao_offset_scale_chroma >
                    (sps->bit_depth_chroma > 10 ? sps->bit_depth_chroma - 10 : 0))
                return -1;
        }
        if (pps->pps_multilayer_extension_flag)
            return -1; /* not needed for HEIC still images */
        if (pps->pps_3d_extension_flag)
            return -1;
        if (pps->pps_scc_extension_flag) {
            pps->pps_curr_pic_ref_enabled_flag = (int)stb_av1_get_bit(gb);
            pps->residual_adaptive_colour_transform_enabled_flag =
                (int)stb_av1_get_bit(gb);
            if (pps->residual_adaptive_colour_transform_enabled_flag) {
                pps->pps_slice_act_qp_offsets_present_flag =
                    (int)stb_av1_get_bit(gb);
                (void)stb_hevc_gb_se(gb);
                (void)stb_hevc_gb_se(gb);
                (void)stb_hevc_gb_se(gb);
                if (gb->error)
                    return -1;
            }
            if (stb_av1_get_bit(gb)) { /* pps_palette_predictor_initializers_present_flag */
                int n = stb_hevc_gb_ue(gb) + 1;
                int mono = (int)stb_av1_get_bit(gb);
                if (gb->error)
                    return -1;
                if (n > 0) {
                    int comps = mono ? 1 : (sps->chroma_format_idc ? 3 : 1);
                    int comp;
                    for (comp = 0; comp < comps; comp++) {
                        int bd = comp ? sps->bit_depth_chroma : sps->bit_depth;
                        int j;
                        for (j = 0; j < n; j++)
                            stb_av1_get_bits(gb, bd);
                    }
                }
            }
        }
    }
    if (gb->error || gb->ptr > gb->ptr_end)
        return -1;
    if (stb_hevc_setup_pps(pps, sps) < 0)
        return -1;
    return 0;
}

#endif /* STB_HEVC_PS_H */
