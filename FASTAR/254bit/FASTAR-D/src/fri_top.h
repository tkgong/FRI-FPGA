#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
void fri_top(
    hls::stream<data_t> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<data_t> &remainder,
    hls::stream<data_t> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    data_t *evals_ddr,
    data_t *twiddles_ddr,
    data_t *intermediate_ddr,
    ap_uint<256> *nodes_ddr,
    data_t *inv_offsets_ddr,
    data_t *buf0_ddr,
    data_t *buf1_ddr
);