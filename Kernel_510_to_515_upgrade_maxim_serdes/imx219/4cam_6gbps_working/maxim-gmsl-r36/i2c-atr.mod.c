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
	.arch = MODULE_ARCH_INIT,
};

#ifdef CONFIG_RETPOLINE
MODULE_INFO(retpoline, "Y");
#endif

static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x24d702c7, "module_layout" },
	{ 0x9f703e67, "kmalloc_caches" },
	{ 0x9dd12f30, "__dev_fwnode" },
	{ 0xeb233a45, "__kmalloc" },
	{ 0x1fdc7df2, "_mcount" },
	{ 0xb5b54b34, "_raw_spin_unlock" },
	{ 0xab699cb4, "fwnode_handle_put" },
	{ 0x1e343eb0, "i2c_transfer" },
	{ 0xc1b9d565, "device_get_named_child_node" },
	{ 0x3213f038, "mutex_unlock" },
	{ 0xd38a49cf, "i2c_add_adapter" },
	{ 0xbb9ed3bf, "mutex_trylock" },
	{ 0x53086824, "fwnode_handle_get" },
	{ 0x2688ec10, "bitmap_zalloc" },
	{ 0x95df6106, "_dev_warn" },
	{ 0x980b8f5, "i2c_bus_type" },
	{ 0xcefb0c9f, "__mutex_init" },
	{ 0x6c6d56e0, "i2c_verify_client" },
	{ 0x4dfa8d4b, "mutex_lock" },
	{ 0xf8c82f53, "sysfs_remove_link" },
	{ 0xc42c119c, "_dev_err" },
	{ 0x5211f18e, "sysfs_create_link" },
	{ 0xc225311b, "i2c_del_adapter" },
	{ 0x4cdaa633, "fwnode_property_read_u32_array" },
	{ 0x21ce1c4b, "i2c_smbus_xfer" },
	{ 0xcf74a309, "bus_register_notifier" },
	{ 0x3ea1b6e4, "__stack_chk_fail" },
	{ 0x50524a5a, "device_set_node" },
	{ 0x31909811, "cpu_hwcap_keys" },
	{ 0xf9873a52, "kmem_cache_alloc_trace" },
	{ 0xba8fbd64, "_raw_spin_lock" },
	{ 0xca21ebd3, "bitmap_free" },
	{ 0x50aeb6e4, "device_for_each_child" },
	{ 0x4226636f, "fwnode_get_next_child_node" },
	{ 0x37a0cba, "kfree" },
	{ 0x7b37d4a7, "_find_first_zero_bit" },
	{ 0x656e4a6e, "snprintf" },
	{ 0x206fa73c, "bus_unregister_notifier" },
	{ 0x14b89635, "arm64_const_caps_ready" },
};

MODULE_INFO(depends, "");

