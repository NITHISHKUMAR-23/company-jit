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
	{ 0x8677495a, "i2c_del_driver" },
	{ 0xacd3a81f, "i2c_register_driver" },
	{ 0x4de6a938, "regmap_write" },
	{ 0x3ce1e113, "max_des_probe" },
	{ 0xdcb764ad, "memset" },
	{ 0x1b91b6c8, "__devm_regmap_init_i2c" },
	{ 0x2dad744d, "max_des_i2c_regmap" },
	{ 0x9ed01bfa, "device_get_match_data" },
	{ 0xa35e7c1e, "devm_kmalloc" },
	{ 0x3ea1b6e4, "__stack_chk_fail" },
	{ 0xf9a482f9, "msleep" },
	{ 0x7d8e3c86, "regmap_read" },
	{ 0x9de91290, "max_des_remove" },
	{ 0xc42c119c, "_dev_err" },
	{ 0xd488674c, "regmap_update_bits_base" },
	{ 0x1fdc7df2, "_mcount" },
};

MODULE_INFO(depends, "max_serdes_all");

MODULE_ALIAS("of:N*T*Cmaxim,max9296a");
MODULE_ALIAS("of:N*T*Cmaxim,max9296aC*");
MODULE_ALIAS("of:N*T*Cmaxim,max96714");
MODULE_ALIAS("of:N*T*Cmaxim,max96714C*");
