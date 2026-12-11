// SPDX-License-Identifier: GPL-2.0
/*
 * edge_kthread_chardev.c - Out-of-tree Linux misc char device driver scaffold.
 *
 * Exposes /dev/edge_telemetry with mutex-protected telemetry counter snapshots
 * and ioctl reset support for Embedded Linux SoC prototyping.
 *
 * Build against target kernel headers:
 *   make KDIR=/path/to/linux-headers ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- kmod
 */

#include <linux/fs.h>
#include <linux/init.h>
#include <linux/ioctl.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/uaccess.h>

#define EDGE_DRV_NAME       "edge_telemetry"
#define EDGE_IOCTL_MAGIC    'E'
#define EDGE_IOCTL_RESET    _IO(EDGE_IOCTL_MAGIC, 0)
#define EDGE_IOCTL_GET_SEQ  _IOR(EDGE_IOCTL_MAGIC, 1, __u32)

struct edge_drv_state {
    struct mutex lock;
    u32 read_seq;
};

static struct edge_drv_state g_edge_state;

static ssize_t edge_read(struct file *filp, char __user *buf, size_t count, loff_t *ppos)
{
    char msg[64];
    int len;
    u32 seq;

    (void)filp;
    if (*ppos > 0)
        return 0;

    if (mutex_lock_interruptible(&g_edge_state.lock))
        return -ERESTARTSYS;

    seq = ++g_edge_state.read_seq;
    mutex_unlock(&g_edge_state.lock);

    len = scnprintf(msg, sizeof(msg), "edge_telemetry seq=%u\n", seq);
    if (count < (size_t)len)
        return -EINVAL;

    if (copy_to_user(buf, msg, (size_t)len))
        return -EFAULT;

    *ppos = len;
    return len;
}

static long edge_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
    u32 seq;

    (void)filp;
    switch (cmd) {
    case EDGE_IOCTL_RESET:
        if (mutex_lock_interruptible(&g_edge_state.lock))
            return -ERESTARTSYS;
        g_edge_state.read_seq = 0;
        mutex_unlock(&g_edge_state.lock);
        return 0;

    case EDGE_IOCTL_GET_SEQ:
        if (mutex_lock_interruptible(&g_edge_state.lock))
            return -ERESTARTSYS;
        seq = g_edge_state.read_seq;
        mutex_unlock(&g_edge_state.lock);
        if (copy_to_user((u32 __user *)arg, &seq, sizeof(seq)))
            return -EFAULT;
        return 0;

    default:
        return -ENOTTY;
    }
}

static const struct file_operations edge_fops = {
    .owner = THIS_MODULE,
    .read = edge_read,
    .unlocked_ioctl = edge_ioctl,
};

static struct miscdevice edge_misc_dev = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = EDGE_DRV_NAME,
    .fops = &edge_fops,
};

static int __init edge_drv_init(void)
{
    mutex_init(&g_edge_state.lock);
    g_edge_state.read_seq = 0;
    return misc_register(&edge_misc_dev);
}

static void __exit edge_drv_exit(void)
{
    misc_deregister(&edge_misc_dev);
}

module_init(edge_drv_init);
module_exit(edge_drv_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Venkata Manohar Goplar");
MODULE_DESCRIPTION("Minimal misc char device scaffold for Embedded Edge AI");
