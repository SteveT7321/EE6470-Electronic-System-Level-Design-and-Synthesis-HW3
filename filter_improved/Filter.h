#ifndef FILTER_H_
#define FILTER_H_
#include <systemc>
using namespace sc_core;

#ifndef NATIVE_SYSTEMC
#include <cynw_p2p.h>
#endif

#include "filter_def.h"

typedef sc_dt::sc_uint<8> pixel_t;

class Filter : public sc_module {
public:
  sc_in_clk i_clk;
  sc_in<bool> i_rst;
#ifndef NATIVE_SYSTEMC
  cynw_p2p<sc_dt::sc_uint<25> >::in i_rgb;
  cynw_p2p<sc_dt::sc_uint<25> >::out o_result;
#else
  sc_fifo_in<sc_dt::sc_uint<25> > i_rgb;
  sc_fifo_out<sc_dt::sc_uint<25> > o_result;
#endif

  SC_HAS_PROCESS(Filter);
  Filter(sc_module_name n);
  ~Filter();

private:
  void do_filter();
  pixel_t median9(pixel_t p[9]);

  // 5x5 pixel window, one array per colour channel ([row][column])
  pixel_t win_r[WIN][WIN], win_g[WIN][WIN], win_b[WIN][WIN];
  // 3x3 medians centred on the output pixel and its 8 neighbours
  pixel_t med_r[MASK_Y][MASK_X], med_g[MASK_Y][MASK_X], med_b[MASK_Y][MASK_X];
};
#endif
