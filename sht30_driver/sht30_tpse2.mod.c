#include <linux/module.h>
#define INCLUDE_VERMAGIC
#include <linux/build-salt.h>
#include <linux/vermagic.h>
#include <linux/compiler.h>

BUILD_SALT;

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
	{ 0xf36ea487, "module_layout" },
	{ 0xa4b8bae0, "i2c_del_driver" },
	{ 0x1e995b21, "i2c_register_driver" },
	{ 0xec98497e, "sysfs_create_group" },
	{ 0xe346f67a, "__mutex_init" },
	{ 0xf73236fc, "devm_kmalloc" },
	{ 0x314b20c8, "scnprintf" },
	{ 0x8f678b07, "__stack_chk_guard" },
	{ 0x86332725, "__stack_chk_fail" },
	{ 0x885dfb3, "_dev_err" },
	{ 0xf9a482f9, "msleep" },
	{ 0x67ea780, "mutex_unlock" },
	{ 0x37c27da3, "i2c_transfer_buffer_flags" },
	{ 0xc271c3be, "mutex_lock" },
	{ 0xefd6cf06, "__aeabi_unwind_cpp_pr0" },
	{ 0xc8abe899, "_dev_info" },
	{ 0x77995928, "sysfs_remove_group" },
};

MODULE_INFO(depends, "");

MODULE_ALIAS("i2c:sht30_tpse2");
MODULE_ALIAS("of:N*T*Csensirion,sht30");
MODULE_ALIAS("of:N*T*Csensirion,sht30C*");

MODULE_INFO(srcversion, "DCFBD8BC092B43F9BC93675");
