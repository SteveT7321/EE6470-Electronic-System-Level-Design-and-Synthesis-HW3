#include <cstdio>
#include <cstdlib>
using namespace std;

#include "Testbench.h"
#ifndef NATIVE_SYSTEMC
#include <esc.h>
#endif

unsigned char header[54] = {
    0x42,          // identity : B
    0x4d,          // identity : M
    0,    0, 0, 0, // file size
    0,    0,       // reserved1
    0,    0,       // reserved2
    54,   0, 0, 0, // RGB data offset
    40,   0, 0, 0, // struct BITMAPINFOHEADER size
    0,    0, 0, 0, // bmp width
    0,    0, 0, 0, // bmp height
    1,    0,       // planes
    24,   0,       // bit per pixel
    0,    0, 0, 0, // compression
    0,    0, 0, 0, // data size
    0,    0, 0, 0, // h resolution
    0,    0, 0, 0, // v resolution
    0,    0, 0, 0, // used colors
    0,    0, 0, 0  // important colors
};

Testbench::Testbench(sc_module_name n) : sc_module(n), output_rgb_raw_data_offset(54) {
  SC_THREAD(feed_rgb);
  sensitive << i_clk.pos();
  dont_initialize();
  SC_THREAD(fetch_result);
  sensitive << i_clk.pos();
  dont_initialize();
}

Testbench::~Testbench() {
  cout << "Total run time = " << total_run_time << endl;
  cout << "Outputs = " << n_output << ", clock cycles = " << total_cycles
       << endl;
  cout << "Throughput = " << throughput << " outputs/clock" << endl;
  cout << "Average latency = " << avg_latency
       << " clocks (last input of a pixel -> its output)" << endl;
}

int Testbench::read_bmp(string infile_name) {
  FILE *fp_s = NULL; // source file handler
  fp_s = fopen(infile_name.c_str(), "rb");
  if (fp_s == NULL) {
    printf("fopen %s error\n", infile_name.c_str());
    return -1;
  }
  // move offset to 10 to find rgb raw data offset
  fseek(fp_s, 10, SEEK_SET);
  fread(&input_rgb_raw_data_offset, sizeof(unsigned int), 1, fp_s);

  // move offset to 18 to get width & height;
  fseek(fp_s, 18, SEEK_SET);
  fread(&width, sizeof(unsigned int), 1, fp_s);
  fread(&height, sizeof(unsigned int), 1, fp_s);

  // get bit per pixel
  fseek(fp_s, 28, SEEK_SET);
  fread(&bits_per_pixel, sizeof(unsigned short), 1, fp_s);
  bytes_per_pixel = bits_per_pixel / 8;

  // move offset to input_rgb_raw_data_offset to get RGB raw data
  fseek(fp_s, input_rgb_raw_data_offset, SEEK_SET);

  source_bitmap =
      (unsigned char *)malloc((size_t)width * height * bytes_per_pixel);
  if (source_bitmap == NULL) {
    printf("malloc images_s error\n");
    return -1;
  }

  target_bitmap =
      (unsigned char *)malloc((size_t)width * height * bytes_per_pixel);
  if (target_bitmap == NULL) {
    printf("malloc target_bitmap error\n");
    return -1;
  }

  fread(source_bitmap, sizeof(unsigned char),
        (size_t)(long)width * height * bytes_per_pixel, fp_s);
  fclose(fp_s);
  return 0;
}

int Testbench::write_bmp(string outfile_name) {
  FILE *fp_t = NULL;      // target file handler
  unsigned int file_size; // file size

  fp_t = fopen(outfile_name.c_str(), "wb");
  if (fp_t == NULL) {
    printf("fopen %s error\n", outfile_name.c_str());
    return -1;
  }

  // file size
  file_size = width * height * bytes_per_pixel + output_rgb_raw_data_offset;
  header[2] = (unsigned char)(file_size & 0x000000ff);
  header[3] = (file_size >> 8) & 0x000000ff;
  header[4] = (file_size >> 16) & 0x000000ff;
  header[5] = (file_size >> 24) & 0x000000ff;

  // width
  header[18] = width & 0x000000ff;
  header[19] = (width >> 8) & 0x000000ff;
  header[20] = (width >> 16) & 0x000000ff;
  header[21] = (width >> 24) & 0x000000ff;

  // height
  header[22] = height & 0x000000ff;
  header[23] = (height >> 8) & 0x000000ff;
  header[24] = (height >> 16) & 0x000000ff;
  header[25] = (height >> 24) & 0x000000ff;

  // bit per pixel
  header[28] = bits_per_pixel;

  // write header
  fwrite(header, sizeof(unsigned char), output_rgb_raw_data_offset, fp_t);

  // write image
  fwrite(target_bitmap, sizeof(unsigned char),
         (size_t)(long)width * height * bytes_per_pixel, fp_t);

  fclose(fp_t);
  return 0;
}

// Pixel (x, y) of the source image, or 0 outside the image (zero padding)
sc_dt::sc_uint<24> Testbench::get_pixel(int x, int y) {
  sc_dt::sc_uint<24> rgb = 0;
  if (x >= 0 && x < (int)width && y >= 0 && y < (int)height) {
    unsigned char *p = source_bitmap + bytes_per_pixel * (width * y + x);
    rgb.range(7, 0) = p[2];   // R
    rgb.range(15, 8) = p[1];  // G
    rgb.range(23, 16) = p[0]; // B
  }
  return rgb;
}

// For every output row y the testbench streams the columns x = -2 .. W+1 of
// the 5-row band y-2 .. y+2, one column (5 pixels, top to bottom) after the
// other.  Bit 24 marks the first pixel of a row so the filter can restart its
// column counter.  Each output needs 5 new pixels instead of 25.
void Testbench::feed_rgb() {
  const int bound = WIN / 2;
#ifndef NATIVE_SYSTEMC
  o_rgb.reset();
#endif
  o_rst.write(false);
  wait(5);
  o_rst.write(true);
  wait(1);
  total_start_time = sc_time_stamp();
  for (int y = 0; y < (int)height; ++y) {
    for (int x = -bound; x < (int)width + bound; ++x) {
      for (int v = -bound; v <= bound; ++v) {
        sc_dt::sc_uint<25> rgb = get_pixel(x, y + v);
        rgb[24] = (x == -bound && v == -bound) ? 1 : 0;
        // the last pixel of column x completes the window of output x - 2
        if (v == bound && x - bound >= 0) feed_times.push_back(sc_time_stamp());
#ifndef NATIVE_SYSTEMC
        o_rgb.put(rgb);
#else
        o_rgb.write(rgb);
        wait();
#endif
      }
    }
  }
}

void Testbench::fetch_result() {
  sc_dt::sc_uint<25> total;
  sc_time latency_sum = SC_ZERO_TIME;
#ifndef NATIVE_SYSTEMC
  i_result.reset();
#endif
  wait(5);
  wait(1);
  n_output = 0;
  for (unsigned int y = 0; y != height; ++y) {
    for (unsigned int x = 0; x != width; ++x) {
#ifndef NATIVE_SYSTEMC
      total = i_result.get();
#else
      total = i_result.read();
#endif
      latency_sum += sc_time_stamp() - feed_times[n_output];
      ++n_output;
      unsigned char *q = target_bitmap + bytes_per_pixel * (width * y + x);
      q[2] = total.range(7, 0);
      q[1] = total.range(15, 8);
      q[0] = total.range(23, 16);
    }
  }
  total_run_time = sc_time_stamp() - total_start_time;
  total_cycles = clock_cycle(total_run_time);
  throughput = (double)n_output / total_cycles;
  avg_latency = (double)clock_cycle(latency_sum) / n_output;
#ifndef NATIVE_SYSTEMC
  esc_log_latency("filter", (unsigned int)avg_latency + 1, "average_latency");
#endif
  sc_stop();
}

unsigned int Testbench::clock_cycle(sc_time time) {
  sc_clock *clk_p = dynamic_cast<sc_clock *>(i_clk.get_interface());
  return (unsigned int)(time / clk_p->period());
}
