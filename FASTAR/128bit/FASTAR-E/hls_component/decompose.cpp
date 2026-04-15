#include "defs.h"
#include "ap_int.h"
#include <hls_stream.h>
#include "math.h"
#include "decompose.h"
void butterfly(
    ap_uint<128> a_in,
    ap_uint<128> b_in,
    ap_uint<128> twiddle,
    ap_uint<128>& a_out,
    ap_uint<128>& b_out
) {
#pragma HLS INLINE
    a_out = fp128_add(a_in, b_in);
    ap_uint<128> diff = fp128_sub(a_in, b_in);
    b_out = fp128_mul(diff, twiddle);
}

template<int STAGE>
void ntt_stage(
    const ap_uint<128> twiddles[NTT_SIZE/2],
    ap_uint<128> in[NTT_SIZE],
    ap_uint<128> out[NTT_SIZE]
) {
#pragma HLS INLINE off
    
    constexpr int HALF = NTT_SIZE >> (STAGE + 1);
    constexpr int NUM_GROUPS = 1 << STAGE;
    constexpr int TW_STRIDE = 1 << STAGE;
    constexpr int GROUP_SIZE = NTT_SIZE / NUM_GROUPS;
    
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
            butterfly(a, b, tw, a_out, b_out);
            
            out[idx_a] = a_out;
            out[idx_b] = b_out;
        }
    }
}
template<int STAGE>
void ntt_stage_v2(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>> &in_strm,
    hls::stream<ap_uint<128>> &out_strm
) {
    #pragma HLS INLINE off
    
    constexpr int HALF = NTT_SIZE >> (STAGE + 1);
    constexpr int NUM_GROUPS = 1 << STAGE;
    constexpr int TW_STRIDE = 1 << STAGE;
    
    ap_uint<128> delay_buf[HALF];
    ap_uint<128> tw_local[HALF];
#pragma HLS BIND_STORAGE variable=delay_buf type=ram_t2p
#pragma HLS BIND_STORAGE variable=tw_local type=ram_t2p

    // Load twiddles
    for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
        tw_local[i] = twiddles[i * TW_STRIDE];
    }

    // Process all groups
    for (int g = 0; g < NUM_GROUPS; g++) {
        // Fill
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            delay_buf[i] = in_strm.read();
        }
        
        // Compute
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            ap_uint<128> a = delay_buf[i];
            ap_uint<128> b = in_strm.read();
            ap_uint<128> tw = tw_local[i];
            
            ap_uint<128> a_out, b_out;
            butterfly(a, b, tw, a_out, b_out);
            
            out_strm.write(a_out);
            delay_buf[i] = b_out;
        }
        
        // Drain
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(delay_buf[i]);
        }
    }
}

void bitrev_1024(
    hls::stream<ap_uint<128>> &in_strm,
    hls::stream<ap_uint<128>> &out_strm
) {
#pragma HLS INLINE off
    
    ap_uint<128> temp[NTT_SIZE];
    
    // Read all
    for(int i = 0; i < NTT_SIZE; i++){
#pragma HLS PIPELINE II=1
        temp[i] = in_strm.read();
    }
    
    // Write bit-reversed
    for(int k = 0; k < NTT_SIZE; k++){
#pragma HLS PIPELINE II=1
        int br_idx = 0;
        int idx = k;
        for(int b = 0; b < 10; b++){
#pragma HLS UNROLL
            br_idx = (br_idx << 1) | (idx & 1);
            idx >>= 1;
        }
        out_strm.write(temp[br_idx]);
    }
}

void ntt_1024_v1(
    const ap_uint<128> twiddles[512],
    hls::stream<ap_uint<128>> &in_strm,
    hls::stream<ap_uint<128>> &out_strm
) {
//#pragma HLS DATAFLOW
    
    hls::stream<ap_uint<128>> s0, s1, s2, s3, s4, s5, s6, s7, s8, s9;
#pragma HLS STREAM variable=s0 depth=1024
#pragma HLS STREAM variable=s1 depth=1024
#pragma HLS STREAM variable=s2 depth=1024
#pragma HLS STREAM variable=s3 depth=1024
#pragma HLS STREAM variable=s4 depth=1024
#pragma HLS STREAM variable=s5 depth=1024
#pragma HLS STREAM variable=s6 depth=1024
#pragma HLS STREAM variable=s7 depth=1024
#pragma HLS STREAM variable=s8 depth=1024
#pragma HLS STREAM variable=s9 depth=1024

    ntt_stage_v2<0>(twiddles, in_strm, s0);
    ntt_stage_v2<1>(twiddles, s0, s1);
    ntt_stage_v2<2>(twiddles, s1, s2);
    ntt_stage_v2<3>(twiddles, s2, s3);
    ntt_stage_v2<4>(twiddles, s3, s4);
    ntt_stage_v2<5>(twiddles, s4, s5);
    ntt_stage_v2<6>(twiddles, s5, s6);
    ntt_stage_v2<7>(twiddles, s6, s7);
    ntt_stage_v2<8>(twiddles, s7, s8);
    ntt_stage_v2<9>(twiddles, s8, s9);
    bitrev_1024(s9, out_strm);
}

void ntt_1024_v2(
    const ap_uint<128> twiddles[NTT_SIZE/2],
     ap_uint<128> in[NTT_SIZE],
    ap_uint<128> out[NTT_SIZE]
) {
#pragma HLS INLINE off
    
    // Intermediate buffers - ping-pong between them
    ap_uint<128> buf0[NTT_SIZE];
    ap_uint<128> buf1[NTT_SIZE];

    
    // Stage pipeline with ping-pong buffers
    ntt_stage<0>(twiddles, in, buf0);
    ntt_stage<1>(twiddles, buf0, buf1);
    ntt_stage<2>(twiddles, buf1, buf0);
    ntt_stage<3>(twiddles, buf0, buf1);
    ntt_stage<4>(twiddles, buf1, buf0);
    ntt_stage<5>(twiddles, buf0, buf1);
    ntt_stage<6>(twiddles, buf1, buf0);
    ntt_stage<7>(twiddles, buf0, buf1);
    ntt_stage<8>(twiddles, buf1, buf0);
    ntt_stage<9>(twiddles, buf0, out);
}
void ntt_1024_v3(
    const ap_uint<128> twiddles[NTT_SIZE/2],
    hls::stream<ap_uint<128>> &in_strm,
    hls::stream<ap_uint<128>> &out_strm
) {
#pragma HLS INLINE off
    
    // Intermediate buffers - ping-pong between them
    ap_uint<128> buf0[NTT_SIZE];
    ap_uint<128> buf1[NTT_SIZE];
    ap_uint<128> input_buf[NTT_SIZE];
    
    // Read from input stream
    for (int i = 0; i < NTT_SIZE; i++) {
#pragma HLS PIPELINE II=1
        input_buf[i] = in_strm.read();
    }
    
    // Stage pipeline with ping-pong buffers
    ntt_stage<0>(twiddles, input_buf, buf0);
    ntt_stage<1>(twiddles, buf0, buf1);
    ntt_stage<2>(twiddles, buf1, buf0);
    ntt_stage<3>(twiddles, buf0, buf1);
    ntt_stage<4>(twiddles, buf1, buf0);
    ntt_stage<5>(twiddles, buf0, buf1);
    ntt_stage<6>(twiddles, buf1, buf0);
    ntt_stage<7>(twiddles, buf0, buf1);
    ntt_stage<8>(twiddles, buf1, buf0);
    ntt_stage<9>(twiddles, buf0, buf1);
    
    // Write to output stream
    for (int i = 0; i < NTT_SIZE; i++) {
#pragma HLS PIPELINE II=1
        out_strm.write(buf1[i]);
    }
}
void stream_transfer(hls::stream<ap_uint<128>> &coef, hls::stream<ap_uint<128>> &transfered){
    for(int i = 0; i < 1024; i++){
        #pragma HLS PIPELINE II=1
        transfered.write(coef.read());
    }
}
