// Runs mm_top.c natively over a whole BMP (same streaming order as the HW3
// testbench) so the result can be compared with reference/mm_reference.py:
//   host_check in.bmp out.bmp
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

uint32_t mm_col(uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4);

int main(int argc, char **argv) {
	if (argc != 3) return fprintf(stderr, "usage: %s in.bmp out.bmp\n", argv[0]), 2;
	FILE *f = fopen(argv[1], "rb");
	if (!f) return perror(argv[1]), 1;
	unsigned char hdr[54];
	if (fread(hdr, 1, 54, f) != 54) return 1;
	int w = hdr[18] | hdr[19] << 8, h = hdr[22] | hdr[23] << 8;
	unsigned char *src = malloc((size_t)w * h * 3), *dst = malloc((size_t)w * h * 3);
	if (fread(src, 3, (size_t)w * h, f) != (size_t)w * h) return 1;
	fclose(f);

	for (int y = 0; y < h; ++y) {
		int x_out = 0;
		for (int x = -2; x <= w + 1; ++x) {
			uint32_t col[5];
			for (int v = 0; v < 5; ++v) {
				int yy = y - 2 + v;
				col[v] = 0;
				if (yy >= 0 && yy < h && x >= 0 && x < w)
					for (int c = 0; c < 3; ++c) col[v] |= (uint32_t)src[3 * (yy * w + x) + c] << (8 * c);
			}
			if (x == -2) col[0] |= 1u << 24;
			uint32_t r = mm_col(col[0], col[1], col[2], col[3], col[4]);
			if (!(r & (1u << 24))) continue;
			for (int c = 0; c < 3; ++c) dst[3 * (y * w + x_out) + c] = (r >> (8 * c)) & 0xff;
			++x_out;
		}
	}
	f = fopen(argv[2], "wb");
	fwrite(hdr, 1, 54, f);
	fwrite(dst, 3, (size_t)w * h, f);
	fclose(f);
	return 0;
}
