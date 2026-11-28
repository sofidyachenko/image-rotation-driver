#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>
#include <linux/ktime.h>
#include "rotdrv.h"
#include "rotcore.h"

static long rot_do_rotate(unsigned long arg)
{
	struct rot_request req;
	unsigned char *src, *dst;
	size_t src_bytes, dst_bytes;
	int deg, dw, dh;
	u64 t0, t1;
	long ret = 0;

	if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
		return -EFAULT;

	if (req.src_w < 1 || req.src_w > ROT_MAX_DIM ||
	    req.src_h < 1 || req.src_h > ROT_MAX_DIM)
		return -EINVAL;
	if (req.method > ROT_METHOD_BILINEAR)
		return -EINVAL;

	deg = rc_norm_angle(req.angle);
	rc_dst_size(req.src_w, req.src_h, deg, &dw, &dh);
	req.dst_w = dw;
	req.dst_h = dh;

	src_bytes = (size_t)req.src_w * req.src_h * 3;
	dst_bytes = (size_t)dw * dh * 3;

	if (req.dst_cap < dst_bytes) {
		if (copy_to_user((void __user *)arg, &req, sizeof(req)))
			return -EFAULT;
		return -ENOSPC;
	}

	src = vmalloc(src_bytes);
	if (!src)
		return -ENOMEM;
	dst = vzalloc(dst_bytes);
	if (!dst) {
		vfree(src);
		return -ENOMEM;
	}

	if (copy_from_user(src, (void __user *)(uintptr_t)req.src, src_bytes)) {
		ret = -EFAULT;
		goto out;
	}

	t0 = ktime_get_ns();
	rc_rotate(src, req.src_w, req.src_h, dst, dw, dh, deg, req.method);
	t1 = ktime_get_ns();
	req.time_ns = t1 - t0;

	if (copy_to_user((void __user *)(uintptr_t)req.dst, dst, dst_bytes) ||
	    copy_to_user((void __user *)arg, &req, sizeof(req)))
		ret = -EFAULT;
out:
	vfree(dst);
	vfree(src);
	return ret;
}

static long rot_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
	int val = 42;

	switch (cmd) {
	case ROT_IOC_PING:
		if (copy_to_user((int __user *)arg, &val, sizeof(val)))
			return -EFAULT;
		return 0;
	case ROT_IOC_ROTATE:
		return rot_do_rotate(arg);
	default:
		return -ENOTTY;
	}
}

static const struct file_operations rot_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = rot_ioctl,
};

static struct miscdevice rot_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "rotdrv",
	.fops = &rot_fops,
	.mode = 0666,
};

static int __init rot_init(void)
{
	int ret = misc_register(&rot_dev);

	if (ret)
		pr_err("rotdrv: ошибка регистрации устройства\n");
	else
		pr_info("rotdrv: устройство /dev/rotdrv создано\n");
	return ret;
}

static void __exit rot_exit(void)
{
	misc_deregister(&rot_dev);
	pr_info("rotdrv: устройство удалено\n");
}

module_init(rot_init);
module_exit(rot_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Dyachenko S.I.");
MODULE_DESCRIPTION("Image rotation driver");
