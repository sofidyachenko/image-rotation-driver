#ifndef ROTDRV_H
#define ROTDRV_H

#include <linux/types.h>
#include <linux/ioctl.h>

#define ROT_IOC_MAGIC 'r'
#define ROT_MAX_DIM 1024          /* максимальная ширина и высота исходного изображения */

#define ROT_METHOD_NEAREST  0     /* ближайший сосед */
#define ROT_METHOD_BILINEAR 1     /* билинейная интерполяция */

/* Запрос на поворот. Изображение: RGB, 3 байта на пиксель, строка за строкой. */
struct rot_request {
	__u64 src;       /* адрес исходного изображения (в программе) */
	__u64 dst;       /* адрес буфера для результата */
	__u32 src_w;     /* ширина исходного */
	__u32 src_h;     /* высота исходного */
	__u32 dst_cap;   /* размер буфера результата в байтах */
	__s32 angle;     /* угол в градусах, по часовой стрелке */
	__u32 method;    /* ROT_METHOD_* */
	__u32 dst_w;     /* [выход] ширина результата */
	__u32 dst_h;     /* [выход] высота результата */
	__u32 pad;
	__u64 time_ns;   /* [выход] время работы алгоритма в драйвере, нс */
};

#define ROT_IOC_PING   _IOR(ROT_IOC_MAGIC, 1, int)
#define ROT_IOC_ROTATE _IOWR(ROT_IOC_MAGIC, 2, struct rot_request)

#endif
