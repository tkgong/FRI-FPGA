#include "ap_int.h"
#include <hls_stream.h>
#include "defs.h" 
ap_uint<128> fp128_reduce(ap_uint<256> x);
ap_uint<128> fp128_mul(ap_uint<128> x1, ap_uint<128> x2);
ap_uint<128> fp128_add(ap_uint<128> x1, ap_uint<128> x2);
ap_uint<128> fp128_sub(ap_uint<128> x1, ap_uint<128> x2);