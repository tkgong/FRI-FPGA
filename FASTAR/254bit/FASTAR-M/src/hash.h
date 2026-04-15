#include "sha3.h"
#include "ap_int.h"
void h_256b(ap_uint<256> input, ap_uint<256>& output);
void h_512b(ap_uint<256> left, ap_uint<256> right, ap_uint<256>& output);