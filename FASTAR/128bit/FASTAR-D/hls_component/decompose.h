#include "defs.h"
#include "ap_int.h"
#include <hls_stream.h>
void ntt_1024_v2(
    const ap_uint<128> twiddles[NTT_SIZE/2],
    ap_uint<128> in[NTT_SIZE],
    ap_uint<128> out[NTT_SIZE]
);