// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 Analog Devices Inc.
 */

#include <linux/i2c-atr.h>

#include <media/v4l2-ctrls.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

#include <linux/bitops.h>

#include "max_serdes.h"

#ifndef MAX_DES_H
#define MAX_DES_H

/* TODO: remove */
#define MAX_DES_REMAPS_NUM		16

/*
 * Sink pad first: NVIDIA VI (tegra_channel_init_subdevices) walks the graph
 * from NVCSI assuming pad[source - 1] is the sink, and uses the DT port
 * number as the pad index. DT: port@0 = sink, port@1 = source.
 */
#define MAX_DES_SINK_PAD		0
#define MAX_DES_SOURCE_PAD		1
#define MAX_DES_PAD_NUM			2

extern const struct regmap_config max_des_i2c_regmap;

struct max_des_asd {
	struct v4l2_async_subdev base;
	struct max_des_subdev_priv *sd_priv;
};

#define MAX_DES_DT_VC(dt, vc) (((vc) & 0x3) << 6 | ((dt) & 0x3f))

struct max_des_dt_vc_remap {
	u8 from_dt;
	u8 from_vc;
	u8 to_dt;
	u8 to_vc;
	u8 phy;
};

struct max_des_subdev_priv {
	struct v4l2_subdev sd;
	struct v4l2_ctrl_handler ctrl_handler;
	struct v4l2_ctrl *pixel_rate_ctrl;

	unsigned int index;
	struct fwnode_handle *fwnode;

	struct max_des_priv *priv;
	const struct max_format *fmt;
	/* Full format last set on the source pad (code, size, field, colorspace). */
	struct v4l2_mbus_framefmt mbus_fmt;
	const char *label;

	struct media_pad pads[MAX_DES_PAD_NUM];

	bool active;
	unsigned int pipe_id;
	unsigned int phy_id;
	unsigned int src_vc_id;
	unsigned int dst_vc_id;
};

/* -------- GMSL SPEED ENUM -------- */
enum max_serdes_gmsl_version {
    MAX_SERDES_GMSL_2_3GBPS = 0,
    MAX_SERDES_GMSL_2_6GBPS = 1,
};

struct max_des_link {
	unsigned int index;
	bool enabled;
	struct max_i2c_xlate ser_xlate;
	bool ser_xlate_enabled;
	bool tunnel_mode;
	//for dynamic link lock
	enum max_serdes_gmsl_version version;
};

struct max_des_pipe {
	unsigned int index;
	unsigned int phy_id;
	unsigned int stream_id;
	unsigned int link_id;
	struct max_des_dt_vc_remap remaps[MAX_DES_REMAPS_NUM];
	unsigned int num_remaps;
	bool dbl8;
	bool dbl10;
	bool dbl12;
	bool dbl8mode;
	bool dbl10mode;
	bool enabled;
};

struct max_des_phy {
	unsigned int index;
	s64 link_frequency;
	max_mipi_csi2_t mipi;
	bool alt_mem_map8;
	bool alt2_mem_map8;
	bool alt_mem_map10;
	bool alt_mem_map12;
	bool bus_config_parsed;
	bool enabled;
};

struct max_des_ops {
	unsigned int num_phys;
	unsigned int num_pipes;
	unsigned int num_links;
	bool fix_tx_ids;
	bool supports_pipe_link_remap;
	bool supports_pipe_stream_autoselect;
	bool supports_tunnel_mode;

	//NEW one dynamic link lock
	unsigned long versions;

	int (*log_status)(struct max_des_priv *priv, const char *name);
	int (*log_pipe_status)(struct max_des_priv *priv, struct max_des_pipe *pipe,
			       const char *name);
	int (*log_phy_status)(struct max_des_priv *priv, struct max_des_phy *phy,
			      const char *name);
	int (*mipi_enable)(struct max_des_priv *priv, bool enable);
	int (*init)(struct max_des_priv *priv);
	int (*init_phy)(struct max_des_priv *priv, struct max_des_phy *phy);
	int (*init_pipe)(struct max_des_priv *priv, struct max_des_pipe *pipe);
	int (*init_link)(struct max_des_priv *priv, struct max_des_link *link);
	int (*update_pipe_remaps)(struct max_des_priv *priv, struct max_des_pipe *pipe);
	int (*select_links)(struct max_des_priv *priv, unsigned int mask);
	int (*post_init)(struct max_des_priv *priv);

	/* NEW: dynamic RX speed hook */
	int (*set_link_version)(struct max_des_priv *priv,
						struct max_des_link *link,
						enum max_serdes_gmsl_version version);
};

struct max_des_priv {
	const struct max_des_ops *ops;

	struct device *dev;
	struct i2c_client *client;
	struct regmap *regmap;

	struct i2c_atr *atr;

	unsigned int num_subdevs;
	struct mutex lock;
	bool active;

	bool pipe_stream_autoselect;
	struct max_des_phy *phys;
	struct max_des_pipe *pipes;
	struct max_des_link *links;
	struct max_des_subdev_priv *sd_privs;
};

int max_des_probe(struct max_des_priv *priv);

int max_des_remove(struct max_des_priv *priv);

static inline struct max_des_phy *max_des_phy_by_id(struct max_des_priv *priv,
						    unsigned int index)
{
	return &priv->phys[index];
}

#endif // MAX_DES_H
