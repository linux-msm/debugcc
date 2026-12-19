// SPDX-License-Identifier: BSD-3-Clause
/* Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries. */

#include <sys/mman.h>
#include <err.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <debugcc.h>

static struct gcc_mux gcc = {
	.mux = {
		.phys = 0x100000,
		.size = 0xb0000,

		.measure = measure_gcc,

		.enable_reg = 0x62000,
		.enable_mask = BIT(16),

		.mux_reg = 0x62000,
		.mux_mask = 0x3ff,

		.div_reg = 0x62000,
		.div_shift = 12,
		.div_mask = 0xf << 12,
		.div_val = 4,
	},

	.xo_div4_reg = 0x43008,
	.debug_ctl_reg = 0x62004,
	.debug_status_reg = 0x62008,
};

static struct debug_mux gpu_cc = {
	.phys = 0x5065000,
	.size = 0x9000,
	.block_name = "gpu",

	.measure = measure_leaf,
	.parent = &gcc.mux,
	.parent_mux_val = 0x13d,

	.enable_reg = 0x120,
	.enable_mask = BIT(16),

	.mux_reg = 0x120,
	.mux_mask = 0xf,

	.div_reg = 0x120,
	.div_shift = 17,
	.div_mask = 0x3 << 17,
	.div_val = 1,
};

static struct debug_mux mm_cc = {
	.phys = 0xc8c0000,
	.size = 0x40000,
	.block_name = "mm",

	.measure = measure_leaf,
	.parent = &gcc.mux,
	.parent_mux_val = 0x22,

	.enable_reg = 0x900,
	.enable_mask = BIT(12),

	.mux_reg = 0x900,
	.mux_mask = 0x1ff,

	.div_reg = 0x900,
	.div_shift = 13,
	.div_mask = 0x3 << 13,
	.div_val = 1,
};

static struct measure_clk sdm660_clocks[] = {
	{ "snoc_clk", &gcc.mux, 0x0 },
	{ "cnoc_clk", &gcc.mux, 0xe },
	{ "cnoc_periph_clk", &gcc.mux, 0x198 },
	{ "bimc_clk", &gcc.mux, 0x19d },
	{ "ipa_clk", &gcc.mux, 0x11b },
	{ "gcc_bimc_gfx_clk", &gcc.mux, 0xac },
	{ "gcc_bimc_hmss_axi_clk", &gcc.mux, 0xbb },
	{ "gcc_gpu_bimc_gfx_clk", &gcc.mux, 0x13f },
	{ "gcc_gpu_cfg_ahb_clk", &gcc.mux, 0x13b },
	{ "gcc_mmss_sys_noc_axi_clk", &gcc.mux, 0x1f },
	{ "gcc_mmss_noc_cfg_ahb_clk", &gcc.mux, 0x20 },

	{ "mmss_mnoc_ahb_clk", &mm_cc, 0x1 },
	{ "mmss_misc_ahb_clk", &mm_cc, 0x3 },
	{ "mmssnoc_axi_clk", &mm_cc, 0x4 },
	{ "mmss_bimc_smmu_ahb_clk", &mm_cc, 0xc },
	{ "mmss_bimc_smmu_axi_clk", &mm_cc, 0xd },
	{ "mmss_video_core_clk", &mm_cc, 0xe },
	{ "mmss_video_axi_clk", &mm_cc, 0xf },
	{ "mmss_video_ahb_clk", &mm_cc, 0x11 },
	{ "mmss_mdss_rot_clk", &mm_cc, 0x12 },
	{ "mmss_snoc_dvm_axi_clk", &mm_cc, 0x13 },
	{ "mmss_mdss_mdp_clk", &mm_cc, 0x14 },
	{ "mmss_mdss_pclk0_clk", &mm_cc, 0x16 },
	{ "mmss_mdss_pclk1_clk", &mm_cc, 0x17 },
	{ "mmss_video_subcore0_clk", &mm_cc, 0x1a },
	{ "mmss_mdss_vsync_clk", &mm_cc, 0x1c },
	{ "mmss_mdss_byte0_clk", &mm_cc, 0x1e },
	{ "mmss_mdss_byte1_clk", &mm_cc, 0x1f },
	{ "mmss_mdss_esc0_clk", &mm_cc, 0x20 },
	{ "mmss_mdss_esc1_clk", &mm_cc, 0x21 },
	{ "mmss_mdss_ahb_clk", &mm_cc, 0x22 },
	{ "mmss_mdss_hdmi_dp_ahb_clk", &mm_cc, 0x23 },
	{ "mmss_mdss_axi_clk", &mm_cc, 0x24 },
	{ "mmss_camss_top_ahb_clk", &mm_cc, 0x25 },
	{ "mmss_camss_micro_ahb_clk", &mm_cc, 0x26 },
	{ "mmss_camss_gp0_clk", &mm_cc, 0x27 },
	{ "mmss_camss_gp1_clk", &mm_cc, 0x28 },
	{ "mmss_camss_mclk0_clk", &mm_cc, 0x29 },
	{ "mmss_camss_mclk1_clk", &mm_cc, 0x2a },
	{ "mmss_camss_mclk2_clk", &mm_cc, 0x2b },
	{ "mmss_camss_mclk3_clk", &mm_cc, 0x2c },
	{ "mmss_camss_cci_clk", &mm_cc, 0x2d },
	{ "mmss_camss_cci_ahb_clk", &mm_cc, 0x2e },
	{ "mmss_camss_csi0phytimer_clk", &mm_cc, 0x2f },
	{ "mmss_camss_csi1phytimer_clk", &mm_cc, 0x30 },
	{ "mmss_camss_csi2phytimer_clk", &mm_cc, 0x31 },
	{ "mmss_camss_jpeg0_clk", &mm_cc, 0x32 },
	{ "mmss_camss_ispif_ahb_clk", &mm_cc, 0x33 },
	{ "mmss_camss_jpeg_ahb_clk", &mm_cc, 0x35 },
	{ "mmss_camss_jpeg_axi_clk", &mm_cc, 0x36 },
	{ "mmss_camss_ahb_clk", &mm_cc, 0x37 },
	{ "mmss_camss_vfe0_clk", &mm_cc, 0x38 },
	{ "mmss_camss_vfe1_clk", &mm_cc, 0x39 },
	{ "mmss_camss_cpp_clk", &mm_cc, 0x3a },
	{ "mmss_camss_cpp_ahb_clk", &mm_cc, 0x3b },
	{ "mmss_camss_vfe_vbif_ahb_clk", &mm_cc, 0x3c },
	{ "mmss_camss_vfe_vbif_axi_clk", &mm_cc, 0x3d },
	{ "mmss_camss_csi_vfe0_clk", &mm_cc, 0x3f },
	{ "mmss_camss_csi_vfe1_clk", &mm_cc, 0x40 },
	{ "mmss_camss_csi0_clk", &mm_cc, 0x41 },
	{ "mmss_camss_csi0_ahb_clk", &mm_cc, 0x42 },
	{ "mmss_camss_csiphy0_clk", &mm_cc, 0x43 },
	{ "mmss_camss_csi0rdi_clk", &mm_cc, 0x44 },
	{ "mmss_camss_csi0pix_clk", &mm_cc, 0x45 },
	{ "mmss_camss_csi1_clk", &mm_cc, 0x46 },
	{ "mmss_camss_csi1_ahb_clk", &mm_cc, 0x47 },
	{ "mmss_camss_csi1rdi_clk", &mm_cc, 0x49 },
	{ "mmss_camss_csi1pix_clk", &mm_cc, 0x4a },
	{ "mmss_camss_csi2_clk", &mm_cc, 0x4b },
	{ "mmss_camss_csi2_ahb_clk", &mm_cc, 0x4c },
	{ "mmss_camss_csi2rdi_clk", &mm_cc, 0x4e },
	{ "mmss_camss_csi2pix_clk", &mm_cc, 0x4f },
	{ "mmss_camss_csi3_clk", &mm_cc, 0x50 },
	{ "mmss_camss_csi3_ahb_clk", &mm_cc, 0x51 },
	{ "mmss_camss_csi3rdi_clk", &mm_cc, 0x53 },
	{ "mmss_camss_csi3pix_clk", &mm_cc, 0x54 },
	{ "mmss_camss_vfe0_stream_clk", &mm_cc, 0x71 },
	{ "mmss_camss_vfe1_stream_clk", &mm_cc, 0x72 },
	{ "mmss_camss_cpp_vbif_ahb_clk", &mm_cc, 0x73 },
	{ "mmss_misc_cxo_clk", &mm_cc, 0x77 },
	{ "mmss_camss_cpp_axi_clk", &mm_cc, 0x7a },
	{ "mmss_camss_csiphy1_clk", &mm_cc, 0x85 },
	{ "mmss_camss_vfe0_ahb_clk", &mm_cc, 0x86 },
	{ "mmss_camss_vfe1_ahb_clk", &mm_cc, 0x87 },
	{ "mmss_camss_csiphy2_clk", &mm_cc, 0x88 },
	{ "mmss_camss_cphy_csid0_clk", &mm_cc, 0x8d },
	{ "mmss_camss_cphy_csid1_clk", &mm_cc, 0x8e },
	{ "mmss_camss_cphy_csid2_clk", &mm_cc, 0x8f },
	{ "mmss_camss_cphy_csid3_clk", &mm_cc, 0x90 },
	{ "mmss_mdss_dp_link_clk", &mm_cc, 0x98 },
	{ "mmss_mdss_dp_link_intf_clk", &mm_cc, 0x99 },
	{ "mmss_mdss_dp_crypto_clk", &mm_cc, 0x9a },
	{ "mmss_mdss_dp_pixel_clk", &mm_cc, 0x9b },
	{ "mmss_mdss_dp_aux_clk", &mm_cc, 0x9c },
	{ "mmss_mdss_dp_gtc_clk", &mm_cc, 0x9d },
	{ "mmss_throttle_camss_axi_clk", &mm_cc, 0xaa },
	{ "mmss_throttle_mdss_axi_clk", &mm_cc, 0xab },
	{ "mmss_throttle_video_axi_clk", &mm_cc, 0xac },
	{ "mmss_mdss_byte0_intf_clk", &mm_cc, 0xad },
	{ "mmss_mdss_byte1_intf_clk", &mm_cc, 0xb6 },
	{ "mmss_csiphy_ahb2crif_clk", &mm_cc, 0xb8 },

	{ "gpucc_rbcpr_clk", &gpu_cc, 0x3 },
	{ "gpucc_rbbmtimer_clk", &gpu_cc, 0x5 },
	{ "gpucc_gfx3d_clk", &gpu_cc, 0x8 },
	{}
};

struct debugcc_platform sdm660_debugcc = {
	"sdm660",
	sdm660_clocks,
};
