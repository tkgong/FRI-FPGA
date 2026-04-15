#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
void fri_top(
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    ap_uint<128> *mem_ddr
);