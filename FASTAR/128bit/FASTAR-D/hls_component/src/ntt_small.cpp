#include "defs.h"
#include "math.h"
#include <hls_stream.h>
#include "ap_int.h"
#include "ntt.h"
int bit_reverse(int x, int bits) {
    #pragma HLS INLINE
    int result = 0;
    for (int i = 0; i < bits; i++) {
        result = (result << 1) | (x & 1);
        x >>= 1;
    }
    return result;
}
template<int STAGE>
void ntt_n1_stage_radix2(
    const ap_uint<128> twiddles[N1/2],
    ap_uint<128> in[N1],
    ap_uint<128> out[N1]
) {
#pragma HLS INLINE off
    
    constexpr int HALF = N1 >> (STAGE + 1);
    constexpr int NUM_GROUPS = 1 << STAGE;
    constexpr int TW_STRIDE = 1 << STAGE;
    constexpr int GROUP_SIZE = N1 / NUM_GROUPS;
    
    ap_uint<128> tw_local[HALF];
#pragma HLS BIND_STORAGE variable=tw_local type=ram_t2p

    // Load twiddles
    for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
        tw_local[i] = twiddles[i * TW_STRIDE];
    }

    // Process all groups
    VITIS_LOOP_38_1: for (int g = 0; g < NUM_GROUPS; g++) { 
        int base_idx = g * GROUP_SIZE;
        
        // Compute butterflies
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            int idx_a = base_idx + i;
            int idx_b = base_idx + i + HALF;
            
            ap_uint<128> a = in[idx_a];
            ap_uint<128> b = in[idx_b];
            ap_uint<128> tw = tw_local[i];
            
            ap_uint<128> a_out, b_out;
            butterfly_dif(a, b, tw, a_out, b_out);
            
            out[idx_a] = a_out;
            out[idx_b] = b_out;
        }
    }
}

template<int STAGE>
void ntt_n2_stage_radix2(
    const ap_uint<128> twiddles[N2/2],
    ap_uint<128> in[N2],
    ap_uint<128> out[N2]
) {
#pragma HLS INLINE off
    
    constexpr int HALF = N2 >> (STAGE + 1);
    constexpr int NUM_GROUPS = 1 << STAGE;
    constexpr int TW_STRIDE = 1 << STAGE;
    constexpr int GROUP_SIZE = N2 / NUM_GROUPS;
    
    ap_uint<128> tw_local[HALF];
#pragma HLS BIND_STORAGE variable=tw_local type=ram_t2p

    // Load twiddles
    for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
        tw_local[i] = twiddles[i * TW_STRIDE];
    }

    // Process all groups
    for (int g = 0; g < NUM_GROUPS; g++) {
        int base_idx = g * GROUP_SIZE;
        
        // Compute butterflies
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            int idx_a = base_idx + i;
            int idx_b = base_idx + i + HALF;
            
            ap_uint<128> a = in[idx_a];
            ap_uint<128> b = in[idx_b];
            ap_uint<128> tw = tw_local[i];
            
            ap_uint<128> a_out, b_out;
            butterfly_dif(a, b, tw, a_out, b_out);
            
            out[idx_a] = a_out;
            out[idx_b] = b_out;
        }
    }
}

void ntt_1024(
    const ap_uint<128> twiddles[N1/2],
    ap_uint<128> in[N1],
    ap_uint<128> out[N1]
) {
#pragma HLS INLINE off
    
    // Intermediate buffers - ping-pong between them
    ap_uint<128> buf0[N1];
    ap_uint<128> buf1[N1];

    
    // Stage pipeline with ping-pong buffers
    ntt_n1_stage_radix2<0>(twiddles, in, buf0);
    ntt_n1_stage_radix2<1>(twiddles, buf0, buf1);
    ntt_n1_stage_radix2<2>(twiddles, buf1, buf0);
    ntt_n1_stage_radix2<3>(twiddles, buf0, buf1);
    ntt_n1_stage_radix2<4>(twiddles, buf1, buf0);
    ntt_n1_stage_radix2<5>(twiddles, buf0, buf1);
    ntt_n1_stage_radix2<6>(twiddles, buf1, buf0);
    ntt_n1_stage_radix2<7>(twiddles, buf0, buf1);
    ntt_n1_stage_radix2<8>(twiddles, buf1, buf0);
    ntt_n1_stage_radix2<9>(twiddles, buf0, out);
}

void ntt_decomposed(
    const ap_uint<128> twiddles_N[DOMAIN_SIZE],
    const ap_uint<128> twiddles_small[N1/2],
    hls::stream<ap_uint<128>> &in,
    hls::stream<ap_uint<128>> &out
){
    const int N = DOMAIN_SIZE / N1;
    ap_uint<128> buf[DOMAIN_SIZE];
    
    // Step 1: Column NTTs → buf
    COLUMN_NTT: for(int n0 = 0; n0 < N; n0++){
        ap_uint<128> col_in[N1];
        ap_uint<128> col_out[N1];
        
        for(int j = 0; j < N1; j++){
#pragma HLS PIPELINE II=1
            col_in[j] = in.read(); 
        }
        ntt_1024(twiddles_small, col_in, col_out);
        
        for(int k0 = 0; k0 < N1; k0++){
#pragma HLS PIPELINE II=1
            int br_k0 = bit_reverse(k0, LOG_N1);
            buf[k0 * N + n0] = col_out[br_k0];
        }
    }
    
    // Step 2: Twiddle multiply (in-place)
    TWIDDLE_MUL: for(int k0 = 0; k0 < N1; k0++){
        for(int n0 = 0; n0 < N; n0++){
#pragma HLS PIPELINE II=1
            int idx = k0 * N + n0;
            int tw_idx = k0 * n0;
            buf[idx] = fp128_mul(buf[idx], twiddles_N[tw_idx]);
        }
    }
    
    // Step 3+4: Row NTTs + transpose → temp
    ap_uint<128> temp[DOMAIN_SIZE];
    ROW_NTT: for(int k0 = 0; k0 < N1; k0++){
        ap_uint<128> row_in[N];
        ap_uint<128> row_out[N];
        
        for(int n0 = 0; n0 < N; n0++){
#pragma HLS PIPELINE II=1
            row_in[n0] = buf[k0 * N + n0];
        }
        ntt_1024(twiddles_small, row_in, row_out);
        
        for(int k1 = 0; k1 < N; k1++){
#pragma HLS PIPELINE II=1
            int br_k1 = bit_reverse(k1, LOG_N1);
            temp[k1 * N1 + k0] = row_out[br_k1];
        }
    }
    
    // Stream out
    STREAM_OUT: for(int i = 0; i < DOMAIN_SIZE; i++){
#pragma HLS PIPELINE II=1
        out.write(temp[i]);
    }
}