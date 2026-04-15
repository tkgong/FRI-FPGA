#include "ap_int.h"
#include <hls_stream.h>
#include "defs.h" 
ap_uint<64> fp64_reduce(ap_uint<128> x);
ap_uint<64> fp64_add(ap_uint<64> x1, ap_uint<64> x2);
ap_uint<64> fp64_mul(ap_uint<64> x1, ap_uint<64> x2);
ap_uint<128> fp128_reduce(ap_uint<256> x);
ap_uint<128> fp128_mul(ap_uint<128> x1, ap_uint<128> x2);
ap_uint<128> fp128_add(ap_uint<128> x1, ap_uint<128> x2);
ap_uint<64> fp64_sub(ap_uint<64> x1, ap_uint<64> x2);
ap_uint<128> fp128_sub(ap_uint<128> x1, ap_uint<128> x2);
void fp128_mac(ap_uint<128> a, ap_uint<128> b, ap_uint<128> c, ap_uint<128>& result);