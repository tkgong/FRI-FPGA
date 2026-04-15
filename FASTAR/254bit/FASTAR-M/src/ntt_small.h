#include "defs.h"
#include <hls_stream.h>
#include "ap_int.h"
void ntt_1024(
    const ap_uint<128> twiddles[N1/2],
     ap_uint<128> in[N1],
    ap_uint<128> out[N1]
);

void ntt_decomposed(
    const ap_uint<128> twiddles_N[DOMAIN_SIZE],
    const ap_uint<128> twiddles_small[N1/2],
    hls::stream<ap_uint<128>> &in,
    hls::stream<ap_uint<128>> &out
); // decompose an 2^20 NTT to 2^10 by 2^10 TODO Make this by any decomposition to N = N1 * N2

int bit_reverse(int x, int bits);