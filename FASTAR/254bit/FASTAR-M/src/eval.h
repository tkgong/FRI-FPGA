#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
void ntt(
    ap_uint<128> *twiddles_ddr,
    const data_t twiddles_N1[N1/2],
    const data_t twiddles_N2[N2/2],
    hls::stream<data_t> &coef,
    ap_uint<128> *intermediate_ddr,
    ap_uint<128> *evals_ddr,
    int ddr_offset
);