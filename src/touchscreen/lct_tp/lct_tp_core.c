/****************************************************************************************
 *
 * @File Name   : lct_tp_core.c
 * @Author      : wugang
 * @E-mail      : <wugang@longcheer.com>
 * @Create Time : 2025-03-05 17:34:43
 * @Description : lct tp driver.
 *
 ****************************************************************************************/

#include "lct_tp_core.h"

static int __init lct_tp_core_init(void)
{
	TP_LOGW("init");
	return 0;
}

static void __exit lct_tp_core_exit(void)
{
	TP_LOGW("exit");
	return;
}

module_init(lct_tp_core_init);
module_exit(lct_tp_core_exit);

MODULE_DESCRIPTION("Longcheer Touchpad Driver Core");
MODULE_LICENSE("GPL");
