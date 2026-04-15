#include "defs.h"
#include "math.h"
#include <hls_stream.h>
#include "ap_int.h"

void ntt_v1(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>> &ntt_in,
    ap_uint<128> ntt_out[DOMAIN_SIZE]
);

void ntt_v2(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>>& ntt_in,
    ap_uint<128> ntt_out[DOMAIN_SIZE]

);
void butterfly_dif(
    ap_uint<128> a_in,
    ap_uint<128> b_in,
    ap_uint<128> twiddle,
    ap_uint<128>& a_out,
    ap_uint<128>& b_out
);
void butterfly_radix4_dif(
    ap_uint<128> x0, ap_uint<128> x1, 
    ap_uint<128> x2, ap_uint<128> x3,
    ap_uint<128> tw_i,    // twiddle[i * stride]
    ap_uint<128> tw_i_q,  // twiddle[(i + QUARTER) * stride]
    ap_uint<128> tw_2i,   // twiddle[2 * i * stride]
    ap_uint<128>& y0, ap_uint<128>& y1,
    ap_uint<128>& y2, ap_uint<128>& y3
);