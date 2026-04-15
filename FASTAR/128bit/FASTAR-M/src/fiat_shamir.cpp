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