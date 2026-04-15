#include "defs.h"
#include "ap_int.h"
#include <hls_stream.h>
void fri(
    const ap_uint<128> twiddles_N[DOMAIN_SIZE],
    const ap_uint<128> twiddles_small[N1/2],
    const ap_uint<128> inv_offsets[DOMAIN_SIZE],
    hls::stream<ap_uint<128>> &coef,
    const ap_uint<128> alpha[NUM_ROUNDS],
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder
);