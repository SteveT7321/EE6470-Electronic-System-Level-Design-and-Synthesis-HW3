#ifndef FILTER_DEF_H_
#define FILTER_DEF_H_

// Median filter (3x3) followed by a weighted mean filter (3x3):
// one output pixel depends on a 5x5 input window.
#define MASK_X 3
#define MASK_Y 3
#define WIN 5
#define MASK_SUM 10

#endif
