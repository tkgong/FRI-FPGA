#include "ap_int.h"
#include <hls_stream.h>
void get_chal(
    hls::stream<ap_uint<64>> &transcript,
    ap_uint<128> msgLen,
    ap_uint<256> &digest
);

void get_alpha(
    ap_uint<256> chal,
    ap_uint<256> &alpha
);