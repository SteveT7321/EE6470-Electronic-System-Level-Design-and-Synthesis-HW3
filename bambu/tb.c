// Bambu C testbench: Bambu runs main() in software, records the arguments of
// every mm_col call and replays them in RTL co-simulation, comparing the
// return values. main() also checks mm_col against a direct (sort-based)
// implementation of the median + mean definition in reference/mm_reference.py.
#include <stdint.h>
#include <stdio.h>

#define W 12
#define H 6

uint32_t mm_col(uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4);

static uint8_t img[H][W][3];

static int px(int y, int x, int c) { // zero padded
	return (y < 0 || y >= H || x < 0 || x >= W) ? 0 : img[y][x][c];
}

static int median_at(int y, int x, int c) {
	int s[9], k = 0;
	for (int v = -1; v <= 1; ++v)
		for (int u = -1; u <= 1; ++u) s[k++] = px(y + v, x + u, c);
	for (int i = 1; i < 9; ++i) // insertion sort
		for (int j = i; j > 0 && s[j - 1] > s[j]; --j) {
			int t = s[j]; s[j] = s[j - 1]; s[j - 1] = t;
		}
	return s[4];
}

static int expected(int y, int x, int c) {
	static const int wgt[3][3] = {{1, 1, 1}, {1, 2, 1}, {1, 1, 1}};
	int sum = 0;
	for (int v = -1; v <= 1; ++v)
		for (int u = -1; u <= 1; ++u) sum += wgt[v + 1][u + 1] * median_at(y + v, x + u, c);
	return sum / 10;
}

int main(void) {
	uint32_t state = 12345u;
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
			for (int c = 0; c < 3; ++c) {
				state = 1103515245u * state + 12345u;
				img[y][x][c] = (uint8_t)(state >> 16);
			}

	int errors = 0, outputs = 0;
	for (int y = 0; y < H; ++y) {
		int x_out = 0;
		for (int x = -2; x <= W + 1; ++x) { // same order as the HW3 testbench
			uint32_t col[5];
			for (int v = 0; v < 5; ++v) {
				col[v] = 0;
				for (int c = 0; c < 3; ++c) col[v] |= (uint32_t)px(y - 2 + v, x, c) << (8 * c);
			}
			if (x == -2) col[0] |= 1u << 24;
			uint32_t r = mm_col(col[0], col[1], col[2], col[3], col[4]);
			if (!(r & (1u << 24))) continue;
			for (int c = 0; c < 3; ++c)
				errors += (int)((r >> (8 * c)) & 0xff) != expected(y, x_out, c);
			++x_out;
			++outputs;
		}
		errors += x_out != W;
	}
	printf("mm_col: %d outputs, %d mismatches\n", outputs, errors);
	return errors != 0;
}
