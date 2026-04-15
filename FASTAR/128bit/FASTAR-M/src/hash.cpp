#include <ap_int.h>
#include "sha3.h" 
#include "hash.h"
//============================================================================
// h_128b: SHA3-256 hash of 128-bit input
//============================================================================
void h_128b(ap_uint<128> input, ap_uint<256>& output) {
   // #pragma HLS ALLOCATION function instances = KECCAK_f limit=2
#pragma HLS INLINE off
    ap_uint<64> state[25];
#pragma HLS array_partition variable = state complete

    for (int i = 0; i < 25; i++) {
#pragma HLS unroll
        state[i] = 0;
    }

    // Absorb 128 bits
    state[0] = input.range(63, 0);
    state[1] = input.range(127, 64);

    // SHA3-256 padding for 16-byte message
    state[2]  ^= 0x0000000000000006ULL;
    state[16] ^= 0x8000000000000000ULL;

    KECCAK_f(state);

    for (int i = 0; i < 4; i++) {
#pragma HLS unroll
        output.range(64 * i + 63, 64 * i) = state[i];
    }
}

//============================================================================
// h_256b: SHA3-256 hash of 256-bit input (Merkle leaf)
//============================================================================
void h_256b(ap_uint<256> input, ap_uint<256>& output) {
#pragma HLS INLINE off

    ap_uint<64> state[25];
#pragma HLS array_partition variable = state complete

    for (int i = 0; i < 25; i++) {
#pragma HLS unroll
        state[i] = 0;
    }

    // Absorb 256 bits
    for (int i = 0; i < 4; i++) {
#pragma HLS unroll
        state[i] = input.range(64 * i + 63, 64 * i);
    }

    // SHA3-256 padding for 32-byte message
    state[4]  ^= 0x0000000000000006ULL;
    state[16] ^= 0x8000000000000000ULL;

    KECCAK_f(state);

    for (int i = 0; i < 4; i++) {
#pragma HLS unroll
        output.range(64 * i + 63, 64 * i) = state[i];
    }
}

//============================================================================
// h_512b: SHA3-256 hash of 512-bit input (Merkle internal node)
//============================================================================
void h_512b(ap_uint<256> left, ap_uint<256> right, ap_uint<256>& output) {
#pragma HLS INLINE off

    ap_uint<64> state[25];
#pragma HLS array_partition variable = state complete

    for (int i = 0; i < 25; i++) {
#pragma HLS unroll
        state[i] = 0;
    }

    // Absorb left child
    for (int i = 0; i < 4; i++) {
#pragma HLS unroll
        state[i] = left.range(64 * i + 63, 64 * i);
    }

    // Absorb right child
    for (int i = 0; i < 4; i++) {
#pragma HLS unroll
        state[i + 4] = right.range(64 * i + 63, 64 * i);
    }

    // SHA3-256 padding for 64-byte message
    state[8]  ^= 0x0000000000000006ULL;
    state[16] ^= 0x8000000000000000ULL;

    KECCAK_f_v2(state);

    for (int i = 0; i < 4; i++) {
#pragma HLS unroll
        output.range(64 * i + 63, 64 * i) = state[i];
    }
}
