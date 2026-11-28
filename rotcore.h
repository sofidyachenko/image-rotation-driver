#ifndef ROTCORE_H
#define ROTCORE_H

/*
 * Ядро алгоритма поворота. Только целые числа, без плавающей точки.
 * Углы в целых градусах, синус и косинус хранятся в формате Q15
 * (значение 1.0 соответствует 32768).
 */

#define RC_ONE   32768
#define RC_SHIFT 15
#define RC_HALF  16384

#define RC_NEAREST  0
#define RC_BILINEAR 1

/* sin(k градусов) * 32768, k = 0..90 */
static const int rc_sin_tab[91] = {
    0, 572, 1144, 1715, 2286, 2856, 3425, 3993, 4560, 5126,
    5690, 6252, 6813, 7371, 7927, 8481, 9032, 9580, 10126, 10668,
    11207, 11743, 12275, 12803, 13328, 13848, 14365, 14876, 15384, 15886,
    16384, 16877, 17364, 17847, 18324, 18795, 19261, 19720, 20174, 20622,
    21063, 21498, 21926, 22348, 22763, 23170, 23571, 23965, 24351, 24730,
    25102, 25466, 25822, 26170, 26510, 26842, 27166, 27482, 27789, 28088,
    28378, 28660, 28932, 29197, 29452, 29698, 29935, 30163, 30382, 30592,
    30792, 30983, 31164, 31336, 31499, 31651, 31795, 31928, 32052, 32166,
    32270, 32365, 32449, 32524, 32588, 32643, 32688, 32723, 32748, 32763,
    32768,
};

/* sin для угла 0..359 */
static int rc_sin(int deg)
{
	if (deg <= 90)
		return rc_sin_tab[deg];
	if (deg <= 180)
		return rc_sin_tab[180 - deg];
	if (deg <= 270)
		return -rc_sin_tab[deg - 180];
	return -rc_sin_tab[360 - deg];
}

/* cos(x) = sin(x + 90) */
static int rc_cos(int deg)
{
	return rc_sin((deg + 90) % 360);
}

/* приведение любого угла к диапазону 0..359 */
static int rc_norm_angle(int deg)
{
	int a = deg % 360;

	if (a < 0)
		a += 360;
	return a;
}

static int rc_abs(int v)
{
	return v < 0 ? -v : v;
}

/* размеры результата: габариты повёрнутого прямоугольника, с округлением вверх */
static void rc_dst_size(int w, int h, int deg, int *dw, int *dh)
{
	int c = rc_abs(rc_cos(deg));
	int s = rc_abs(rc_sin(deg));

	*dw = (w * c + h * s + RC_ONE - 1) >> RC_SHIFT;
	*dh = (w * s + h * c + RC_ONE - 1) >> RC_SHIFT;
}

/*
 * Поворот изображения по часовой стрелке на угол deg (0..359).
 * src: w x h, dst: dw x dh, формат RGB, 3 байта на пиксель.
 * Для каждого пикселя результата вычисляется координата в исходном
 * изображении (обратное отображение). Пиксели вне источника остаются
 * нулевыми (чёрными), поэтому dst должен быть обнулён заранее.
 */
static void rc_rotate(const unsigned char *src, int w, int h,
		      unsigned char *dst, int dw, int dh,
		      int deg, int method)
{
	int c = rc_cos(deg);
	int s = rc_sin(deg);
	long long cxs = (long long)(w - 1) << 14;   /* центр источника, Q15 */
	long long cys = (long long)(h - 1) << 14;
	long long cxd = (long long)(dw - 1) << 14;  /* центр результата, Q15 */
	long long cyd = (long long)(dh - 1) << 14;
	int x, y, k;

	for (y = 0; y < dh; y++) {
		long long dy = ((long long)y << 15) - cyd;

		for (x = 0; x < dw; x++) {
			long long dx = ((long long)x << 15) - cxd;
			long long sx = ((dx * c + dy * s) >> RC_SHIFT) + cxs;
			long long sy = ((dy * c - dx * s) >> RC_SHIFT) + cys;
			unsigned char *out = dst + ((long)y * dw + x) * 3;

			if (method == RC_NEAREST) {
				long long ix = (sx + RC_HALF) >> RC_SHIFT;
				long long iy = (sy + RC_HALF) >> RC_SHIFT;
				const unsigned char *p;

				if (ix < 0 || ix >= w || iy < 0 || iy >= h)
					continue;
				p = src + ((long)iy * w + ix) * 3;
				out[0] = p[0];
				out[1] = p[1];
				out[2] = p[2];
			} else {
				int x0, y0, x1, y1, fx, fy;
				const unsigned char *p00, *p10, *p01, *p11;

				if (sx < 0 || sy < 0 ||
				    sx > ((long long)(w - 1) << 15) ||
				    sy > ((long long)(h - 1) << 15))
					continue;
				x0 = (int)(sx >> RC_SHIFT);
				y0 = (int)(sy >> RC_SHIFT);
				fx = (int)(sx & (RC_ONE - 1));
				fy = (int)(sy & (RC_ONE - 1));
				x1 = (x0 + 1 < w) ? x0 + 1 : x0;
				y1 = (y0 + 1 < h) ? y0 + 1 : y0;
				p00 = src + ((long)y0 * w + x0) * 3;
				p10 = src + ((long)y0 * w + x1) * 3;
				p01 = src + ((long)y1 * w + x0) * 3;
				p11 = src + ((long)y1 * w + x1) * 3;
				for (k = 0; k < 3; k++) {
					int top = (p00[k] * (RC_ONE - fx) + p10[k] * fx + RC_HALF) >> RC_SHIFT;
					int bot = (p01[k] * (RC_ONE - fx) + p11[k] * fx + RC_HALF) >> RC_SHIFT;

					out[k] = (top * (RC_ONE - fy) + bot * fy + RC_HALF) >> RC_SHIFT;
				}
			}
		}
	}
}

#endif
