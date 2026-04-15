#ifndef SHA3_H
#define SHA3_H

#include <ap_int.h>
#include <hls_stream.h>

struct blockType {
    ap_uint<64> M[25];
};

void KECCAK_f(ap_uint<64> stateArray[25]);
void KECCAK_f_v2(ap_uint<64> stateArray[25]);

void sha3Digest(
    hls::stream<ap_uint<64>> &msgStrm,
    ap_uint<128> msgLen,
    ap_uint<256> &digest
);

void sha3_256(
    hls::stream<ap_uint<64>> &msgStrm,
    ap_uint<128> msgLen,
    ap_uint<256> &digest
);

#endif