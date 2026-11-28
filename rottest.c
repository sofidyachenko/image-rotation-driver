#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "rotdrv.h"

static unsigned char *read_ppm(const char *name, int *w, int *h)
{
	FILE *f = fopen(name, "rb");
	char magic[3];
	int maxv;
	size_t n;
	unsigned char *buf;

	if (!f) {
		perror(name);
		return NULL;
	}
	if (fscanf(f, "%2s %d %d %d", magic, w, h, &maxv) != 4 ||
	    strcmp(magic, "P6") != 0 || maxv != 255 || *w < 1 || *h < 1) {
		fprintf(stderr, "%s: нужен файл PPM (P6, 8 бит на канал)\n", name);
		fclose(f);
		return NULL;
	}
	fgetc(f);   /* один пробельный символ после заголовка */
	n = (size_t)*w * *h * 3;
	buf = malloc(n);
	if (!buf || fread(buf, 1, n, f) != n) {
		fprintf(stderr, "%s: файл повреждён или слишком короткий\n", name);
		free(buf);
		fclose(f);
		return NULL;
	}
	fclose(f);
	return buf;
}

static int write_ppm(const char *name, const unsigned char *buf, int w, int h)
{
	FILE *f = fopen(name, "wb");

	if (!f) {
		perror(name);
		return -1;
	}
	fprintf(f, "P6\n%d %d\n255\n", w, h);
	fwrite(buf, 1, (size_t)w * h * 3, f);
	fclose(f);
	return 0;
}

int main(int argc, char **argv)
{
	struct rot_request req;
	unsigned char *src, *dst;
	unsigned long long total = 0;
	int w, h, fd, i, repeats = 1;
	size_t cap;

	if (argc < 5) {
		fprintf(stderr, "Использование: %s вход.ppm выход.ppm угол метод [повторов]\n"
				"  метод: 0 - ближайший сосед, 1 - билинейная\n", argv[0]);
		return 1;
	}
	if (argc > 5)
		repeats = atoi(argv[5]);
	if (repeats < 1)
		repeats = 1;

	src = read_ppm(argv[1], &w, &h);
	if (!src)
		return 1;

	cap = (size_t)(w + h) * (w + h) * 3;   /* с запасом для любого угла */
	dst = malloc(cap);
	if (!dst) {
		perror("malloc");
		return 1;
	}

	fd = open("/dev/rotdrv", O_RDWR);
	if (fd < 0) {
		perror("open /dev/rotdrv");
		return 1;
	}

	memset(&req, 0, sizeof(req));
	req.src = (unsigned long long)(unsigned long)src;
	req.dst = (unsigned long long)(unsigned long)dst;
	req.src_w = w;
	req.src_h = h;
	req.dst_cap = cap;
	req.angle = atoi(argv[3]);
	req.method = atoi(argv[4]);

	for (i = 0; i < repeats; i++) {
		if (ioctl(fd, ROT_IOC_ROTATE, &req) < 0) {
			perror("ioctl ROT_IOC_ROTATE");
			close(fd);
			return 1;
		}
		total += req.time_ns;
	}
	close(fd);

	if (write_ppm(argv[2], dst, req.dst_w, req.dst_h) < 0)
		return 1;

	printf("Исходное: %dx%d, угол: %d, метод: %s\n", w, h, req.angle,
	       req.method ? "билинейная" : "ближайший сосед");
	printf("Результат: %ux%u -> %s\n", req.dst_w, req.dst_h, argv[2]);
	printf("Время алгоритма в драйвере: %llu нс (%.3f мс), повторов: %d\n",
	       total / repeats, (double)(total / repeats) / 1e6, repeats);
	return 0;
}
