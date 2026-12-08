// SPDX-License-Identifier: GPL-2.0-or-later

#include <linux/delay.h>
#include <linux/device.h>
#include <linux/firmware/meson/meson_sm.h>
#include <linux/math64.h>
#include <linux/mutex.h>
#include <linux/regmap.h>

#include <drm/display/drm_hdmi_helper.h>
#include <drm/drm_edid.h>
#include <drm/drm_modes.h>
#include <drm/drm_print.h>

#include "meson_t7.h"

#define T7_HPLL_MIN_KHZ		3000000
#define T7_HPLL_MAX_KHZ		6000000
#define T7_PIXCLK_MAX_KHZ	165000
#define T7_FCLK_DIV3_KHZ	666666

/*
 * Most register values below come from the Amlogic vendor kernel. Their
 * fields are not documented beyond the register names.
 */

struct t7_sec_bus {
	struct meson_sm_firmware *sm;
	phys_addr_t base;
	u32 width;
};

static int t7_sec_reg_read(void *context, unsigned int reg, unsigned int *val)
{
	struct t7_sec_bus *bus = context;
	s32 ret;
	int err;

	err = meson_sm_call(bus->sm, SM_HDMITX_READ, &ret, bus->base + reg,
			    bus->width, 0, 0, 0);
	if (err)
		return err;

	*val = (u32)ret;
	if (bus->width == 8)
		*val &= 0xff;
	return 0;
}

static int t7_sec_reg_write(void *context, unsigned int reg, unsigned int val)
{
	struct t7_sec_bus *bus = context;

	return meson_sm_call(bus->sm, SM_HDMITX_WRITE, NULL, bus->base + reg,
			     val, bus->width, 0, 0);
}

static const struct regmap_config t7_top_regmap_config = {
	.name = "hdmitx_top",
	.reg_bits = 32,
	.val_bits = 32,
	.reg_stride = 4,
	.reg_read = t7_sec_reg_read,
	.reg_write = t7_sec_reg_write,
	.max_register = HDMITX_TOP_HDCP22_MIN_SIZE,
};

static const struct regmap_config t7_cor_regmap_config = {
	.name = "hdmitx_cor",
	.reg_bits = 32,
	.val_bits = 8,
	.reg_stride = 1,
	.reg_read = t7_sec_reg_read,
	.reg_write = t7_sec_reg_write,
	.max_register = 0xfff,
};

static struct regmap *t7_sec_regmap(struct meson_t7_drm *t7, phys_addr_t base,
				    const struct regmap_config *cfg)
{
	struct t7_sec_bus *bus;

	bus = devm_kzalloc(t7->dev, sizeof(*bus), GFP_KERNEL);
	if (!bus)
		return ERR_PTR(-ENOMEM);

	bus->sm = t7->sm;
	bus->base = base;
	bus->width = cfg->val_bits;

	return devm_regmap_init(t7->dev, NULL, bus, cfg);
}

int meson_t7_hdmi_regmaps_init(struct meson_t7_drm *t7, phys_addr_t top,
			       phys_addr_t cor)
{
	t7->top = t7_sec_regmap(t7, top, &t7_top_regmap_config);
	if (IS_ERR(t7->top))
		return PTR_ERR(t7->top);

	t7->cor = t7_sec_regmap(t7, cor, &t7_cor_regmap_config);
	return PTR_ERR_OR_ZERO(t7->cor);
}

static u32 top_rd(struct meson_t7_drm *t7, u32 reg)
{
	unsigned int val = 0;

	regmap_read(t7->top, reg, &val);
	return val;
}

static void top_wr(struct meson_t7_drm *t7, u32 reg, u32 val)
{
	regmap_write(t7->top, reg, val);
}

static u8 cor_rd(struct meson_t7_drm *t7, u32 reg)
{
	unsigned int val = 0;

	regmap_read(t7->cor, reg, &val);
	return val;
}

static void cor_wr(struct meson_t7_drm *t7, u32 reg, u8 val)
{
	regmap_write(t7->cor, reg, val);
}

static void cor_bits(struct meson_t7_drm *t7, u32 reg, u8 val, u32 shift,
		     u32 width)
{
	u8 mask = GENMASK(shift + width - 1, shift);

	regmap_write_bits(t7->cor, reg, mask, (val << shift) & mask);
}

#define clk_bits(t7, off, val, shift, width) \
	t7_io_bits((t7)->clkctrl, off, val, shift, width)
#define ana_bits(t7, off, val, shift, width) \
	t7_io_bits((t7)->anactrl, off, val, shift, width)

static void ana_wr(struct meson_t7_drm *t7, u32 off, u32 val)
{
	writel(val, t7->anactrl + off);
}

static u32 ana_rd(struct meson_t7_drm *t7, u32 off)
{
	return readl(t7->anactrl + off);
}

struct t7_hdmi_clk {
	u32 hpll_khz;
	u32 od1, od2, od3;
};

static bool t7_hdmi_calc_clk(u32 pixclk_khz, struct t7_hdmi_clk *c)
{
	static const u8 od[][3] = {
		{ 2, 1, 2 }, { 4, 1, 2 }, { 4, 2, 2 }, { 4, 4, 2 }, { 8, 4, 2 },
		{ 8, 4, 4 },
	};
	unsigned int i;

	if (!pixclk_khz || pixclk_khz > T7_PIXCLK_MAX_KHZ)
		return false;

	for (i = 0; i < ARRAY_SIZE(od); i++) {
		u64 p = od[i][0] * od[i][1] * od[i][2];
		u64 hpll = (u64)pixclk_khz * 5 * p;

		if (hpll < T7_HPLL_MIN_KHZ)
			continue;
		if (hpll > T7_HPLL_MAX_KHZ)
			return false;
		c->hpll_khz = hpll;
		c->od1 = od[i][0];
		c->od2 = od[i][1];
		c->od3 = od[i][2];
		return true;
	}
	return false;
}

/*
 * Not a plain poll: as in the vendor kernel, the PLL is reset again after
 * each failed lock check.
 */
static bool t7_hpll_wait_lock(struct meson_t7_drm *t7)
{
	int cnt = 10;

	while (cnt--) {
		usleep_range(50, 60);
		if (((ana_rd(t7, ANACTRL_HDMIPLL_CTRL0) >> 30) & 3) == 3)
			return true;
		ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, 1, 29, 1);
		ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, 0, 29, 1);
	}
	return false;
}

static bool t7_hpll_set_5940(struct meson_t7_drm *t7, u32 m, u32 frac,
			     u32 ctrl3, u32 ctrl6)
{
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL0, 0x0b3a0400 | (m & 0xff));
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, 3, 28, 2);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL1, frac);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL2, 0);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL3, ctrl3);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL4, 0x65771290);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL5, 0x3927200a);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL6, ctrl6);
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, 0, 29, 1);
	return t7_hpll_wait_lock(t7);
}

static bool t7_hpll_set_auto(struct meson_t7_drm *t7, u32 clk)
{
	u32 q = clk / 24000;
	u32 rem = clk - q * 24000;

	if (rem) {
		u32 r1 = rem / 16;
		u32 r2 = rem - r1 * 16;

		r1 = r1 * (1 << 17) / 1500;
		r2 = r2 * (1 << 13) / 1500;
		rem = r1 + r2;
	}

	ana_wr(t7, ANACTRL_HDMIPLL_CTRL0, 0x3b000400 | (q & 0x1ff));
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, 3, 28, 2);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL1, rem);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL2, 0);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL3, 0x6a685c00);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL4, 0x33771290);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL5, 0x3927200a);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL6, 0x55540000);
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, 0, 29, 1);
	return t7_hpll_wait_lock(t7);
}

static void t7_hpll_set(struct meson_t7_drm *t7, u32 clk)
{
	bool ok;

	if (clk == 5940000) {
		ok = t7_hpll_set_5940(t7, 0xf7, 0x10000, 0x6a68dc00, 0x56540000) ||
		     t7_hpll_set_5940(t7, 0x7b, 0x18000, 0xea68dc00, 0x56540000) ||
		     t7_hpll_set_5940(t7, 0x7b, 0x18000, 0xea68dc00, 0x55540000);
	} else {
		ok = t7_hpll_set_auto(t7, clk);
	}

	if (!ok)
		drm_err(&t7->drm, "HDMI PLL %u kHz not locked, ctrl0 %08x\n",
			clk, ana_rd(t7, ANACTRL_HDMIPLL_CTRL0));
}

static u32 t7_od_enc(u32 od)
{
	return od == 8 ? 3 : od == 4 ? 2 : od == 2 ? 1 : 0;
}

static void t7_vid_pll_div5(struct meson_t7_drm *t7)
{
	u32 r = CLKCTRL_HDMI_VID_PLL_CLK_DIV;

	clk_bits(t7, r, 0, 18, 2);
	clk_bits(t7, r, 0, 15, 1);
	clk_bits(t7, r, 1, 24, 1);
	clk_bits(t7, r, 0, 25, 1);
	clk_bits(t7, r, 0, 18, 1);
	clk_bits(t7, r, 0, 16, 2);
	clk_bits(t7, r, 0, 15, 1);
	clk_bits(t7, r, 0, 0, 15);
	clk_bits(t7, r, 2, 16, 2);
	clk_bits(t7, r, 1, 15, 1);
	clk_bits(t7, r, 0x739c, 0, 15);
	clk_bits(t7, r, 0, 15, 1);
	clk_bits(t7, r, 1, 19, 1);
}

static void t7_hdmi_default_clk(struct meson_t7_drm *t7)
{
	writel((3 << 9) | 1, t7->clkctrl + CLKCTRL_HDMI_CLK_CTRL);
	clk_bits(t7, CLKCTRL_HDMI_CLK_CTRL, 1, 8, 1);

	writel((3 << 25) | (1 << 16) | (3 << 9) | 1,
	       t7->clkctrl + CLKCTRL_HTX_CLK_CTRL0);
	clk_bits(t7, CLKCTRL_HTX_CLK_CTRL0, 1, 24, 1);
	clk_bits(t7, CLKCTRL_HTX_CLK_CTRL0, 1, 8, 1);

	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 7, 0, 3);

	/* Power up the HDMI TX memories. */
	t7_io_bits(t7->pwrctrl, PWRCTRL_MEM_PD11, 0, 8, 8);

	top_wr(t7, HDMITX_TOP_SW_RESET, 0);
	cor_wr(t7, INTR3_MASK_IVCTX, 0xff);
	top_wr(t7, HDMITX_TOP_SEC_SCRATCH, 1);
}

static void t7_hdmi_hwp_init(struct meson_t7_drm *t7)
{
	t7_hdmi_default_clk(t7);

	top_wr(t7, HDMITX_TOP_CLK_CNTL, BIT(13) | 0xf);
	top_wr(t7, HDMITX_TOP_INTR_MASKN,
	       HDMITX_TOP_INTR_HPD_RISE | HDMITX_TOP_INTR_HPD_FALL);
	top_wr(t7, HDMITX_TOP_INFILTER, BIT(24));

	cor_wr(t7, AON_CYP_CTL_IVCTX, 2);
	cor_bits(t7, PCLK2TMDS_MISC0_IVCTX, 0, 0, 2);
	cor_bits(t7, HBLANK_REKEY_CONTROL_IVCTX, 1, 6, 1);
	cor_bits(t7, GCP_CNTL_IVCTX, 1, 0, 1);
	cor_bits(t7, GCP_AUTO_GEN_IVCTX, 2, 2, 2);
	cor_bits(t7, TPI_SC_IVCTX, 0, 3, 1);
	cor_bits(t7, TPI_SC_IVCTX, 1, 7, 1);
}

void meson_t7_hdmi_set_clk(struct meson_t7_drm *t7,
			   const struct drm_display_mode *mode)
{
	struct t7_hdmi_clk c;
	u32 v;

	if (!t7_hdmi_calc_clk(mode->clock, &c)) {
		drm_err(&t7->drm, "no clock setting for %d kHz\n", mode->clock);
		return;
	}

	mutex_lock(&t7->tx_lock);
	t7_hdmi_hwp_init(t7);
	mutex_unlock(&t7->tx_lock);

	t7_hpll_set(t7, c.hpll_khz);
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, t7_od_enc(c.od1), 16, 2);
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, t7_od_enc(c.od2), 18, 2);
	ana_bits(t7, ANACTRL_HDMIPLL_CTRL0, t7_od_enc(c.od3), 20, 2);

	t7_vid_pll_div5(t7);

	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 0, 16, 3);
	clk_bits(t7, CLKCTRL_VID_CLK0_DIV, 0, 0, 8);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 7, 0, 3);

	clk_bits(t7, CLKCTRL_VID_CLK0_DIV, 0, 12, 4);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 3, 1);
	clk_bits(t7, CLKCTRL_ENC0_HDMI_CLK_CTRL, 0, 20, 4);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 9, 1);
	clk_bits(t7, CLKCTRL_ENC0_HDMI_CLK_CTRL, 0, 24, 4);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 10, 1);
	clk_bits(t7, CLKCTRL_ENC0_HDMI_CLK_CTRL, 0, 16, 4);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 5, 1);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 2, 1);

	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 0, 19, 1);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 0, 16, 3);
	clk_bits(t7, CLKCTRL_VID_CLK0_DIV, 0, 0, 8);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 1, 19, 1);

	clk_bits(t7, CLKCTRL_VID_CLK0_DIV, 1, 24, 4);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 1, 19, 1);
	v = readl(t7->clkctrl + CLKCTRL_VID_CLK0_CTRL2);
	v |= BIT(2) | BIT(3) | BIT(5) | BIT(9) | BIT(10);
	writel(v, t7->clkctrl + CLKCTRL_VID_CLK0_CTRL2);
	clk_bits(t7, CLKCTRL_HTX_CLK_CTRL1, 1, 24, 1);
	v = (readl(t7->clkctrl + CLKCTRL_VID_CLK0_DIV) >> 24) & 0xf;
	clk_bits(t7, CLKCTRL_HDMI_CLK_CTRL, v, 20, 4);

	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 0, 16, 3);

	clk_bits(t7, CLKCTRL_VIID_CLK0_DIV, 0, 12, 4);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL, 1, 0, 1);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 3, 1);

	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 10, 1);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 9, 1);
	clk_bits(t7, CLKCTRL_VID_CLK0_CTRL2, 1, 5, 1);
	writel(0, t7->clkctrl + CLKCTRL_ENC_HDMI_CLK_CTRL);
	clk_bits(t7, CLKCTRL_ENC_HDMI_CLK_CTRL, 1, 20, 1);
	clk_bits(t7, CLKCTRL_ENC_HDMI_CLK_CTRL, 1, 12, 1);
	clk_bits(t7, CLKCTRL_ENC_HDMI_CLK_CTRL, 1, 4, 1);

	drm_dbg(&t7->drm, "hpll %u kHz od %u/%u/%u ctrl0 %08x\n",
		c.hpll_khz, c.od1, c.od2, c.od3,
		ana_rd(t7, ANACTRL_HDMIPLL_CTRL0));
}

static void t7_cor_pulse(struct meson_t7_drm *t7, u32 reg, u32 bit)
{
	cor_bits(t7, reg, 1, bit, 1);
	cor_bits(t7, reg, 0, bit, 1);
}

void meson_t7_hdmi_config(struct meson_t7_drm *t7,
			  const struct drm_display_mode *mode, bool is_hdmi)
{
	u32 cd = 4;

	mutex_lock(&t7->tx_lock);

	cor_bits(t7, GCP_CNTL_IVCTX, 0, 0, 1);

	top_wr(t7, HDMITX_TOP_I2C_BUSY_CNT_MAX, 30);
	top_wr(t7, HDMITX_TOP_HDCP14_MIN_SIZE,
	       BIT(31) | (240 << 16) | BIT(15) | 640);
	top_wr(t7, HDMITX_TOP_HDCP22_MIN_SIZE,
	       BIT(31) | (1080 << 16) | BIT(15) | 1920);

	t7_cor_pulse(t7, PWD_SRST_IVCTX, 0);
	t7_cor_pulse(t7, HDCP_CTRL_IVCTX, 2);
	t7_cor_pulse(t7, AON_CYP_CTL_IVCTX, 3);
	t7_cor_pulse(t7, HDCP2X_TX_SRST_IVCTX, 5);
	cor_bits(t7, PCLK2TMDS_MISC1_IVCTX, 0, 4, 1);

	top_wr(t7, HDMITX_TOP_SW_RESET, 0);
	top_wr(t7, HDMITX_TOP_TMDS_CLK_PTTN_01, 0x001f001f);
	top_wr(t7, HDMITX_TOP_TMDS_CLK_PTTN_23, 0x001f001f);
	top_wr(t7, HDMITX_TOP_TMDS_CLK_PTTN_CNTL, 1);
	top_wr(t7, HDMITX_TOP_BIST_CNTL, BIT(12));
	top_wr(t7, HDMITX_TOP_HPD_FILTER, (8 << 28) | (7 << 12));

	cor_wr(t7, P2T_CTRL_IVCTX, 0);
	cor_wr(t7, SCRCTL_IVCTX, BIT(5));
	cor_bits(t7, FRL_LINK_RATE_CONFIG_IVCTX, 0, 0, 4);
	cor_wr(t7, SW_RST_IVCTX, 0);
	cor_wr(t7, CLK_DIV_CNTRL_IVCTX, 1);
	cor_wr(t7, CLKPWD_IVCTX, 0xf4);
	cor_wr(t7, SOC_FUNC_SEL_IVCTX, 1);
	cor_wr(t7, TEST_TXCTRL_IVCTX, 0x02);
	cor_wr(t7, CLKRATIO_IVCTX, 0x8a);

	cor_wr(t7, VP_CMS_CSC0_MULTI_CSC_CONFIG_IVCTX, 0x00);
	cor_wr(t7, VP_CMS_CSC0_MULTI_CSC_CONFIG_IVCTX + 1, 0x08);
	cor_wr(t7, VP_CMS_CSC1_MULTI_CSC_CONFIG_IVCTX, 0x00);
	cor_wr(t7, VP_CMS_CSC1_MULTI_CSC_CONFIG_IVCTX + 1, 0x08);

	cor_wr(t7, VP_INPUT_MASK_IVCTX,
	       ((6 - cd) << 4) | ((6 - cd) << 2) | (6 - cd));
	cor_wr(t7, VP_OUTPUT_MAPPING_IVCTX, ((2 << 9) | (1 << 6)) & 0xff);
	cor_wr(t7, VP_OUTPUT_MAPPING_IVCTX + 1, ((2 << 9) | (1 << 6)) >> 8);
	cor_wr(t7, VP_OUTPUT_MASK_IVCTX, 0);
	cor_wr(t7, VTEM_CTRL_IVCTX, 0x04);

	top_wr(t7, HDMITX_TOP_HS_INTR_CNTL, 0x10);
	top_wr(t7, HDMITX_TOP_SEC_VIDEO_OVR,
	       (0xef << 22) | (0xcd << 12) | (0xab << 2));
	top_wr(t7, HDMITX_TOP_HDCP14_MIN_SIZE, 0);
	top_wr(t7, HDMITX_TOP_HDCP22_MIN_SIZE, 0);
	top_wr(t7, HDMITX_TOP_HV_ACTIVE,
	       (mode->vdisplay << 16) | mode->hdisplay);

	cor_bits(t7, PWD_SRST_IVCTX, 3, 1, 2);
	cor_bits(t7, PWD_SRST_IVCTX, 0, 1, 2);

	cor_bits(t7, TPI_SC_IVCTX, is_hdmi, 0, 1);

	mutex_unlock(&t7->tx_lock);
}

void meson_t7_hdmi_write_infoframe(struct meson_t7_drm *t7, u8 bank,
				   const u8 *buf, size_t len)
{
	unsigned int i;

	mutex_lock(&t7->tx_lock);
	cor_wr(t7, TPI_INFO_FSEL_IVCTX, bank);
	for (i = 0; i < 31; i++)
		cor_wr(t7, TPI_INFO_B0_IVCTX + i, i < len ? buf[i] : 0);
	cor_wr(t7, TPI_INFO_EN_IVCTX, 0xe0);
	mutex_unlock(&t7->tx_lock);
}

void meson_t7_hdmi_clear_infoframe(struct meson_t7_drm *t7, u8 bank)
{
	mutex_lock(&t7->tx_lock);
	cor_wr(t7, TPI_INFO_FSEL_IVCTX, bank);
	cor_wr(t7, TPI_INFO_EN_IVCTX, 0);
	mutex_unlock(&t7->tx_lock);
}

static void t7_audio_mute(struct meson_t7_drm *t7, bool mute)
{
	cor_wr(t7, AUD_EN_IVCTX, mute ? 0 : 3);
	cor_bits(t7, AUDP_TXCTRL_IVCTX, mute, 7, 1);
	cor_bits(t7, TPI_AUD_CONFIG_IVCTX, mute, 4, 1);
}

void meson_t7_hdmi_audio_mute(struct meson_t7_drm *t7, bool mute)
{
	mutex_lock(&t7->tx_lock);
	t7_audio_mute(t7, mute);
	mutex_unlock(&t7->tx_lock);
}

void meson_t7_hdmi_audio_set(struct meson_t7_drm *t7)
{
	const struct t7_hdmi_audio *a = &t7->audio;
	unsigned int n, cts, div, lanes, i;

	/*
	 * The TX measures CTS itself (FREQ_SVAL is 0); only N is programmed.
	 * The audio master clock is fclk_div3 divided down to at least
	 * 768 * fs, as the vendor kernel does: it only has to be fast enough
	 * to sample the I2S input, so it does not need to be exact.
	 */
	drm_hdmi_acr_get_n_cts(a->tmds_rate, a->rate, &n, &cts);
	div = T7_FCLK_DIV3_KHZ / (768 * (a->rate / 1000));
	lanes = GENMASK(DIV_ROUND_UP(a->channels, 2) - 1, 0);

	mutex_lock(&t7->tx_lock);

	cor_bits(t7, AIP_RST_IVCTX, 1, 0, 1);
	clk_bits(t7, CLKCTRL_HTX_CLK_CTRL1, (2 << 9) | BIT(8) | (div - 1),
		 0, 11);
	cor_bits(t7, SPDIF_SSMPL2_IVCTX, 0, 5, 1);
	top_wr(t7, HDMITX_TOP_CLK_CNTL,
	       top_rd(t7, HDMITX_TOP_CLK_CNTL) & ~HDMITX_TOP_CLK_AUD_MCLK_SPDIF);

	cor_wr(t7, AIP_HDMI2MHL_IVCTX, 0);
	cor_wr(t7, PKT_FILTER_0_IVCTX, 0x02);
	cor_wr(t7, ASRC_IVCTX, 0);
	cor_wr(t7, VP_INPUT_SYNC_ADJUST_CONFIG_IVCTX, 0x01);
	cor_wr(t7, AUDP_TXCTRL_IVCTX, BIT(7) | ((a->channels > 2) << 1));

	cor_bits(t7, ACR_CTS_CLK_DIV_IVCTX, 0, 4, 1);
	cor_wr(t7, ACR_CTRL_IVCTX, 0x02);
	cor_wr(t7, N_SVAL1_IVCTX, n & 0xff);
	cor_wr(t7, N_SVAL2_IVCTX, (n >> 8) & 0xff);
	cor_wr(t7, N_SVAL3_IVCTX, (n >> 16) & 0xff);
	cor_wr(t7, FREQ_SVAL_IVCTX, 0);

	cor_wr(t7, TPI_AUD_CONFIG_IVCTX, 3 << 6);
	cor_wr(t7, I2S_IN_MAP_IVCTX, 0xe4);
	cor_wr(t7, I2S_IN_CTRL_IVCTX, 0x20);
	cor_wr(t7, I2S_IN_SIZE_IVCTX, 0x0b);
	for (i = 0; i < T7_AUDIO_CHST_LEN; i++)
		cor_wr(t7, I2S_CHST0_IVCTX + i, a->chst[i]);
	cor_wr(t7, SPDIF_ERTH_IVCTX, 0);
	cor_wr(t7, AUD_MODE_IVCTX, lanes << 4);
	cor_wr(t7, AUD_EN_IVCTX, 3);

	cor_bits(t7, AIP_RST_IVCTX, 0, 0, 1);
	t7_audio_mute(t7, a->muted);

	mutex_unlock(&t7->tx_lock);

	drm_dbg(&t7->drm, "audio %u Hz %u ch, N %u CTS %u, tmds %llu\n",
		a->rate, a->channels, n, cts, a->tmds_rate);
}

void meson_t7_hdmi_phy_on(struct meson_t7_drm *t7,
			  const struct drm_display_mode *mode)
{
	int i;

	ana_wr(t7, ANACTRL_HDMIPHY_CTRL0, 0);
	ana_bits(t7, ANACTRL_HDMIPHY_CTRL1, 0x0390, 16, 16);
	ana_bits(t7, ANACTRL_HDMIPHY_CTRL1, 0, 0, 4);
	for (i = 0; i < 2; i++) {
		ana_bits(t7, ANACTRL_HDMIPHY_CTRL1, 0xf, 0, 4);
		usleep_range(2000, 2500);
		ana_bits(t7, ANACTRL_HDMIPHY_CTRL1, 0xe, 0, 4);
		usleep_range(2000, 2500);
	}

	ana_wr(t7, ANACTRL_HDMIPHY_CTRL5, 0x3);
	ana_wr(t7, ANACTRL_HDMIPHY_CTRL0, 0x33eb4252);
	ana_wr(t7, ANACTRL_HDMIPHY_CTRL3, 0x2ab0ff3b);

	drm_dbg(&t7->drm, "phy ctrl0 %08x ctrl1 %08x pll %08x\n",
		ana_rd(t7, ANACTRL_HDMIPHY_CTRL0),
		ana_rd(t7, ANACTRL_HDMIPHY_CTRL1),
		ana_rd(t7, ANACTRL_HDMIPLL_CTRL0));
}

/*
 * The HDMI PLL is read-only in the clock driver (as on the G12A), so the
 * display switches it off itself.
 */
void meson_t7_hdmi_disable(struct meson_t7_drm *t7)
{
	ana_wr(t7, ANACTRL_HDMIPHY_CTRL0, 0);
	ana_wr(t7, ANACTRL_HDMIPHY_CTRL3, 0);
	ana_wr(t7, ANACTRL_HDMIPHY_CTRL5, 0);
	ana_wr(t7, ANACTRL_HDMIPLL_CTRL0, 0);
}

enum drm_mode_status meson_t7_hdmi_clock_valid(unsigned long long tmds_rate)
{
	struct t7_hdmi_clk c;

	if (tmds_rate % 1000 ||
	    !t7_hdmi_calc_clk(div_u64(tmds_rate, 1000), &c))
		return MODE_CLOCK_RANGE;

	return MODE_OK;
}

bool meson_t7_hdmi_hpd(struct meson_t7_drm *t7)
{
	return readl(t7->padctrl + PADCTRL_GPIOW_I) & BIT(T7_HPD_GPIOW_BIT);
}

/* Wait for the DDC engine to start, then to finish the transfer. */
static int t7_ddc_wait(struct meson_t7_drm *t7)
{
	unsigned int st;

	regmap_read_poll_timeout(t7->cor, DDC_STATUS_IVCTX, st, st & BIT(4),
				 20, 4000);
	return regmap_read_poll_timeout(t7->cor, DDC_STATUS_IVCTX, st,
					!(st & BIT(4)), 50, 100000);
}

static int t7_read_edid_block(void *data, u8 *buf, unsigned int block,
			      size_t len)
{
	struct meson_t7_drm *t7 = data;
	unsigned int start = block * EDID_LENGTH;
	unsigned int off, i;
	int ret = 0;

	mutex_lock(&t7->tx_lock);

	cor_wr(t7, LM_DDC_IVCTX, 0x80);
	cor_wr(t7, DDC_CMD_IVCTX, 0x09);
	cor_wr(t7, DDC_ADDR_IVCTX, 0xa0);
	cor_wr(t7, DDC_SEGM_IVCTX, start >> 8);

	for (off = 0; off < len; off += 8) {
		unsigned int pos = start + off;

		cor_wr(t7, DDC_OFFSET_IVCTX, pos & 0xff);
		cor_wr(t7, DDC_DIN_CNT1_IVCTX, 8);
		cor_wr(t7, DDC_DIN_CNT2_IVCTX, 0);
		cor_wr(t7, DDC_CMD_IVCTX, 0x04);

		ret = t7_ddc_wait(t7);
		if (ret)
			break;

		for (i = 0; i < 8 && off + i < len; i++)
			buf[off + i] = cor_rd(t7, DDC_DATA_AON_IVCTX);
	}

	mutex_unlock(&t7->tx_lock);
	return ret;
}

const struct drm_edid *meson_t7_hdmi_read_edid(struct meson_t7_drm *t7,
					       struct drm_connector *connector)
{
	return drm_edid_read_custom(connector, t7_read_edid_block, t7);
}

void meson_t7_hdmi_init(struct meson_t7_drm *t7)
{
	mutex_lock(&t7->tx_lock);
	t7_hdmi_hwp_init(t7);
	top_wr(t7, HDMITX_TOP_HPD_FILTER, (8 << 28) | (7 << 12));
	/*
	 * Clear stale interrupts only here: a modeset must not drop a hot
	 * plug event that is still pending.
	 */
	top_wr(t7, HDMITX_TOP_INTR_STAT_CLR, 0x1ff);
	mutex_unlock(&t7->tx_lock);
}

u32 meson_t7_hdmi_hpd_irq_status(struct meson_t7_drm *t7)
{
	u32 st;

	mutex_lock(&t7->tx_lock);
	st = top_rd(t7, HDMITX_TOP_INTR_STAT) &
	     (HDMITX_TOP_INTR_HPD_RISE | HDMITX_TOP_INTR_HPD_FALL);
	if (st)
		top_wr(t7, HDMITX_TOP_INTR_STAT_CLR, st);
	mutex_unlock(&t7->tx_lock);

	return st;
}
