#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
// int bit_reverse(int x, int bits);
// template<int STAGE, int N>
// void ntt_stage_radix2(
//     const ap_uint<128> twiddles[N/2],
//     ap_uint<128> in[N],
//     ap_uint<128> out[N]
// );
// void ntt_N1(
//     const ap_uint<128> twiddles[N1/2],
//     ap_uint<128> in[N1],
//     ap_uint<128> out[N1]
// );
// void butterfly_dif(
//     ap_uint<128> a_in,
//     ap_uint<128> b_in,
//     ap_uint<128> twiddle,
//     ap_uint<128>& a_out,
//     ap_uint<128>& b_out
// );

// void ntt(
//     const ap_uint<128> twiddles[DOMAIN_SIZE],
//     const ap_uint<128> twiddles_N1[N1/2],
//     const ap_uint<128> twiddles_N2[N2/2],
//     hls::stream<ap_uint<128>> &coef,
//     ap_uint<128> eval_out[DOMAIN_SIZE],
//     ap_uint<128> *evals_ddr,
//     int ddr_offset
// );

// void ntt_N2(
//     const ap_uint<128> twiddles[N2/2],
//     ap_uint<128> in[N2],
//     ap_uint<128> out[N2]
// );

void ntt(
    data_t *twiddles_ddr,      // Pre-linearized on Host
    hls::stream<ap_uint<128>> &coef,
    data_t *intermediate_ddr,        // Replaces 'buf'
    data_t *evals_ddr,
    int ddr_offset
);