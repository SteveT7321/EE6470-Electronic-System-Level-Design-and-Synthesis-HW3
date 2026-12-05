#ifndef TESTBENCH_H_
#define TESTBENCH_H_

#include <string>
#include <vector>
using namespace std;

#include <systemc>
using namespace sc_core;

#ifndef NATIVE_SYSTEMC
#include <cynw_p2p.h>
#endif

#include "filter_def.h"

class Testbench : public sc_module {
public:
  sc_in_clk i_clk;
  sc_out<bool> o_rst;
#ifndef NATIVE_SYSTEMC
  cynw_p2p<sc_dt::sc_uint<25> >::base_out o_rgb;
  cynw_p2p<sc_dt::sc_uint<25> >::base_in i_result;
#else
  sc_fifo_out<sc_dt::sc_uint<25> > o_rgb;
  sc_fifo_in<sc_dt::sc_uint<25> > i_result;
#endif

  SC_HAS_PROCESS(Testbench);

  Testbench(sc_module_name n);
  ~Testbench();

  int read_bmp(string infile_name);
  int write_bmp(string outfile_name);

  unsigned int get_width() { return width; }
  unsigned int get_height() { return height; }
  unsigned int get_bytes_per_pixel() { return bytes_per_pixel; }
  unsigned char *get_source_image() { return source_bitmap; }
  unsigned char *get_target_image() { return target_bitmap; }

private:
  unsigned int input_rgb_raw_data_offset;
  const unsigned int output_rgb_raw_data_offset;
  unsigned int width;
  unsigned int height;
  unsigned int width_bytes;
  unsigned char bits_per_pixel;
  unsigned short bytes_per_pixel;
  unsigned char *source_bitmap;
  unsigned char *target_bitmap;

  sc_time total_start_time;
  sc_time total_run_time;
  vector<sc_time> feed_times; // when the last input of each pixel was sent
  unsigned int n_output = 0;
  unsigned int total_cycles = 0;
  double throughput = 0;
  double avg_latency = 0;

  sc_dt::sc_uint<24> get_pixel(int x, int y);
  void feed_rgb();
  void fetch_result();
  unsigned int clock_cycle(sc_time time);
};
#endif
