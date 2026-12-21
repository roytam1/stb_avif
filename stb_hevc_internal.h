/*
 * stb_hevc_internal.h - shared decoder state for the HEVC still decoder.
 */
#ifndef STB_HEVC_INTERNAL_H
#define STB_HEVC_INTERNAL_H

#include "stb_hevc_cabac.h"
#include "stb_hevc_ps.h"
#include "stb_hevc_dsp.h"
#include "stb_hevc_tables.h"

#ifndef STBV_S64_DEFINED
#if defined(_MSC_VER)
typedef __int64 stbv_s64;
#else
__extension__ typedef long long stbv_s64;
#endif
#define STBV_S64_DEFINED 1
#endif

#define STB_HEVC_PRED_PLANAR 0
#define STB_HEVC_PRED_DC 1

#define STB_HEVC_MODE_INTRA 1

#define STB_HEVC_PART_2Nx2N 0
#define STB_HEVC_PART_NxN 3

#define STB_HEVC_BOUNDARY_LEFT_SLICE 1
#define STB_HEVC_BOUNDARY_LEFT_TILE 2
#define STB_HEVC_BOUNDARY_UPPER_SLICE 4
#define STB_HEVC_BOUNDARY_UPPER_TILE 8

struct stb_hevc_slice {
    int pps_id;
    int first_slice_in_pic_flag;
    int no_output_of_prior_pics_flag;
    int dependent_slice_segment_flag;
    int slice_segment_addr;
    int slice_addr;
    int slice_type;
    int pic_output_flag;
    int colour_plane_id;
    int pic_order_cnt_lsb;
    int poc;
    int slice_sao_flag[3];
    int slice_qp_delta;
    int slice_qp;
    int slice_cb_qp_offset;
    int slice_cr_qp_offset;
    int cu_chroma_qp_offset_enabled_flag;
    int disable_deblocking_filter_flag;
    int beta_offset;
    int tc_offset;
    int slice_loop_filter_across_slices_enabled_flag;
    int cabac_init_flag;
    int num_entry_point_offsets;
    unsigned *entry_point_offset;
    int data_offset;
};

struct stb_hevc_sao_params {
    int type_idx[3];
    int offset_abs[3][4];
    int offset_sign[3][4];
    int offset_val[3][5];
    int band_position[3];
    int eo_class[3];
};

struct stb_hevc_dec {
    struct stb_hevc_sps *sps_list[16];
    struct stb_hevc_pps *pps_list[64];
    const struct stb_hevc_sps *sps;
    const struct stb_hevc_pps *pps;
    struct stb_hevc_slice sh;
    int picture_first_slice_seen;

    int nal_unit_type;
    int nuh_layer_id;
    int temporal_id;
    int slice_initialized;

    /* Decoded picture (16-bit samples). */
    stbv_u16 *plane[3];
    stbv_u16 *sao_src[3];
    int stride[3];
    int plane_w[3];
    int plane_h[3];
    int bit_depth;
    int chroma_format_idc;

    /* CABAC state. */
    struct stb_hevc_cabac cabac;
    struct stb_hevc_cabac_state cstate;
    struct stb_hevc_cabac_state common_cstate;
    const stbv_u8 *slice_data;
    size_t slice_data_size;
    int first_qp_group;
    int qPy_pred;
    signed char qp_y;
    signed char cu_qp_offset_cb;
    signed char cu_qp_offset_cr;

    /* Per-picture grids. */
    stbv_u8 *is_pcm;
    signed char *qp_y_tab;
    stbv_u8 *tab_ipm;
    stbv_u8 *tab_ct_depth;
    stbv_u8 *horizontal_bs;
    stbv_u8 *vertical_bs;
    int bs_width;
    int bs_height;
    int *min_tb_addr_zs_base;
    int *min_tb_addr_zs;
    int min_tb_zs_stride;
    struct stb_hevc_sao_params *sao;
    int *deblock_beta;
    int *deblock_tc;
    stbv_u8 *filter_slice_edges;
    int *tab_slice_address;

    /* Neighbour availability and CTB state. */
    int ctb_left_flag;
    int ctb_up_flag;
    int ctb_up_right_flag;
    int ctb_up_left_flag;
    int end_of_tiles_x;
    int end_of_tiles_y;
    int boundary_flags;
    int ct_depth;

    /* Neighbour availability for intra prediction. */
    int na_cand_up;
    int na_cand_left;
    int na_cand_up_left;
    int na_cand_up_right;
    int na_cand_up_right_sap;
    int na_cand_bottom_left;

    /* Current CU/PU/TU. */
    int cu_x, cu_y;
    int cu_pred_mode;
    int cu_part_mode;
    int cu_intra_split_flag;
    int cu_transquant_bypass_flag;
    int cu_max_trafo_depth;
    int pu_mpm_idx;
    int pu_rem_mode;
    int pu_intra_pred_mode[4];
    int pu_intra_pred_mode_c[4];
    int pu_chroma_mode_c[4];
    int tu_cu_qp_delta;
    int tu_res_scale_val;
    int tu_intra_pred_mode;
    int tu_intra_pred_mode_c;
    int tu_chroma_mode_c;
    int tu_is_cu_qp_delta_coded;
    int tu_is_cu_chroma_qp_offset_coded;
    int tu_cross_pf;
};

#endif /* STB_HEVC_INTERNAL_H */
