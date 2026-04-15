#include "ap_int.h"
#include <hls_stream.h>
#include "defs.h"
void fold(
    int round,
    ap_uint<128> &alpha, 
    const ap_uint<128> inv_offsets[DOMAIN_SIZE],
    int offset,
    ap_uint<128> in[DOMAIN_SIZE],
    ap_uint<128> out[DOMAIN_SIZE],
    ap_uint<128> *evals_ddr,
    int ddr_offset
);