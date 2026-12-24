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
	{ 0x86c4742b, "i2c_atr_del_adapter" },
	{ 0xc9742d7, "v4l2_async_register_subdev" },
	{ 0xf9a482f9, "msleep" },
	{ 0x1fdc7df2, "_mcount" },
	{ 0x6cd4f036, "fwnode_graph_get_remote_port_parent" },
	{ 0x63109546, "i2c_atr_set_driver_data" },
	{ 0xbf7cd260, "v4l2_fwnode_endpoint_parse" },
	{ 0x1193c7bc, "device_get_next_child_node" },
	{ 0xab699cb4, "fwnode_handle_put" },
	{ 0x4e1c948e, "regmap_exit" },
	{ 0xaa7fc772, "i2c_atr_new" },
	{ 0x2452e733, "of_node_name_eq" },
	{ 0xd488674c, "regmap_update_bits_base" },
	{ 0xb7c00bf3, "i2c_atr_set_flags" },
	{ 0xfaa82cd8, "v4l2_ctrl_handler_free" },
	{ 0x38b81527, "v4l2_ctrl_new_std" },
	{ 0xe96b75bf, "v4l2_fwnode_endpoint_alloc_parse" },
	{ 0xb048bdb3, "fwnode_graph_get_endpoint_by_id" },
	{ 0x8f22ac2f, "param_ops_bool" },
	{ 0x3213f038, "mutex_unlock" },
	{ 0x7d8e3c86, "regmap_read" },
	{ 0x6a3113dd, "fwnode_property_present" },
	{ 0xdd64e639, "strscpy" },
	{ 0x3a275063, "fwnode_property_read_string" },
	{ 0x53086824, "fwnode_handle_get" },
	{ 0x95df6106, "_dev_warn" },
	{ 0xdcb764ad, "memset" },
	{ 0xcefb0c9f, "__mutex_init" },
	{ 0xa630077c, "__v4l2_ctrl_s_ctrl_int64" },
	{ 0x8eb1c3c, "__regmap_init_i2c" },
	{ 0xab669f3d, "media_entity_pads_init" },
	{ 0x4dfa8d4b, "mutex_lock" },
	{ 0x1e6d26a8, "strstr" },
	{ 0xee806e7, "i2c_atr_add_adapter" },
	{ 0x84496a82, "i2c_unregister_device" },
	{ 0xc42c119c, "_dev_err" },
	{ 0x49ebf6d4, "v4l2_subdev_link_validate" },
	{ 0xfba90312, "v4l2_ctrl_new_int_menu" },
	{ 0x845d17cc, "_dev_info" },
	{ 0x4cdaa633, "fwnode_property_read_u32_array" },
	{ 0xa916b694, "strnlen" },
	{ 0x10319bac, "i2c_atr_get_driver_data" },
	{ 0x3ea1b6e4, "__stack_chk_fail" },
	{ 0x92997ed8, "_printk" },
	{ 0x958e5909, "i2c_atr_delete" },
	{ 0x458b6f5c, "i2c_new_dummy_device" },
	{ 0xcbd4898c, "fortify_panic" },
	{ 0xa86ec399, "fwnode_get_parent" },
	{ 0x422ffa48, "v4l2_fwnode_endpoint_free" },
	{ 0xe4b6e5c5, "v4l2_ctrl_handler_init_class" },
	{ 0xaa816c53, "v4l2_async_unregister_subdev" },
	{ 0x8221dcbd, "fwnode_graph_get_remote_endpoint" },
	{ 0x656e4a6e, "snprintf" },
	{ 0xa35e7c1e, "devm_kmalloc" },
	{ 0xfb504a0f, "param_ops_uint" },
	{ 0x4de6a938, "regmap_write" },
	{ 0xef988fb8, "of_fwnode_ops" },
	{ 0xd1a1461e, "device_property_present" },
	{ 0x8e328a95, "v4l2_i2c_subdev_init" },
};

MODULE_INFO(depends, "i2c-atr,v4l2-async,v4l2-fwnode,videodev,mc");

