#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
int bit_reverse(int x, int bits);
template<int STAGE, int N>
void ntt_stage_radix2(
    const ap_uint<128> twiddles[N/2],
    ap_uint<128> in[N],
    ap_uint<128> out[N]
);
void ntt_N1(
    const ap_uint<128> twiddles[N1/2],
    ap_uint<128> in[N1],
    ap_uint<128> out[N1]
);
void butterfly_dif(
    ap_uint<128> a_in,
    ap_uint<128> b_in,
    ap_uint<128> twiddle,
    ap_uint<128>& a_out,
    ap_uint<128>& b_out
);

void ntt(
    // 1. SINGLE MEMORY INTERFACE (128-bit wide)
    ap_uint<128> *mem_ddr,

    // 2. OFFSETS (Where does each array live in mem_ddr?)
    // These are indices, not bytes. 
    // e.g., if Twiddles start at address 0x1000, offset = 0x1000 / 16
    int twid_offset,
    int inter_offset, // This acts as your "intermediate_ddr" base
    int evals_offset, // This acts as your "evals_ddr" base

    const ap_uint<128> twiddles_N1[N1/2],  // BRAM
    const ap_uint<128> twiddles_N2[N2/2],  // BRAM
    hls::stream<ap_uint<128>> &coef
);

void ntt_N2(
    const ap_uint<128> twiddles[N2/2],
    ap_uint<128> in[N2],
    ap_uint<128> out[N2]
);