#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
void ntt(
    ap_uint<128> *mem_ddr,
    // All offsets in units of ap_uint<128> WORDS.
    // Element i in a region starts at word base + 2*i.
    int twid_base,
    int inter_base,
    int evals_base,
    const data_t twiddles_N1[N1/2],
    const data_t twiddles_N2[N2/2],
    hls::stream<data_t> &coef
);