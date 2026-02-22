/*
 * Tegra CSI5 device common APIs
 *
 * Copyright (c) 2016-2022, NVIDIA CORPORATION.  All rights reserved.
 *
 * Author: Frank Chen <frankc@nvidia.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
//OLD #include <linux/log2.h>
#include <media/csi.h>
#include <media/mc_common.h>
#include <media/csi5_registers.h>
//OLD #include "nvhost_acm.h"
#include "nvcsi/nvcsi.h"
#include "csi5_fops.h"
#include <linux/nospec.h>
#include <linux/nvhost.h>
#include <linux/tegra-capture-ivc.h>
#include "soc/tegra/camrtc-capture-messages.h"
#include <media/fusa-capture/capture-vi.h>

/* Referred from capture-scheduler.c defined in rtcpu-fw */
#define NUM_CAPTURE_CHANNELS 64

/* Temporary ids for the clients whose channel-id is not yet allocated */
#define NUM_CAPTURE_TRANSACTION_IDS 64

#define TOTAL_CHANNELS (NUM_CAPTURE_CHANNELS + NUM_CAPTURE_TRANSACTION_IDS)

// jc-
#define DEBUG

static inline u32 csi5_port_to_stream(u32 csi_port)
{
	return (csi_port < NVCSI_PORT_E) ?
		csi_port : (((csi_port - NVCSI_PORT_E) >> 1U) + NVCSI_PORT_E);
}

static int csi5_power_on(struct tegra_csi_device *csi)
{
	int err = 0;

	dev_dbg(csi->dev, "%s\n", __func__);
	printk("  jc- csi5 %s\n", __func__);

	err = nvhost_module_busy(csi->pdev);
	if (err)
		dev_err(csi->dev, "%s:cannot enable csi\n", __func__);

	return err;
}

static int csi5_power_off(struct tegra_csi_device *csi)
{
	dev_dbg(csi->dev, "%s\n", __func__);
	printk("  jc- csi5 %s\n", __func__);

	nvhost_module_idle(csi->pdev);

	return 0;
}

static int verify_capture_control_response(const uint32_t result)
{
	int err = 0;

	switch (result) {
	case CAPTURE_OK:
	{
		err = 0;
		break;
	}
	case CAPTURE_ERROR_INVALID_PARAMETER:
	{
		err = -EINVAL;
		break;
	}
	case CAPTURE_ERROR_NO_MEMORY:
	{
		err = -ENOMEM;
		break;
	}
	case CAPTURE_ERROR_BUSY:
	{
		err = -EBUSY;
		break;
	}
	case CAPTURE_ERROR_NOT_SUPPORTED:
	case CAPTURE_ERROR_NOT_INITIALIZED:
	{
		err = -EPERM;
		break;
	}
	case CAPTURE_ERROR_OVERFLOW:
	{
		err = -EOVERFLOW;
		break;
	}
	case CAPTURE_ERROR_NO_RESOURCES:
	{
		err = -ENODEV;
		break;
	}
	default:
	{
		err = -EINVAL;
		break;
	}
	}

	return err;
}

static int csi5_send_control_message(
	struct tegra_vi_channel *chan,
	struct CAPTURE_CONTROL_MSG *msg,
	uint32_t *result)
{
	int err = 0;
	struct vi_capture_control_msg vi_msg;
	(void) memset(&vi_msg, 0, sizeof(vi_msg));
	vi_msg.ptr = (uint64_t)msg;
	vi_msg.size = sizeof(*msg);
	vi_msg.response = (uint64_t)msg;

	err = vi_capture_control_message(chan, &vi_msg);
	if (err < 0)
		return err;

	return verify_capture_control_response(*result);
}

static int csi5_stream_open(struct tegra_csi_channel *chan, u32 stream_id,
	u32 csi_port)
{

	struct tegra_csi_device *csi = chan->csi;
	struct tegra_channel *tegra_chan =
			v4l2_get_subdev_hostdata(&chan->subdev);
	struct CAPTURE_CONTROL_MSG msg;
	int vi_port = 0;
	/* If the tegra_vi_channel is NULL it means that is PCL TPG usecase where fusa UMD opens the
	 * VI channel and sends channel messages but for CSI messages it uses this V4L2 path.
	 * In such a case query fusacapture KMD for the tegra_vi_channel associated with the
	 * current stream id/vc id combination.
	 * If still NULL, we are in erroroneous state, exit with error.
	 */
	if (tegra_chan->tegra_vi_channel[0] == NULL) {
		tegra_chan->tegra_vi_channel[0] = get_tegra_vi_channel(stream_id,
								tegra_chan->virtual_channel);
		if (tegra_chan->tegra_vi_channel[0] == NULL) {
			dev_err(csi->dev, "%s: VI channel not found for stream- %d vc- %d\n",
				__func__,stream_id,tegra_chan->virtual_channel);
			return -EINVAL;
		}
	}

	/* Open NVCSI stream */
	memset(&msg, 0, sizeof(msg));
	msg.header.msg_id = CAPTURE_PHY_STREAM_OPEN_REQ;

	msg.phy_stream_open_req.stream_id = stream_id;
	msg.phy_stream_open_req.csi_port = csi_port;

	if (tegra_chan->valid_ports > 1)
		vi_port = (stream_id > 0) ? 1 : 0;
	else
		vi_port = 0;

	return csi5_send_control_message(tegra_chan->tegra_vi_channel[vi_port], &msg,
							&msg.phy_stream_open_resp.result);
}

static void csi5_stream_close(struct tegra_csi_channel *chan, u32 stream_id,
	u32 csi_port)
{
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_channel *tegra_chan =
			v4l2_get_subdev_hostdata(&chan->subdev);
	int err = 0;
	int vi_port = 0;

	struct CAPTURE_CONTROL_MSG msg;

	/* Close NVCSI stream */
	memset(&msg, 0, sizeof(msg));
	msg.header.msg_id = CAPTURE_PHY_STREAM_CLOSE_REQ;

	msg.phy_stream_close_req.stream_id = stream_id;
	msg.phy_stream_close_req.csi_port = csi_port;

	if (tegra_chan->valid_ports > 1)
		vi_port = (stream_id > 0) ? 1 : 0;
	else
		vi_port = 0;

	err = csi5_send_control_message(tegra_chan->tegra_vi_channel[vi_port], &msg,
							&msg.phy_stream_open_resp.result);
	if (err < 0) {
		dev_err(csi->dev, "%s: Error in closing stream_id=%u, csi_port=%u\n",
			__func__, stream_id, csi_port);
	}

	return;
}

static int csi5_stream_set_config(struct tegra_csi_channel *chan, u32 stream_id,
	u32 csi_port, int csi_lanes)
{
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_channel *tegra_chan =
			v4l2_get_subdev_hostdata(&chan->subdev);

	struct camera_common_data *s_data = chan->s_data;
	const struct sensor_mode_properties *mode = NULL;

	unsigned int cil_settletime = 0;
	unsigned int lane_polarity = 0;

	/* jdc - for tc358743  https://forums.developer.nvidia.com/t/vi-cannot-recv-any-data-form-tc358743/264645/12  */
	unsigned int mipi_clock_rate_hz = 0;
	//unsigned int mipi_clock_rate_hz = 74250000;		// 720p60f rate
	// unsigned int mipi_clock_rate_hz = 148500000;		// 1080p60f rate
	unsigned int index = 0;
	int vi_port = 0;
    int mysize = 0;

	struct CAPTURE_CONTROL_MSG msg;
	struct nvcsi_brick_config brick_config;
	struct nvcsi_cil_config cil_config;
	u32 phy_mode = read_phy_mode_from_dt(chan);
	bool is_cphy = (phy_mode == CSI_PHY_MODE_CPHY);
	dev_dbg(csi->dev, "%s: stream_id=%u, csi_port=%u\n", __func__, stream_id, csi_port);
	printk("  jc- csi5  %s: stream_id=%u, csi_port=%u\n", __func__, stream_id, csi_port);

	/* Attempt to find the brick config from the device tree */
	if (s_data) {
		int idx = s_data->mode_prop_idx;

		dev_dbg(csi->dev, "cil_settingtime is pulled from device");
		dev_info(csi->dev, "cil_settingtime is pulled from device");
		printk("  jc- csi5 cil_settingtime is pulled from device");
		if (idx < s_data->sensor_props.num_modes) {
			mode = &s_data->sensor_props.sensor_modes[idx];
			cil_settletime = mode->signal_properties.cil_settletime;
			lane_polarity = mode->signal_properties.lane_polarity;
		} else {
			dev_dbg(csi->dev, "mode not listed in DT, use default");
			printk("  jc- csi5 mode not listed in DT, use default");
			cil_settletime = 0;
			lane_polarity = 0;
		}
	} else if (chan->of_node) {
		int err = 0;
		//OLD const char *str;
        const char *str = NULL;

		dev_dbg(csi->dev,
			"cil_settletime is pulled from device of_node");
		printk("  jc- csi5 cil_settletime is pulled from device of_node");
		err = of_property_read_string(chan->of_node, "cil_settletime",
			&str);
		if (!err) {
			err = kstrtou32(str, 10, &cil_settletime);
			if (err) {
				dev_dbg(csi->dev,
					"no cil_settletime in of_node");
				printk("  jc- csi5 no cil_settletime in of_node");
				cil_settletime = 0;
			}
		}

		/* Reset string pointer for the next property */
		str = NULL;
		err = of_property_read_string(chan->of_node, "lane_polarity",
			&str);
		if (!err) {
			err = kstrtou32(str, 10, &lane_polarity);
			if (err) {
				dev_dbg(csi->dev,
					"no cil_settletime in of_node");
				printk("  jc- csi5 no cil_settletime in of_node");
				lane_polarity = 0;
			}
		}
	}
	dev_dbg(csi->dev, "cil_setttime is %d", cil_settletime);
	printk("  jc- csi5 cil_setttime is %d", cil_settletime);

	// jc- for two cam
	if (csi_port == 0) {
		lane_polarity = 6;
	}

	/* Brick config */
	memset(&brick_config, 0, sizeof(brick_config));
	brick_config.phy_mode = (!is_cphy) ?
		NVCSI_PHY_TYPE_DPHY : NVCSI_PHY_TYPE_CPHY;
	dev_err(csi->dev, "   X-- brick_config.phy_mode : %d\n", brick_config.phy_mode );

	/* Lane polarity */
	if (!is_cphy) {
        unsigned int index = 0;
		for (index = 0; index < NVCSI_BRICK_NUM_LANES; index++)
			brick_config.lane_polarity[index] = (lane_polarity >> index) & (0x1);
	}
	dev_err(csi->dev, "   X-- brick_config.lane_polarity[index] : %d\n", brick_config.lane_polarity[index]);

	/* CIL config */
	memset(&cil_config, 0, sizeof(cil_config));
	cil_config.num_lanes = csi_lanes;
	cil_config.lp_bypass_mode = is_cphy ? 0 : 1;
	cil_config.t_hs_settle = cil_settletime;


	dev_err(csi->dev, "   X-- %s : before s_data\n", __func__);
	if (s_data && !chan->pg_mode) {
		/* jdc - orig lilne  cil_config.mipi_clock_rate = read_mipi_clk_from_dt(chan) / 1000; */
		cil_config.mipi_clock_rate = mipi_clock_rate_hz / 1000;
		dev_err(csi->dev, "   X-- using mipi_clock_rate_hz \n");
        dev_err(csi->dev, "   X-- not using csi->clk_freq = %u \n", csi->clk_freq);
	} else {
		//cil_config.mipi_clock_rate = csi->clk_freq / 1000;
		dev_err(csi->dev, "   X-- using hardcode 5940\n");
		//cil_config.mipi_clock_rate = tegra_chan->subdev[index]->bps_per_lane / 2000;
		cil_config.mipi_clock_rate = 594000000/2000;	// RCB 
	}

	/* jdc- hardcode override per v4l2 dv-timings command   */
	// cil_config.mipi_clock_rate defaults to 102 000 for 1080p  - seems low.
	// cil_config.mipi_clock_rate = 148500;	// 1080p since this is MHz 
	// cil_config.mipi_clock_rate = 27027;	// 720x480p60 since this is MHz 

	dev_err(csi->dev, "   X-- mipi_clock_rate is : %d\n", cil_config.mipi_clock_rate);


	/* Set NVCSI stream config */
    mysize  = sizeof(msg);
	memset(&msg, 0, sizeof(msg));
	dev_err(csi->dev, "   X-- sizeof(msg) is : %d\n", mysize);
	msg.header.msg_id = CAPTURE_CSI_STREAM_SET_CONFIG_REQ;

	msg.csi_stream_set_config_req.stream_id = stream_id;
	msg.csi_stream_set_config_req.csi_port = csi_port;
	msg.csi_stream_set_config_req.brick_config = brick_config;
	msg.csi_stream_set_config_req.cil_config = cil_config;

	dev_err(csi->dev, "   X-- valid ports is : %d\n", tegra_chan->valid_ports );

	if (tegra_chan->valid_ports > 1)
		vi_port = (stream_id > 0) ? 1 : 0;
	else
		vi_port = 0;

	dev_err(csi->dev, "   X-- vi port is : %d\n", vi_port );

	return csi5_send_control_message(tegra_chan->tegra_vi_channel[vi_port], &msg,
							&msg.csi_stream_set_config_resp.result);
}

static int csi5_stream_tpg_start(struct tegra_csi_channel *chan, u32 stream_id,
	u32 virtual_channel_id)
{
	int err = 0;
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_csi_port *port = &chan->ports[0];
	struct tegra_channel *tegra_chan =
		v4l2_get_subdev_hostdata(&chan->subdev);

	struct CAPTURE_CONTROL_MSG msg;
	union nvcsi_tpg_config *tpg_config = NULL;

	dev_dbg(csi->dev, "%s: stream_id=%u, virtual_channel_id=%d\n", __func__, stream_id, virtual_channel_id);
	printk("  jc- csi5 %s: stream_id=%u, virtual_channel_id=%d\n", __func__, stream_id, virtual_channel_id);

	/* Set TPG config for a virtual channel */
	memset(&msg, 0, sizeof(msg));
	msg.header.msg_id = CAPTURE_CSI_STREAM_TPG_SET_CONFIG_REQ;

	tpg_config = &(msg.csi_stream_tpg_set_config_req.tpg_config);

	csi->get_tpg_settings(port, tpg_config);
	err = csi5_send_control_message(tegra_chan->tegra_vi_channel[0], &msg,
			&msg.csi_stream_tpg_set_config_resp.result);
	if (err < 0) {
		dev_err(csi->dev, "%s: Error in TPG set config stream_id=%u, csi_port=%u\n",
			__func__, port->stream_id, port->csi_port);
	}

	/* Enable TPG on a stream */
	memset(&msg, 0, sizeof(msg));
	msg.header.msg_id = CAPTURE_CSI_STREAM_TPG_START_RATE_REQ;

	msg.csi_stream_tpg_start_rate_req.stream_id = stream_id;
	msg.csi_stream_tpg_start_rate_req.virtual_channel_id = virtual_channel_id;
	msg.csi_stream_tpg_start_rate_req.frame_rate = port->framerate;

	err = csi5_send_control_message(tegra_chan->tegra_vi_channel[0], &msg,
			&msg.csi_stream_tpg_start_resp.result);
	if (err < 0) {
		dev_err(csi->dev, "%s: Error in TPG start stream_id=%u, csi_port=%u\n",
			__func__, port->stream_id, port->csi_port);
	}

	return err;
}

static void csi5_stream_tpg_stop(struct tegra_csi_channel *chan, u32 stream_id,
	u32 virtual_channel_id)
{
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_channel *tegra_chan =
		v4l2_get_subdev_hostdata(&chan->subdev);
	int err = 0;

	struct CAPTURE_CONTROL_MSG msg;

	dev_dbg(csi->dev, "%s: stream_id=%u, virtual_channel_id=%d\n", __func__, stream_id, virtual_channel_id);
	printk(" jc- csi5 %s: stream_id=%u, virtual_channel_id=%d\n", __func__, stream_id, virtual_channel_id);

	/* Disable TPG on a stream */
	memset(&msg, 0, sizeof(msg));
	msg.header.msg_id = CAPTURE_CSI_STREAM_TPG_STOP_REQ;

	msg.csi_stream_tpg_stop_req.stream_id = stream_id;
	msg.csi_stream_tpg_stop_req.virtual_channel_id = virtual_channel_id;

	err = csi5_send_control_message(tegra_chan->tegra_vi_channel[0], &msg,
			&msg.csi_stream_tpg_stop_resp.result);
	if (err < 0) {
		dev_err(csi->dev, "%s: Error in TPG stop stream_id=%u\n",
			__func__, stream_id);
	}
}

/* Transform the user mode setting to TPG recoginzable equivalent. Gain ratio
 * supported by TPG is in range of 0.125 to 8. From userspace we multiply the
 * gain setting by 8, before v4l2 ioctl call. It is tranformed before
 * IVC message
 */
static uint32_t get_tpg_gain_ratio_setting(int gain_ratio_tpg,
                	                         uint32_t *apply_gain_ratio)
{
	uint8_t idx;
	const uint32_t tpg_gain_ratio_settings[] = {
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_ONE_EIGHTH,
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_ONE_FOURTH,
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_HALF,
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_NONE,
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_TWO_TO_ONE,
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_FOUR_TO_ONE,
		CAPTURE_CSI_STREAM_TPG_GAIN_RATIO_EIGHT_TO_ONE};

	idx = order_base_2(gain_ratio_tpg);
	if (idx >= ARRAY_SIZE(tpg_gain_ratio_settings))
		return -EINVAL;

	*apply_gain_ratio = tpg_gain_ratio_settings[idx];
	return 0;

//OLD 	return tpg_gain_ratio_settings[order_base_2(gain_ratio_tpg)];
}

int csi5_tpg_set_gain(struct tegra_csi_channel *chan, int gain_ratio_tpg)
{
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_csi_port *port = &chan->ports[0];
	struct tegra_channel *tegra_chan =
		v4l2_get_subdev_hostdata(&chan->subdev);
	int err = 0;
	int vi_port = 0;
	struct CAPTURE_CONTROL_MSG msg;

	if (!chan->pg_mode) {
		dev_err(csi->dev, "Gain to be set only in TPG mode\n");
		return -EINVAL;
	}

//OLD	if (tegra_chan->tegra_vi_channel == NULL) {
    if (tegra_chan->tegra_vi_channel[0] == NULL) {
		/* We come here during initial v4l2 ctrl setup during TPG LKM
		 * loading
		 */
		dev_dbg(csi->dev, "VI channel is not setup yet\n");
		printk("   jc- csi5 VI channel is not setup yet\n");
		return 0;
	}

	(void)memset(&msg, 0, sizeof(msg));
	msg.header.msg_id = CAPTURE_CSI_STREAM_TPG_APPLY_GAIN_REQ;
	msg.csi_stream_tpg_apply_gain_req.stream_id = port->stream_id;
	msg.csi_stream_tpg_apply_gain_req.virtual_channel_id =
		port->virtual_channel_id;

    err = get_tpg_gain_ratio_setting(gain_ratio_tpg,
		&msg.csi_stream_tpg_apply_gain_req.gain_ratio);
	if (err < 0) {
		dev_err(csi->dev, "%s: Error in setting TPG gain ratio\n",
			__func__);
		return err;
	}

//OLD	msg.csi_stream_tpg_apply_gain_req.gain_ratio = get_tpg_gain_ratio_setting(gain_ratio_tpg);
//OLD	vi_port = (tegra_chan->valid_ports > 1) ? port->stream_id : 0;

	err = csi5_send_control_message(tegra_chan->tegra_vi_channel[vi_port], &msg,
			&msg.csi_stream_tpg_apply_gain_resp.result);
	if (err < 0) {
		dev_err(csi->dev, "%s: Error in setting TPG gain stream_id=%u, csi_port=%u\n",
			__func__, port->stream_id, port->csi_port);
	}

	return err;
}

static int csi5_start_streaming(struct tegra_csi_channel *chan, int port_idx)
{
	int err = 0, num_lanes;
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_csi_port *port = &chan->ports[port_idx];
	u32 csi_pt, st_id, vc_id;

	if (chan->pg_mode) {
		csi_pt = NVCSI_PORT_UNSPECIFIED;
		st_id = port->stream_id;
	} else {
		csi_pt = port->csi_port;
		st_id = csi5_port_to_stream(port->csi_port);
	}
	vc_id = port->virtual_channel_id;
	num_lanes = port->lanes;

	dev_dbg(csi->dev, "%s: csi_pt=%u, st_id=%u, vc_id=%u, pg_mode=0x%x\n", __func__, csi_pt, st_id, vc_id, chan->pg_mode);
	printk("  jc- csi5  %s:  csi_pt=%u, st_id=%u, vc_id=%u, pg_mode=0x%x\n", __func__, csi_pt, st_id, vc_id, chan->pg_mode);

	if (!chan->pg_mode)
		csi5_stream_set_config(chan, st_id, csi_pt, num_lanes);

	csi5_stream_open(chan, st_id, csi_pt);

	if (chan->pg_mode) {
		err = csi5_stream_tpg_start(chan, st_id, vc_id);
		if (err)
			return err;
	}

	return err;
}

static void csi5_stop_streaming(struct tegra_csi_channel *chan, int port_idx)
{
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_csi_port *port = &chan->ports[port_idx];
	u32 csi_pt, st_id, vc_id;

	if (chan->pg_mode) {
		csi_pt = NVCSI_PORT_UNSPECIFIED;
		st_id = port->stream_id;
	} else {
		csi_pt = port->csi_port;
		st_id = csi5_port_to_stream(port->csi_port);
	}
	vc_id = port->virtual_channel_id;

	dev_dbg(csi->dev, "%s: csi_pt=%u, st_id=%u, vc_id=%u, pg_mode=0x%x\n", __func__, csi_pt, st_id, vc_id, chan->pg_mode);
	printk("  jc- %s: csi5 csi_pt=%u, st_id=%u, vc_id=%u, pg_mode=0x%x\n", __func__, csi_pt, st_id, vc_id, chan->pg_mode);

	if (chan->pg_mode)
		csi5_stream_tpg_stop(chan, st_id, vc_id);

	csi5_stream_close(chan, st_id, csi_pt);
}

static int csi5_error_recover(struct tegra_csi_channel *chan, int port_idx)
{
	int err = 0;
	struct tegra_csi_device *csi = chan->csi;
	struct tegra_csi_port *port = &chan->ports[0];

	csi5_stop_streaming(chan, port_idx);

	err = csi5_start_streaming(chan, port_idx);
	if (err) {
		dev_err(csi->dev, "failed to restart csi stream %d\n",
			csi5_port_to_stream(port->csi_port));
	}

	return err;
}

static int csi5_mipi_cal(struct tegra_csi_channel *chan)
{
	/* Camera RTCPU handles MIPI calibration */
	return 0;
}

static int csi5_hw_init(struct tegra_csi_device *csi)
{
	dev_dbg(csi->dev, "%s\n", __func__);
	printk("  jc- csi5 %s\n", __func__);

	csi->iomem[0] = csi->iomem_base + CSI5_TEGRA_CSI_STREAM_0_BASE;
	csi->iomem[1] = csi->iomem_base + CSI5_TEGRA_CSI_STREAM_2_BASE;
	csi->iomem[2] = csi->iomem_base + CSI5_TEGRA_CSI_STREAM_4_BASE;

	return 0;
}

struct tegra_csi_fops csi5_fops = {
	.csi_power_on = csi5_power_on,
	.csi_power_off = csi5_power_off,
	.csi_start_streaming = csi5_start_streaming,
	.csi_stop_streaming = csi5_stop_streaming,
	.csi_error_recover = csi5_error_recover,
	.mipical = csi5_mipi_cal,
	.hw_init = csi5_hw_init,
	.tpg_set_gain = csi5_tpg_set_gain,
};

EXPORT_SYMBOL(csi5_fops);
