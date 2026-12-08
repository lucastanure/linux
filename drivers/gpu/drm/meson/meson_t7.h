/* SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef __MESON_T7_H
#define __MESON_T7_H

#include <linux/clk.h>
#include <linux/io.h>
#include <linux/types.h>
#include <linux/workqueue.h>

#include <drm/drm_connector.h>
#include <drm/drm_crtc.h>
#include <drm/drm_device.h>
#include <drm/drm_encoder.h>
#include <drm/drm_plane.h>

struct drm_edid;
struct meson_sm_firmware;
struct regmap;

#define T7_VPU_REG(x)			((x) << 2)

/* VIU / OSD */
#define VIU_OSD1_CTRL_STAT		0x1a10
#define VIU_OSD1_CTRL_STAT2		0x1a2d
#define VIU_OSD1_BLK0_CFG_W0		0x1a1b
#define VIU_OSD1_BLK0_CFG_W1		0x1a1c
#define VIU_OSD1_BLK0_CFG_W2		0x1a1d
#define VIU_OSD1_BLK0_CFG_W3		0x1a1e
#define VIU_OSD1_BLK0_CFG_W4		0x1a13
#define VIU_OSD1_BLK1_CFG_W4		0x1a14
#define VIU_OSD1_BLK2_CFG_W4		0x1a15
#define VIU_OSD1_FIFO_CTRL_STAT		0x1a2b
#define VIU_OSD1_MALI_UNPACK_CTRL	0x1a2f
#define VIU_OSD2_CTRL_STAT		0x1a30
#define VIU_OSD2_BLK0_CFG_W0		0x1a3b
#define VIU_OSD2_BLK0_CFG_W1		0x1a3c
#define VIU_OSD2_BLK0_CFG_W2		0x1a3d
#define VIU_OSD2_BLK0_CFG_W3		0x1a3e
#define VIU_OSD2_FIFO_CTRL_STAT		0x1a4b
#define VIU_OSD2_CTRL_STAT2		0x1a4d
#define VIU_OSD2_BLK0_CFG_W4		0x1a64
#define VIU_OSD2_BLK1_CFG_W4		0x1a65
#define VIU_OSD2_BLK2_CFG_W4		0x1a66
#define VIU_OSD2_MALI_UNPACK_CTRL	0x1abd
#define VIU_OSD2_DIMM_CTRL		0x1acf
#define VIU_OSD1_DIMM_CTRL		0x1adf
#define VIU_OSD3_CTRL_STAT		0x3d80
#define VIU_OSD4_CTRL_STAT		0x3dc0
#define OSD_PATH_MISC_CTRL		0x1a0e
#define MALI_AFBCD_TOP_CTRL		0x1a0f
#define MALI_AFBCD1_TOP_CTRL		0x1a55
#define MALI_AFBCD2_TOP_CTRL		0x1a56
#define VPP_OSD1_SCALE_CTRL		0x1a73
#define VPP_OSD2_SCALE_CTRL		0x1a74
#define VPP_VD1_DSC_CTRL		0x1a83
#define VPP_VD2_DSC_CTRL		0x1a84
#define VPP_VD3_DSC_CTRL		0x1a85

#define VIU_OSD_BLEND_CTRL		0x39b0
#define VIU_OSD_BLEND_DIN0_SCOPE_H	0x39b1
#define VIU_OSD_BLEND_DIN0_SCOPE_V	0x39b2
#define VIU_OSD_BLEND_DIN1_SCOPE_H	0x39b3
#define VIU_OSD_BLEND_DIN1_SCOPE_V	0x39b4
#define VIU_OSD_BLEND_DUMMY_DATA0	0x39b9
#define VIU_OSD_BLEND_DUMMY_ALPHA	0x39ba
#define VIU_OSD_BLEND_BLEND0_SIZE	0x39bb
#define VIU_OSD_BLEND_BLEND1_SIZE	0x39bc
#define OSD1_HDR2_CTRL			0x38a0
#define OSD1_HDR2_MATRIXI_EN_CTRL	0x38db
#define OSD1_HDR2_MATRIXO_EN_CTRL	0x38dc

#define T7_VPP_OSD_SC_CTRL0		0x5a08
#define T7_OSD2_SC_CTRL0		0x5a48

/* VPP */
#define VPP_PREBLEND_H_SIZE		0x1d20
#define VPP_POSTBLEND_H_SIZE		0x1d21
#define VPP_HOLD_LINES			0x1d22
#define VPP_MISC			0x1d26
#define VPP_MATRIX_CTRL			0x1d5f
#define VPP_OUT_H_V_SIZE		0x1da5
#define VPP_OSD1_IN_SIZE		0x1df1
#define VPP_OSD1_BLD_H_SCOPE		0x1df5
#define VPP_OSD1_BLD_V_SCOPE		0x1df6
#define VD1_BLEND_SRC_CTRL		0x1dfb
#define VD2_BLEND_SRC_CTRL		0x1dfc
#define OSD1_BLEND_SRC_CTRL		0x1dfd

#define VPP_WRAP_OSD1_MATRIX		0x3d60
#define VPP_WRAP_OSD2_MATRIX		0x3d70
#define WRAP_MATRIX_COEF00_01		0x0
#define WRAP_MATRIX_COEF02_10		0x1
#define WRAP_MATRIX_COEF11_12		0x2
#define WRAP_MATRIX_COEF20_21		0x3
#define WRAP_MATRIX_COEF22		0x4
#define WRAP_MATRIX_OFFSET0_1		0x9
#define WRAP_MATRIX_OFFSET2		0xa
#define WRAP_MATRIX_PRE_OFFSET0_1	0xb
#define WRAP_MATRIX_PRE_OFFSET2		0xc
#define WRAP_MATRIX_EN_CTRL		0xd

/* VENC */
#define ENCI_VIDEO_EN			0x1b57
#define VENC_INTCTRL			0x1b6e
#define VPU_VENCP_STAT			0x1ced
#define ENCP_VIDEO_EN			0x1b80
#define ENCP_VIDEO_SYNC_MODE		0x1b81
#define ENCP_VIDEO_MODE			0x1b8d
#define ENCP_VIDEO_MODE_ADV		0x1b8e
#define ENCP_VIDEO_MAX_PXCNT		0x1b97
#define ENCP_VIDEO_HAVON_END		0x1ba3
#define ENCP_VIDEO_HAVON_BEGIN		0x1ba4
#define ENCP_VIDEO_VAVON_BLINE		0x1ba6
#define ENCP_VIDEO_HSO_BEGIN		0x1ba7
#define ENCP_VIDEO_HSO_END		0x1ba8
#define ENCP_VIDEO_VSO_BEGIN		0x1ba9
#define ENCP_VIDEO_VSO_END		0x1baa
#define ENCP_VIDEO_VSO_BLINE		0x1bab
#define ENCP_VIDEO_VSO_ELINE		0x1bac
#define ENCP_VIDEO_MAX_LNCNT		0x1bae
#define ENCP_VIDEO_VAVON_ELINE		0x1baf
#define ENCP_DVI_HSO_BEGIN		0x1c30
#define ENCP_DVI_HSO_END		0x1c31
#define ENCP_DVI_VSO_BLINE_EVN		0x1c32
#define ENCP_DVI_VSO_ELINE_EVN		0x1c34
#define ENCP_DVI_VSO_BEGIN_EVN		0x1c36
#define ENCP_DVI_VSO_END_EVN		0x1c38
#define ENCP_DE_H_BEGIN			0x1c3a
#define ENCP_DE_H_END			0x1c3b
#define ENCP_DE_V_BEGIN_EVEN		0x1c3c
#define ENCP_DE_V_END_EVEN		0x1c3d
#define VPU_VENC_CTRL			0x1cef

#define VPU_VIU_VENC_MUX_CTRL		0x271a
#define VPU_HDMI_SETTING		0x271b
#define VPU_HDMI_FMT_CTRL		0x2743
#define VPU_HDMI_DITH_CNTL		0x27fc

/* Clock controller, byte offsets */
#define CLKCTRL_VID_CLK0_CTRL		(0x30 << 2)
#define CLKCTRL_VID_CLK0_CTRL2		(0x31 << 2)
#define CLKCTRL_VID_CLK0_DIV		(0x32 << 2)
#define CLKCTRL_VIID_CLK0_DIV		(0x33 << 2)
#define CLKCTRL_ENC0_HDMI_CLK_CTRL	(0x35 << 2)
#define CLKCTRL_ENC_HDMI_CLK_CTRL	(0x37 << 2)
#define CLKCTRL_HDMI_CLK_CTRL		(0x38 << 2)
#define CLKCTRL_VPU_CLK_CTRL		(0x3a << 2)
#define CLKCTRL_VAPBCLK_CTRL		(0x3f << 2)
#define CLKCTRL_HTX_CLK_CTRL0		(0x47 << 2)
#define CLKCTRL_HTX_CLK_CTRL1		(0x48 << 2)
#define CLKCTRL_HDMI_VID_PLL_CLK_DIV	(0x81 << 2)

/* Analog controller, byte offsets */
#define ANACTRL_HDMIPLL_CTRL0		(0x70 << 2)
#define ANACTRL_HDMIPLL_CTRL1		(0x71 << 2)
#define ANACTRL_HDMIPLL_CTRL2		(0x72 << 2)
#define ANACTRL_HDMIPLL_CTRL3		(0x73 << 2)
#define ANACTRL_HDMIPLL_CTRL4		(0x74 << 2)
#define ANACTRL_HDMIPLL_CTRL5		(0x75 << 2)
#define ANACTRL_HDMIPLL_CTRL6		(0x76 << 2)
#define ANACTRL_HDMIPHY_CTRL0		(0x80 << 2)
#define ANACTRL_HDMIPHY_CTRL1		(0x81 << 2)
#define ANACTRL_HDMIPHY_CTRL3		(0x83 << 2)
#define ANACTRL_HDMIPHY_CTRL5		(0x85 << 2)

/* System controller, byte offsets */
#define SYSCTRL_VPU_SECURE_REG0		(0x61 << 2)
#define SYSCTRL_VPU_SECURE_ENC		BIT(16)

#define T7_CONF_ENC_IDX			9

/* Power controller, byte offsets */
#define PWRCTRL_MEM_PD11		(0x1b << 2)

/* HDMI TX top, 32-bit registers reached through the secure monitor */
#define HDMITX_TOP_SW_RESET		0x000
#define HDMITX_TOP_CLK_CNTL		0x004
#define HDMITX_TOP_CLK_AUD_MCLK_SPDIF	BIT(13)
#define HDMITX_TOP_HPD_FILTER		0x008
#define HDMITX_TOP_INTR_MASKN		0x00c
#define HDMITX_TOP_INTR_STAT		0x010
#define HDMITX_TOP_INTR_STAT_CLR	0x014
#define HDMITX_TOP_INTR_HPD_RISE	BIT(1)
#define HDMITX_TOP_INTR_HPD_FALL	BIT(2)
#define HDMITX_TOP_BIST_CNTL		0x018
#define HDMITX_TOP_TMDS_CLK_PTTN_01	0x028
#define HDMITX_TOP_TMDS_CLK_PTTN_23	0x02c
#define HDMITX_TOP_TMDS_CLK_PTTN_CNTL	0x030
#define HDMITX_TOP_STAT0		0x038
#define HDMITX_TOP_STAT0_HPD		BIT(0)
#define HDMITX_TOP_INFILTER		0x074
#define HDMITX_TOP_SEC_SCRATCH		0x07c
#define HDMITX_TOP_HS_INTR_CNTL		0x084
#define HDMITX_TOP_HV_ACTIVE		0x08c
#define HDMITX_TOP_I2C_BUSY_CNT_MAX	0x0a0
#define HDMITX_TOP_SEC_VIDEO_OVR	0x0cc
#define HDMITX_TOP_HDCP14_MIN_SIZE	0x0d0
#define HDMITX_TOP_HDCP22_MIN_SIZE	0x0d4

/* HDMI TX core, 8-bit registers reached through the secure monitor */
#define INTR3_MASK_IVCTX		0x0001
#define DDC_ADDR_IVCTX			0x0003
#define DDC_SEGM_IVCTX			0x0004
#define DDC_OFFSET_IVCTX		0x0005
#define DDC_DIN_CNT1_IVCTX		0x0006
#define DDC_DIN_CNT2_IVCTX		0x0007
#define DDC_STATUS_IVCTX		0x0008
#define DDC_CMD_IVCTX			0x0009
#define DDC_DATA_AON_IVCTX		0x000a
#define AON_CYP_CTL_IVCTX		0x0018
#define SOC_FUNC_SEL_IVCTX		0x010b
#define CLKPWD_IVCTX			0x010d
#define PWD_SRST_IVCTX			0x0110
#define PCLK2TMDS_MISC0_IVCTX		0x012a
#define PCLK2TMDS_MISC1_IVCTX		0x012b
#define CLK_DIV_CNTRL_IVCTX		0x012f
#define HDCP_CTRL_IVCTX			0x020f
#define CLKRATIO_IVCTX			0x0235
#define P2T_CTRL_IVCTX			0x0236
#define HBLANK_REKEY_CONTROL_IVCTX	0x023c
#define PKT_FILTER_0_IVCTX		0x0245
#define FRL_LINK_RATE_CONFIG_IVCTX	0x029d
#define LM_DDC_IVCTX			0x029f
#define TEST_TXCTRL_IVCTX		0x02ca
#define SW_RST_IVCTX			0x0319
#define TPI_SC_IVCTX			0x061a
#define TPI_INFO_FSEL_IVCTX		0x06bf
#define TPI_INFO_B0_IVCTX		0x06c0
#define TPI_INFO_EN_IVCTX		0x06df
#define GCP_CNTL_IVCTX			0x06e1
#define GCP_AUTO_GEN_IVCTX		0x06e3
#define VTEM_CTRL_IVCTX			0x06ed
#define HDCP2X_TX_SRST_IVCTX		0x08b5
#define SCRCTL_IVCTX			0x0900
#define ACR_CTRL_IVCTX			0x0a01
#define FREQ_SVAL_IVCTX			0x0a02
#define N_SVAL1_IVCTX			0x0a03
#define N_SVAL2_IVCTX			0x0a04
#define N_SVAL3_IVCTX			0x0a05
#define ACR_CTS_CLK_DIV_IVCTX		0x0a0e
#define AUD_EN_IVCTX			0x0a13
#define AUD_MODE_IVCTX			0x0a14
#define SPDIF_SSMPL2_IVCTX		0x0a19
#define SPDIF_ERTH_IVCTX		0x0a1b
#define I2S_IN_MAP_IVCTX		0x0a1c
#define I2S_IN_CTRL_IVCTX		0x0a1d
#define I2S_CHST0_IVCTX			0x0a1e
#define ASRC_IVCTX			0x0a25
#define I2S_IN_SIZE_IVCTX		0x0a26
#define AIP_RST_IVCTX			0x0a2c
#define AIP_HDMI2MHL_IVCTX		0x0a2d
#define AUDP_TXCTRL_IVCTX		0x0a2f
#define TPI_AUD_CONFIG_IVCTX		0x0a62
#define VP_INPUT_MASK_IVCTX		0x0b18
#define VP_INPUT_SYNC_ADJUST_CONFIG_IVCTX 0x0b1c
#define VP_OUTPUT_MAPPING_IVCTX		0x0b44
#define VP_OUTPUT_MASK_IVCTX		0x0b46
#define VP_CMS_CSC0_MULTI_CSC_CONFIG_IVCTX 0x0d20
#define VP_CMS_CSC1_MULTI_CSC_CONFIG_IVCTX 0x0da0

struct t7_osd_state {
	bool enable;
	bool alpha;
	bool premult;
	u32 cfg_w0;
	u32 cfg_w1;
	u32 cfg_w2;
	u32 cfg_w3;
	u32 cfg_w4;
	u32 addr;
	u32 stride;
	u32 scope_h;
	u32 scope_v;
};

#define T7_NUM_OSD	2

#define T7_AUDIO_CHST_LEN	5

struct t7_hdmi_audio {
	unsigned long long tmds_rate;
	unsigned int rate;
	unsigned int channels;
	u8 chst[T7_AUDIO_CHST_LEN];
	bool active;
	bool muted;
	bool output_on;
};

struct meson_t7_drm {
	struct drm_device drm;
	struct device *dev;

	void __iomem *vpu;
	void __iomem *clkctrl;
	void __iomem *anactrl;
	void __iomem *pwrctrl;

	/*
	 * The HDMI TX registers are only reachable through the secure
	 * monitor: "top" holds the 32-bit glue registers, "cor" the 8-bit
	 * controller registers.
	 */
	struct meson_sm_firmware *sm;
	struct regmap *top;
	struct regmap *cor;

	/* System controller, for the VPU secure bit. */
	struct regmap *sysctrl;

	struct clk_bulk_data *clks;
	int num_clks;
	int vsync_irq;
	int hpd_irq;
	struct delayed_work hpd_work;
	u32 vsync_limit;

	/*
	 * Plane registers are latched in the vsync interrupt. atomic_update
	 * fills osd_next, atomic_flush moves it to osd_pend, and the vsync
	 * handler writes osd_pend to the hardware. All of these, and event
	 * and vbl_held, are protected by drm.event_lock.
	 */
	struct t7_osd_state osd_next[T7_NUM_OSD];
	struct t7_osd_state osd_pend[T7_NUM_OSD];
	unsigned int osd_staged;
	unsigned int osd_dirty;
	unsigned int osd_hw_on;
	struct drm_pending_vblank_event *event;
	bool vbl_held;

	struct drm_crtc crtc;
	struct drm_encoder encoder;
	struct drm_connector connector;

	/*
	 * Serialises multi-register sequences on the HDMI TX: DDC transfers,
	 * infoframe bank writes, the audio setup and the interrupt status.
	 */
	struct mutex tx_lock;

	/* Protects audio, shared by the ALSA and the modeset paths. */
	struct mutex audio_lock;
	struct t7_hdmi_audio audio;
};

#define to_t7(d) container_of(d, struct meson_t7_drm, drm)

static inline u32 t7_vpu_read(struct meson_t7_drm *t7, u32 reg)
{
	return readl(t7->vpu + T7_VPU_REG(reg));
}

static inline void t7_vpu_write(struct meson_t7_drm *t7, u32 reg, u32 val)
{
	writel(val, t7->vpu + T7_VPU_REG(reg));
}

static inline void t7_vpu_bits(struct meson_t7_drm *t7, u32 reg, u32 val,
			       u32 shift, u32 width)
{
	u32 mask = GENMASK(shift + width - 1, shift);
	u32 v = t7_vpu_read(t7, reg);

	v = (v & ~mask) | ((val << shift) & mask);
	t7_vpu_write(t7, reg, v);
}

static inline void t7_io_bits(void __iomem *base, u32 off, u32 val,
			      u32 shift, u32 width)
{
	u32 mask = GENMASK(shift + width - 1, shift);
	u32 v = readl(base + off);

	v = (v & ~mask) | ((val << shift) & mask);
	writel(v, base + off);
}

int meson_t7_hdmi_regmaps_init(struct meson_t7_drm *t7, phys_addr_t top,
			       phys_addr_t cor);
void meson_t7_hdmi_init(struct meson_t7_drm *t7);
void meson_t7_hdmi_set_clk(struct meson_t7_drm *t7,
			   const struct drm_display_mode *mode);
void meson_t7_hdmi_config(struct meson_t7_drm *t7,
			  const struct drm_display_mode *mode, bool is_hdmi);
void meson_t7_hdmi_phy_on(struct meson_t7_drm *t7,
			  const struct drm_display_mode *mode);
void meson_t7_hdmi_disable(struct meson_t7_drm *t7);
enum drm_mode_status meson_t7_hdmi_clock_valid(unsigned long long tmds_rate);
const struct drm_edid *meson_t7_hdmi_read_edid(struct meson_t7_drm *t7,
					       struct drm_connector *connector);
void meson_t7_hdmi_write_infoframe(struct meson_t7_drm *t7, u8 bank,
				   const u8 *buf, size_t len);
void meson_t7_hdmi_clear_infoframe(struct meson_t7_drm *t7, u8 bank);
bool meson_t7_hdmi_hpd(struct meson_t7_drm *t7);
u32 meson_t7_hdmi_hpd_irq_status(struct meson_t7_drm *t7);
void meson_t7_hdmi_audio_set(struct meson_t7_drm *t7);
void meson_t7_hdmi_audio_mute(struct meson_t7_drm *t7, bool mute);

#endif
