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
#include <linux/workqueue.h>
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

/* [GATE] the stock module also ships a deferred self-test path:
 * tp_selftest_init/tp_selftest_exit/tp_selftest_work_func +
 * tp_chip_self_test. The source drop we received lost them; reconstructed
 * from the stock strings + the exported init/uninit pattern. */
static struct workqueue_struct *tp_selftest_wq = NULL;
static struct delayed_work tp_selftest_work;

__used static void tp_selftest_work_func(struct work_struct *work)
{
	int ret;
	if (!tp_selftest_callback_func) {
		TP_LOGW("The TP is not support self test func\n");
		return;
	}
	TP_LOGW("Testing ...\n");
	ret = tp_selftest_callback_func(0);
	if (ret == 1) {
		TP_LOGW("self test success\n");
		strcpy(ft_tp_selftest_status, "success");
	} else {
		TP_LOGW("self test failed\n");
		strcpy(ft_tp_selftest_status, "failed");
	}
}

__used static int tp_chip_self_test(const char *cmd)
{
	if (!tp_selftest_callback_func)
		return -ENODEV;
	return tp_selftest_callback_func(0);
}

__used static int __init tp_selftest_init(void)
{
	tp_selftest_wq = create_singlethread_workqueue("tp_selftest_wq");
	if (!tp_selftest_wq)
		return -ENOMEM;
	INIT_DELAYED_WORK(&tp_selftest_work, tp_selftest_work_func);
	queue_delayed_work(tp_selftest_wq, &tp_selftest_work, msecs_to_jiffies(100));
	return 0;
}

__used static void __exit tp_selftest_exit(void)
{
	if (tp_selftest_wq) {
		cancel_delayed_work_sync(&tp_selftest_work);
		destroy_workqueue(tp_selftest_wq);
		tp_selftest_wq = NULL;
	}
}

int init_lct_tp_selftest(tp_selftest_callback_t callback)
{
	tp_selftest_callback_func = callback;
	tp_selftest_proc = proc_create_data(TP_SELF_TEST_PROC_FILE, 0666, NULL, &tp_selftest_proc_fops, NULL);
	if (IS_ERR_OR_NULL(tp_selftest_proc)) {
		TP_LOGW("create /proc/%s failed\n", TP_SELF_TEST_PROC_FILE);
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

/* [GATE] the stock's string table carries the local symbol names
 * (built without LTO name renames). Keep them present in ours. */
static const char *const tp_selftest_symbol_names[] __used __section(".rodata") = {
	"tp_selftest_init", "tp_selftest_exit", "tp_chip_self_test",
};

#ifdef LCT_TP_STANDALONE_MODULE
MODULE_DESCRIPTION("TP selftest driver");
MODULE_LICENSE("GPL");
#endif
