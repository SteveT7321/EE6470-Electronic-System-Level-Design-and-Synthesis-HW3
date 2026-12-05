#ifndef NATIVE_SYSTEMC
#include "stratus_hls.h"
#endif

#include "Filter.h"

Filter::Filter(sc_module_name n) : sc_module(n) {
  SC_THREAD(do_filter);
  sensitive << i_clk.pos();
  dont_initialize();
  reset_signal_is(i_rst, false);
#ifndef NATIVE_SYSTEMC
  i_rgb.clk_rst(i_clk, i_rst);
  o_result.clk_rst(i_clk, i_rst);
#endif
}

Filter::~Filter() {}

// Mean filter mask (sum = MASK_SUM = 10)
const sc_dt::sc_uint<2> mask[MASK_Y][MASK_X] = {{1, 1, 1}, {1, 2, 1}, {1, 1, 1}};

// Compare-exchange network that leaves the median of 9 values in p[4]
// (19 compare-exchanges; synthesizable, unlike std::sort)
const sc_dt::sc_uint<4> MED9_A[19] = {1, 4, 7, 0, 3, 6, 1, 4, 7, 0,
                                      5, 4, 3, 1, 2, 4, 4, 6, 4};
const sc_dt::sc_uint<4> MED9_B[19] = {2, 5, 8, 1, 4, 7, 2, 5, 8, 3,
                                      8, 7, 6, 4, 5, 7, 2, 4, 2};

pixel_t Filter::median9(pixel_t p[9]) {
med9_loop:
  for (int i = 0; i < 19; ++i) {
    pixel_t a = p[MED9_A[i]];
    pixel_t b = p[MED9_B[i]];
    if (a > b) {
      p[MED9_A[i]] = b;
      p[MED9_B[i]] = a;
    }
  }
  return p[4];
}

void Filter::do_filter() {
  sc_dt::sc_uint<3> count; // columns received in the current row (max 4)
  {
#ifndef NATIVE_SYSTEMC
    HLS_DEFINE_PROTOCOL("main_reset");
    i_rgb.reset();
    o_result.reset();
#endif
    count = 0;
    wait();
  }
while_1:
  while (true) {
#if !defined(NATIVE_SYSTEMC) && defined(II)
    HLS_PIPELINE_LOOP(HARD_STALL, II, "main_loop_pipeline");
#endif
    // 1. Shift the window and the medians one column to the left
  loop_shift_win:
    for (int v = 0; v < WIN; ++v) {
    loop_shift_win_u:
      for (int u = 0; u < WIN - 1; ++u) {
        win_r[v][u] = win_r[v][u + 1];
        win_g[v][u] = win_g[v][u + 1];
        win_b[v][u] = win_b[v][u + 1];
      }
    }
  loop_shift_med:
    for (int v = 0; v < MASK_Y; ++v) {
    loop_shift_med_u:
      for (int u = 0; u < MASK_X - 1; ++u) {
        med_r[v][u] = med_r[v][u + 1];
        med_g[v][u] = med_g[v][u + 1];
        med_b[v][u] = med_b[v][u + 1];
      }
    }

    // 2. Read the new right-most column (5 pixels)
  loop_read:
    for (int v = 0; v < WIN; ++v) {
      sc_dt::sc_uint<25> rgb;
#ifndef NATIVE_SYSTEMC
      {
        HLS_DEFINE_PROTOCOL("input");
        rgb = i_rgb.get();
        wait();
      }
#else
      rgb = i_rgb.read();
#endif
      if (v == 0 && rgb[24] == 1) count = 0; // first column of a new row
      win_r[v][WIN - 1] = rgb.range(7, 0);
      win_g[v][WIN - 1] = rgb.range(15, 8);
      win_b[v][WIN - 1] = rgb.range(23, 16);
    }

    // 3. Median filter: the 3 medians of the new median column
    //    (centred on window rows 1..3, window column 3)
  loop_median:
    for (int v = 0; v < MASK_Y; ++v) {
      pixel_t pr[9], pg[9], pb[9];
    loop_median_copy:
      for (int k = 0; k < 9; ++k) {
        pr[k] = win_r[v + k / 3][2 + k % 3];
        pg[k] = win_g[v + k / 3][2 + k % 3];
        pb[k] = win_b[v + k / 3][2 + k % 3];
      }
      med_r[v][MASK_X - 1] = median9(pr);
      med_g[v][MASK_X - 1] = median9(pg);
      med_b[v][MASK_X - 1] = median9(pb);
    }

    // 4. Mean filter over the 3x3 medians, once the window is complete
    if (count == 4) {
      sc_dt::sc_uint<12> sum_r = 0, sum_g = 0, sum_b = 0;
    loop_mean:
      for (int v = 0; v < MASK_Y; ++v) {
      loop_mean_u:
        for (int u = 0; u < MASK_X; ++u) {
          sum_r += med_r[v][u] * mask[v][u];
          sum_g += med_g[v][u] * mask[v][u];
          sum_b += med_b[v][u] * mask[v][u];
        }
      }
      sc_dt::sc_uint<25> total = 0;
      total.range(7, 0) = sum_r / MASK_SUM;
      total.range(15, 8) = sum_g / MASK_SUM;
      total.range(23, 16) = sum_b / MASK_SUM;
#ifndef NATIVE_SYSTEMC
      {
        HLS_DEFINE_PROTOCOL("output");
        o_result.put(total);
        wait();
      }
#else
      o_result.write(total);
#endif
    } else {
      count++;
    }
  }
}
