#include <linux/module.h>
#define INCLUDE_VERMAGIC
#include <linux/build-salt.h>
#include <linux/elfnote-lto.h>
#include <linux/vermagic.h>
#include <linux/compiler.h>

BUILD_SALT;
BUILD_LTO_INFO;

MODULE_INFO(vermagic, VERMAGIC_STRING);
MODULE_INFO(name, KBUILD_MODNAME);

__visible struct module __this_module
__section(".gnu.linkonce.this_module") = {
	.name = KBUILD_MODNAME,
	.init = init_module,
#ifdef CONFIG_MODULE_UNLOAD
	.exit = cleanup_module,
#endif
	.arch = MODULE_ARCH_INIT,
};

#ifdef CONFIG_RETPOLINE
MODULE_INFO(retpoline, "Y");
#endif

static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x24d702c7, "module_layout" },
	{ 0xfc17d4c2, "pinconf_generic_dt_free_map" },
	{ 0x8677495a, "i2c_del_driver" },
	{ 0xacd3a81f, "i2c_register_driver" },
	{ 0x4de6a938, "regmap_write" },
	{ 0x456475bb, "max_ser_remove" },
	{ 0x845d17cc, "_dev_info" },
	{ 0xf9a482f9, "msleep" },
	{ 0xa3de5fa6, "max_ser_probe" },
	{ 0x50717cf2, "devm_gpiochip_add_data_with_key" },
	{ 0x4e142cdb, "gpiochip_generic_config" },
	{ 0x58461464, "gpiochip_generic_free" },
	{ 0x2f1a05e5, "gpiochip_generic_request" },
	{ 0x83fcf4c4, "pinctrl_enable" },
	{ 0x9f5fd5bd, "devm_pinctrl_register_and_init" },
	{ 0x1e6d26a8, "strstr" },
	{ 0xdcb764ad, "memset" },
	{ 0x1b91b6c8, "__devm_regmap_init_i2c" },
	{ 0x2f583d9d, "max_ser_i2c_regmap" },
	{ 0x9ed01bfa, "device_get_match_data" },
	{ 0xa35e7c1e, "devm_kmalloc" },
	{ 0x92997ed8, "_printk" },
	{ 0xa6d92af, "pinconf_generic_dt_node_to_map" },
	{ 0x7d8e3c86, "regmap_read" },
	{ 0xcbf14b5d, "pinctrl_dev_get_drvdata" },
	{ 0xcfc93b2c, "gpiochip_get_data" },
	{ 0x3ea1b6e4, "__stack_chk_fail" },
	{ 0xc42c119c, "_dev_err" },
	{ 0xd488674c, "regmap_update_bits_base" },
	{ 0x1fdc7df2, "_mcount" },
};

MODULE_INFO(depends, "max_serdes_all");

MODULE_ALIAS("of:N*T*Cmaxim,max96717");
MODULE_ALIAS("of:N*T*Cmaxim,max96717C*");
MODULE_ALIAS("of:N*T*Cmaxim,max9295a");
MODULE_ALIAS("of:N*T*Cmaxim,max9295aC*");
