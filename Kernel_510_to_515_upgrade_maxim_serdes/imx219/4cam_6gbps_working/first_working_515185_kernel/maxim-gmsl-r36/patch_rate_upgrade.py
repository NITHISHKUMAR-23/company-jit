#!/usr/bin/env python3
# Adds the automatic GMSL2 3G->6G serializer rate upgrade to max_des.c / max_ser.c / max_ser.h.
# Run inside the maxim-gmsl-r36 folder: python3 patch_rate_upgrade.py
import sys
def sub(p, old, new):
    s = open(p).read()
    if new in s: print(f"{p}: already patched"); return
    if s.count(old) != 1: sys.exit(f"{p}: anchor not found ({s.count(old)}) - different driver version")
    open(p, 'w').write(s.replace(old, new)); print(f"{p}: patched")

sub('max_ser.c', '''int max_ser_wait_for_multiple(struct i2c_client *client, struct regmap *regmap,''',
'''/*
 * GMSL2 serializer TX rate, REG1 (0x01) bits [3:2]: 1 = 3 Gbps, 2 = 6 Gbps
 * (MAX96717 / MAX9295 family). Takes effect when the deserializer retrains
 * the link at the same rate.
 */
int max_ser_set_tx_rate(struct regmap *regmap, bool gbps6)
{
	return regmap_update_bits(regmap, 0x01, GENMASK(3, 2),
				  FIELD_PREP(GENMASK(3, 2), gbps6 ? 2 : 1));
}
EXPORT_SYMBOL_GPL(max_ser_set_tx_rate);

int max_ser_wait_for_multiple(struct i2c_client *client, struct regmap *regmap,''')

sub('max_ser.h', 'int max_ser_reset(struct regmap *regmap);\n',
    'int max_ser_reset(struct regmap *regmap);\n\nint max_ser_set_tx_rate(struct regmap *regmap, bool gbps6);\n')

sub('max_des.c', '''static int max_des_ser_atr_attach_client(struct i2c_atr *atr, u32 chan_id,''',
'''static bool ser_rate_upgrade = true;
module_param(ser_rate_upgrade, bool, 0644);
MODULE_PARM_DESC(ser_rate_upgrade,
		 "Switch serializers found at a lower GMSL2 rate to the highest rate (default: on)");

/*
 * A serializer strapped for 3 Gbps is only ever found at 3 Gbps: the search
 * resets it (max_ser_reset), which restores its strapped rate. RAW10 carried
 * as 16 bit needs ~2.9 Gbps per line, more than a 3 Gbps link carries, so the
 * VI sees truncated lines (PIXEL_SHORT_LINE). Raise both ends to the target
 * rate, retrain, and check the serializer still answers at its alias.
 */
static int max_des_upgrade_link_rate(struct max_des_priv *priv,
				     struct max_des_link *link, u8 addr,
				     int cur, int target)
{
	struct i2c_client *client;
	struct regmap *regmap;
	int ret;

	client = i2c_new_dummy_device(priv->client->adapter, addr);
	if (IS_ERR(client))
		return PTR_ERR(client);

	regmap = regmap_init_i2c(client, &max_ser_i2c_regmap);
	if (IS_ERR(regmap)) {
		ret = PTR_ERR(regmap);
		goto out_client;
	}

	ret = priv->ops->select_links(priv, BIT(link->index));
	if (ret)
		goto out_regmap;

	ret = max_ser_set_tx_rate(regmap, target == MAX_SERDES_GMSL_2_6GBPS);
	if (ret)
		goto out_regmap;

	ret = priv->ops->set_link_version(priv, link, target);
	if (!ret)
		ret = max_ser_wait(client, regmap, addr);

	if (ret) {
		dev_warn(priv->dev,
			 "Link %u: no lock after switching to the higher rate (%d), staying at the lower rate; "
			 "the camera may need a power cycle\\n", link->index, ret);
		priv->ops->set_link_version(priv, link, cur);
	} else {
		dev_info(priv->dev, "Link %u: serializer switched to %s\\n", link->index,
			 target == MAX_SERDES_GMSL_2_6GBPS ? "6 Gbps" : "3 Gbps");
	}

out_regmap:
	regmap_exit(regmap);
out_client:
	i2c_unregister_device(client);
	return ret;
}

static int max_des_ser_atr_attach_client(struct i2c_atr *atr, u32 chan_id,''')

sub('max_des.c', '''		if (ret) {
			dev_err(priv->dev,
				"No serializer found on link %u at any rate: %d\\n",
				link->index, ret);
			return ret;
		}
	}
''', '''		if (ret) {
			dev_err(priv->dev,
				"No serializer found on link %u at any rate: %d\\n",
				link->index, ret);
			return ret;
		}

		if (i < max) {
			dev_info(priv->dev, "Link %u: serializer found at %s\\n", link->index,
				 i == MAX_SERDES_GMSL_2_6GBPS ? "6 Gbps" : "3 Gbps");
			if (ser_rate_upgrade &&
			    !max_des_upgrade_link_rate(priv, link, alias, i, max))
				i = max;
		}
	}
''')
