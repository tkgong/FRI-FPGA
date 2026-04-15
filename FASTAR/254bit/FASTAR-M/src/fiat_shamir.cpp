#include "defs.h"
#include "ap_int.h"
#include <hls_stream.h>
#include "sha3.h"

void get_chal(
    hls::stream<ap_uint<64>> &transcript,
    ap_uint<128> msgLen,
    ap_uint<256> &digest
){
    sha3Digest(transcript,msgLen, digest);
}

void get_alpha(
    ap_uint<256> chal,
    ap_uint<256> &alpha
){
    ap_uint<254> y = chal.range(253, 0);
    if(y >= PRIME_254){
        alpha = y - PRIME_254;
    }
    else alpha = y;
}