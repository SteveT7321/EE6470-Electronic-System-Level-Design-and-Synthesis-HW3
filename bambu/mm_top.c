// Median + mean filter for Bambu (open-source HLS, C input).
// Same algorithm and data flow as ../filter_*/Filter.cpp: one call = one
// iteration of the SystemC while loop (shift the 5x5 window, take a new
// column of 5 pixels, compute 3 new medians, output a pixel once the window
// is full).
//
// Pixels are {B[23:16], G[15:8], R[7:0]}; bit 24 of p0 marks the first column
// of a row. Return value: bit 24 = 1 when bits 23:0 hold an output pixel.
//
// Variants (-DVARIANT_x=1):
//   BASE   : loops kept rolled (unroll disabled)
//   UNROLL : every loop fully unrolled
#include <stdint.h>

#define WIN 5
#define MASK 3
#define MASK_SUM 10

#if VARIANT_UNROLL
#define LOOP _Pragma("clang loop unroll(full)")
#else
#define LOOP _Pragma("clang loop unroll(disable)")
#endif

static const uint8_t MED9_A[19] = {1, 4, 7, 0, 3, 6, 1, 4, 7, 0,
                                   5, 4, 3, 1, 2, 4, 4, 6, 4};
static const uint8_t MED9_B[19] = {2, 5, 8, 1, 4, 7, 2, 5, 8, 3,
                                   8, 7, 6, 4, 5, 7, 2, 4, 2};
static const uint8_t WEIGHT[MASK][MASK] = {{1, 1, 1}, {1, 2, 1}, {1, 1, 1}};

static uint8_t win[3][WIN][WIN]; // [channel][row][column]
static uint8_t med[3][MASK][MASK];
static uint8_t count; // columns received in the current row (max 4)

static uint8_t median9(uint8_t p[9]) {
	LOOP
	for (int i = 0; i < 19; ++i) {
		uint8_t a = p[MED9_A[i]], b = p[MED9_B[i]];
		if (a > b) {
			p[MED9_A[i]] = b;
			p[MED9_B[i]] = a;
		}
	}
	return p[4];
}

uint32_t mm_col(uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4) {
	uint32_t col[WIN] = {p0, p1, p2, p3, p4};
	if (p0 & (1u << 24)) count = 0;

	// 1. shift window and medians left, insert the new column
	LOOP
	for (int c = 0; c < 3; ++c) {
		LOOP
		for (int v = 0; v < WIN; ++v) {
			LOOP
			for (int u = 0; u < WIN - 1; ++u) win[c][v][u] = win[c][v][u + 1];
			win[c][v][WIN - 1] = (uint8_t)(col[v] >> (8 * c));
		}
		LOOP
		for (int v = 0; v < MASK; ++v) {
			LOOP
			for (int u = 0; u < MASK - 1; ++u) med[c][v][u] = med[c][v][u + 1];
		}
	}

	// 2. three new medians per channel (window rows v..v+2, columns 2..4)
	LOOP
	for (int c = 0; c < 3; ++c) {
		LOOP
		for (int v = 0; v < MASK; ++v) {
			uint8_t p[9];
			LOOP
			for (int k = 0; k < 9; ++k) p[k] = win[c][v + k / 3][2 + k % 3];
			med[c][v][MASK - 1] = median9(p);
		}
	}

	// 3. weighted mean once the window is complete
	if (count != 4) {
		++count;
		return 0;
	}
	uint32_t out = 1u << 24;
	LOOP
	for (int c = 0; c < 3; ++c) {
		uint16_t sum = 0;
		LOOP
		for (int v = 0; v < MASK; ++v) {
			LOOP
			for (int u = 0; u < MASK; ++u) sum += med[c][v][u] * WEIGHT[v][u];
		}
		out |= (uint32_t)(sum / MASK_SUM) << (8 * c);
	}
	return out;
}
