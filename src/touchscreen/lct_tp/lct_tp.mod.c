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
	{ 0x222dd63, "module_layout" },
	{ 0xdcb764ad, "memset" },
	{ 0xc2c193d2, "__stack_chk_fail" },
	{ 0xfb83a2a6, "_dev_err" },
	{ 0x3b6c41ea, "kstrtouint" },
	{ 0x87326190, "of_property_read_string" },
	{ 0x8c05688, "sysfs_remove_group" },
	{ 0x5b93a483, "sysfs_remove_link" },
	{ 0x38677ca, "sysfs_create_link" },
	{ 0x1da5bdd1, "sysfs_create_group" },
	{ 0x4b0a3f52, "gic_nonsecure_priorities" },
	{ 0x77c1b75a, "cpu_hwcaps" },
	{ 0xd14fef22, "cpu_hwcap_keys" },
	{ 0x14b89635, "arm64_const_caps_ready" },
	{ 0x12a4e128, "__arch_copy_from_user" },
	{ 0x6cbbfc54, "__arch_copy_to_user" },
	{ 0x88db9f48, "__check_object_size" },
	{ 0x96848186, "scnprintf" },
	{ 0xf4db35bc, "stpcpy" },
	{ 0x98cf60b3, "strlen" },
	{ 0x60480c78, "proc_create_data" },
	{ 0xe914e41e, "strcpy" },
	{ 0xeb233a45, "__kmalloc" },
	{ 0x3c3ff9fd, "sprintf" },
	{ 0xbcab6ee6, "sscanf" },
	{ 0xbb4f4766, "simple_write_to_buffer" },
	{ 0x619cb7dd, "simple_read_from_buffer" },
	{ 0x7fac5fcb, "remove_proc_entry" },
	{ 0x1453ea4b, "proc_create" },
	{ 0x4411a445, "__cfi_slowpath_diag" },
	{ 0xea0fd5fe, "kmalloc_caches" },
	{ 0x37a0cba, "kfree" },
	{ 0x160c9308, "of_find_node_opts_by_path" },
	{ 0x82bb0350, "of_get_property" },
	{ 0x5239aaef, "kmem_cache_alloc_trace" },
	{ 0x1e6d26a8, "strstr" },
	{ 0x92997ed8, "_printk" },
	{ 0xdf7a4c69, "__ubsan_handle_cfi_check_fail_abort" },
};

MODULE_INFO(depends, "");


MODULE_INFO(scmversion, "gd7b2f01c3226");
