#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
void fri_top(
    const ap_uint<128> twiddles_N[DOMAIN_SIZE],
    const ap_uint<128> twiddles_N1[N1/2],
    const ap_uint<128> twiddles_N2[N2/2],
    const ap_uint<128> inv_offsets[DOMAIN_SIZE],
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    ap_uint<128> *evals_ddr,
    ap_uint<256> *nodes_ddr
);