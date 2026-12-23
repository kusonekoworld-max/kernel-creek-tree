/****************************************************************************************
 *
 * @File Name   : lct_tp_selftest.c
 * @Author      : wanghan
 * @E-mail      : <wanghan@longcheer.com>
 * @Create Time : 2018-09-30 17:34:43
 * @Description : Touchpad self-test module
 *
 ****************************************************************************************/

/*
 * INCLUDE FILES
 ****************************************************************************************
 */
#include <linux/module.h>
#include <linux/device.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <asm/uaccess.h>
#include <linux/proc_fs.h>
#include <linux/miscdevice.h>
#include <asm/uaccess.h>

/*
 * DEFINE CONFIGURATION
 ****************************************************************************************
 */
#define TP_SELF_TEST_PROC_FILE          "tp_selftest"
#define TP_SELFTEST_LOG_ENABLE
#define TP_SELFTEST_TAG                 "LCT_TP_SELFTEST"

#ifdef TP_SELFTEST_LOG_ENABLE
#define TP_LOGW(log, ...) printk(KERN_WARNING "[%s] %s (line %d): " log, TP_SELFTEST_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define TP_LOGE(log, ...) printk(KERN_ERR "[%s] %s ERROR (line %d): " log, TP_SELFTEST_TAG, __func__, __LINE__, ##__VA_ARGS__)
#else
#define TP_LOGW(log, ...) {}
#define TP_LOGE(log, ...) {}
#endif

typedef int (*tp_selftest_callback_t)(unsigned char cmd);

/*
 * GLOBAL VARIABLE DEFINITIONS
 ****************************************************************************************
 */
static tp_selftest_callback_t tp_selftest_callback_func = NULL;
static struct proc_dir_entry *tp_selftest_proc = NULL;
static bool is_in_self_test = false;
static char ft_tp_selftest_status[15] = {0};
static int lct_tp_selftest_cmd = 0;

/*
 * FUNCTION DEFINITIONS
 ****************************************************************************************
 */
static ssize_t tp_selftest_proc_read(struct file *file, char __user *buf, size_t size, loff_t *ppos)
{
	ssize_t cnt = 0;
	char *page = NULL;

	if (*ppos)
		return 0;

	if (!tp_selftest_callback_func) {
		TP_LOGW("The TP is not support self test func\n");
		return -ENODEV;
	}

	TP_LOGW("tp self test count = %d\n", lct_tp_selftest_cmd);

	page = kzalloc(128, GFP_KERNEL);
	if (IS_ERR_OR_NULL(page))
		return -ENOMEM;

	if (ft_tp_selftest_status[0] == 0) {
		TP_LOGW("self test result unknow\n");
		cnt = sprintf(page, "0\n");
	} else {
		cnt = sprintf(page, "%s\n", ft_tp_selftest_status);
	}

	cnt = simple_read_from_buffer(buf, size, ppos, page, cnt);
	if (*ppos != cnt)
		*ppos = cnt;
	TP_LOGW("page=%s, cnt=%d\n", page, (int)cnt);

	kfree(page);
	return cnt;
}

static ssize_t tp_selftest_proc_write(struct file *file, const char __user *buf, size_t size, loff_t *ppos)
{
	int ret = 0;
	char cmd[16] = {0};

	if (copy_from_user(cmd, buf, size)) {
		TP_LOGE("copy_from_user() fail.\n");
		return -EFAULT;
	}

	if (!tp_selftest_callback_func) {
		TP_LOGW("The TP is not support self test func\n");
		return -ENODEV;
	}

	if (strncmp(cmd, "mmi", 3) == 0) {
		TP_LOGW("Longcheer MMI TP self-test ...\n");
		lct_tp_selftest_cmd = 0;
	} else if (strncmp(cmd, "i2c", 3) == 0) {
		TP_LOGW("Xiaomi TP i2c self-test ...\n");
		lct_tp_selftest_cmd = 1;
	} else if (strncmp(cmd, "open", 4) == 0) {
		TP_LOGW("Xiaomi TP open self-test ...\n");
		lct_tp_selftest_cmd = 2;
	} else if (strncmp(cmd, "short", 5) == 0) {
		TP_LOGW("Xiaomi TP short self-test ...\n");
		lct_tp_selftest_cmd = 3;
	} else {
		TP_LOGW("Unknow command\n");
		return -EINVAL;
	}

	is_in_self_test = true;
	ret = tp_selftest_callback_func(lct_tp_selftest_cmd);
	if (ret == 1) {
		TP_LOGW("self test success\n");
		strcpy(ft_tp_selftest_status, "success");
	} else {
		TP_LOGW("self test failed\n");
		strcpy(ft_tp_selftest_status, "failed");
	}
	is_in_self_test = false;

	return size;
}

static const struct proc_ops tp_selftest_proc_fops = {
	.proc_read	= tp_selftest_proc_read,
	.proc_write	= tp_selftest_proc_write,
};

int init_lct_tp_selftest(tp_selftest_callback_t callback)
{
	tp_selftest_callback_func = callback;
	tp_selftest_proc = proc_create_data(TP_SELF_TEST_PROC_FILE, 0666, NULL, &tp_selftest_proc_fops, NULL);
	if (IS_ERR_OR_NULL(tp_selftest_proc)) {
		TP_LOGE("create /proc/%s failed\n", TP_SELF_TEST_PROC_FILE);
		return -1;
	}
	TP_LOGW("create /proc/%s success\n", TP_SELF_TEST_PROC_FILE);

	return 0;
}
EXPORT_SYMBOL(init_lct_tp_selftest);

void uninit_lct_tp_selftest(void)
{
	if (tp_selftest_proc != NULL) {
		remove_proc_entry(TP_SELF_TEST_PROC_FILE, NULL);
		tp_selftest_proc = NULL;
	}
	tp_selftest_callback_func = NULL;
}
EXPORT_SYMBOL(uninit_lct_tp_selftest);

MODULE_DESCRIPTION("TP selftest driver");
MODULE_LICENSE("GPL");
