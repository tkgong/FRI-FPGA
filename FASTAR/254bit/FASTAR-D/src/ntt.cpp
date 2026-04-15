#include "ntt.h"
#include "math.h"
#include <hls_stream.h>

// ============================================================================
// Utility Functions
// ============================================================================

template<int WIDTH>
ap_uint<WIDTH> bit_reverse(ap_uint<WIDTH> idx) {
#pragma HLS INLINE
    ap_uint<WIDTH> result;
    for (int i = 0; i < WIDTH; i++) {
#pragma HLS UNROLL
        result[i] = idx[WIDTH - 1 - i];
    }
    return result;
}

// ============================================================================
// DIF Butterfly Operations
// ============================================================================

void butterfly_dif(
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

void butterfly_radix4_dif(
    ap_uint<128> x0, ap_uint<128> x1, 
    ap_uint<128> x2, ap_uint<128> x3,
    ap_uint<128> tw_i,    // twiddle[i * stride]
    ap_uint<128> tw_i_q,  // twiddle[(i + QUARTER) * stride]
    ap_uint<128> tw_2i,   // twiddle[2 * i * stride]
    ap_uint<128>& y0, ap_uint<128>& y1,
    ap_uint<128>& y2, ap_uint<128>& y3
) {
#pragma HLS INLINE
#pragma HLS PIPELINE II=1
    
    // y0 = x0 + x1 + x2 + x3
    ap_uint<128> sum01 = fp128_add(x0, x1);
    ap_uint<128> sum23 = fp128_add(x2, x3);
    y0 = fp128_add(sum01, sum23);
    
    // y1 = (x0 - x1 + x2 - x3) * tw[2i]
    ap_uint<128> diff01 = fp128_sub(x0, x1);
    ap_uint<128> diff23 = fp128_sub(x2, x3);
    ap_uint<128> sum_diff = fp128_add(diff01, diff23);
    y1 = fp128_mul(sum_diff, tw_2i);
    
    // t0 = (x0 - x2) * tw[i]
    // t1 = (x1 - x3) * tw[i + QUARTER]
    ap_uint<128> diff02 = fp128_sub(x0, x2);
    ap_uint<128> diff13 = fp128_sub(x1, x3);
    ap_uint<128> t0 = fp128_mul(diff02, tw_i);
    ap_uint<128> t1 = fp128_mul(diff13, tw_i_q);
    
    // y2 = t0 + t1
    y2 = fp128_add(t0, t1);
    
    // y3 = (t0 - t1) * tw[2i]
    ap_uint<128> t_diff = fp128_sub(t0, t1);
    y3 = fp128_mul(t_diff, tw_2i);
}

// ============================================================================
// PRODUCTION NTT STAGES (DEGREE = 2^20)
// ============================================================================

template<int STAGE>
void ntt_stage_v1(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>> &in_strm,
    hls::stream<ap_uint<128>> &out_strm
) {
#pragma HLS INLINE off
    
    constexpr int HALF = DOMAIN_SIZE >> (STAGE + 1);
    constexpr int NUM_GROUPS = 1 << STAGE;
    constexpr int TW_STRIDE = 1 << STAGE;
    
    ap_uint<128> delay_buf[HALF];
#pragma HLS BIND_STORAGE variable=delay_buf type=ram_t2p

    for (int g = 0; g < NUM_GROUPS; g++) {
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            delay_buf[i] = in_strm.read();
        }
        
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            ap_uint<128> a = delay_buf[i];
            ap_uint<128> b = in_strm.read();
            ap_uint<128> tw = twiddles[i * TW_STRIDE];
            
            ap_uint<128> a_out, b_out;
            butterfly_dif(a, b, tw, a_out, b_out);
            
            out_strm.write(a_out);
            delay_buf[i] = b_out;
        }
        
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(delay_buf[i]);
        }
    }
}

template<int STAGE>
void ntt_stage_radix4(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>>& in_strm,
    hls::stream<ap_uint<128>>& out_strm
) {
#pragma HLS INLINE off
    
    constexpr int QUARTER = DOMAIN_SIZE >> (2 * STAGE + 2);
    constexpr int NUM_GROUPS = 1 << (2 * STAGE);
    constexpr int TW_STRIDE = 1 << (2 * STAGE);
    
    ap_uint<128> buf0[QUARTER];
    ap_uint<128> buf1[QUARTER];
    ap_uint<128> buf2[QUARTER];
    
#pragma HLS BIND_STORAGE variable=buf0 type=ram_t2p impl=bram
#pragma HLS BIND_STORAGE variable=buf1 type=ram_t2p impl=bram
#pragma HLS BIND_STORAGE variable=buf2 type=ram_t2p impl=bram

    for (int g = 0; g < NUM_GROUPS; g++) {
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            buf0[i] = in_strm.read();
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            buf1[i] = in_strm.read();
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            buf2[i] = in_strm.read();
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            ap_uint<128> x0 = buf0[i];
            ap_uint<128> x1 = buf1[i];
            ap_uint<128> x2 = buf2[i];
            ap_uint<128> x3 = in_strm.read();
            
            // Twiddle indices for radix-4 DIF
            int idx_i = i * TW_STRIDE;
            int idx_i_q = (i + QUARTER) * TW_STRIDE;
            int idx_2i = (2 * i * TW_STRIDE) % (DOMAIN_SIZE/2);
            
            ap_uint<128> tw_i = twiddles[idx_i];
            ap_uint<128> tw_i_q = twiddles[idx_i_q % (DOMAIN_SIZE/2)];
            ap_uint<128> tw_2i = twiddles[idx_2i];
            
            ap_uint<128> y0, y1, y2, y3;
            butterfly_radix4_dif(x0, x1, x2, x3, tw_i, tw_i_q, tw_2i, y0, y1, y2, y3);
            
            out_strm.write(y0);
            buf0[i] = y1;
            buf1[i] = y2;
            buf2[i] = y3;
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(buf0[i]);
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(buf1[i]);
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(buf2[i]);
        }
    }
}

void mem_transfer(hls::stream<ap_uint<128>> &data, ap_uint<128> out_arr[DOMAIN_SIZE]){
    for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE II = 1
        out_arr[i] = data.read();
    }
}

// ============================================================================
// PRODUCTION TOP-LEVEL NTT (Radix-2, 20 stages for 2^20)
// ============================================================================

void ntt_v1(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>> &ntt_in,
    ap_uint<128> ntt_out[DOMAIN_SIZE]
) {
#pragma HLS DATAFLOW
    
    hls::stream<ap_uint<128>> s0, s1, s2, s3, s4, s5, s6, s7, s8, s9;
    hls::stream<ap_uint<128>> s10, s11, s12, s13, s14, s15, s16, s17, s18, s19;
#pragma HLS STREAM variable=s0 depth=524288
#pragma HLS STREAM variable=s1 depth=262144
#pragma HLS STREAM variable=s2 depth=131072
#pragma HLS STREAM variable=s3 depth=65536
#pragma HLS STREAM variable=s4 depth=32768
#pragma HLS STREAM variable=s5 depth=16384
#pragma HLS STREAM variable=s6 depth=8192
#pragma HLS STREAM variable=s7 depth=4096
#pragma HLS STREAM variable=s8 depth=2048
#pragma HLS STREAM variable=s9 depth=1024
#pragma HLS STREAM variable=s10 depth=512
#pragma HLS STREAM variable=s11 depth=256
#pragma HLS STREAM variable=s12 depth=128
#pragma HLS STREAM variable=s13 depth=64
#pragma HLS STREAM variable=s14 depth=32
#pragma HLS STREAM variable=s15 depth=16
#pragma HLS STREAM variable=s16 depth=8
#pragma HLS STREAM variable=s17 depth=4
#pragma HLS STREAM variable=s18 depth=2
#pragma HLS STREAM variable=s19 depth=2

    ntt_stage_v1<0>(twiddles, ntt_in, s0);
    ntt_stage_v1<1>(twiddles, s0, s1);
    ntt_stage_v1<2>(twiddles, s1, s2);
    ntt_stage_v1<3>(twiddles, s2, s3);
    ntt_stage_v1<4>(twiddles, s3, s4);
    ntt_stage_v1<5>(twiddles, s4, s5);
    ntt_stage_v1<6>(twiddles, s5, s6);
    ntt_stage_v1<7>(twiddles, s6, s7);
    ntt_stage_v1<8>(twiddles, s7, s8);
    ntt_stage_v1<9>(twiddles, s8, s9);
    ntt_stage_v1<10>(twiddles, s9, s10);
    ntt_stage_v1<11>(twiddles, s10, s11);
    ntt_stage_v1<12>(twiddles, s11, s12);
    ntt_stage_v1<13>(twiddles, s12, s13);
    ntt_stage_v1<14>(twiddles, s13, s14);
    ntt_stage_v1<15>(twiddles, s14, s15);
    ntt_stage_v1<16>(twiddles, s15, s16);
    ntt_stage_v1<17>(twiddles, s16, s17);
    ntt_stage_v1<18>(twiddles, s17, s18);
    ntt_stage_v1<19>(twiddles, s18, s19);
    mem_transfer(s19, ntt_out);
}

// ============================================================================
// PRODUCTION TOP-LEVEL NTT (Radix-4, 10 stages for 2^20)
// ============================================================================

void ntt_v2(
    const ap_uint<128> twiddles[DOMAIN_SIZE/2],
    hls::stream<ap_uint<128>>& ntt_in,
    ap_uint<128> ntt_out[DOMAIN_SIZE]

) {
#pragma HLS DATAFLOW
    
    hls::stream<ap_uint<128>> s0, s1, s2, s3, s4, s5, s6, s7, s8,s9;
#pragma HLS STREAM variable=s0 depth=262144
#pragma HLS STREAM variable=s1 depth=65536
#pragma HLS STREAM variable=s2 depth=16384
#pragma HLS STREAM variable=s3 depth=4096
#pragma HLS STREAM variable=s4 depth=1024
#pragma HLS STREAM variable=s5 depth=256
#pragma HLS STREAM variable=s6 depth=64
#pragma HLS STREAM variable=s7 depth=16
#pragma HLS STREAM variable=s8 depth=4 
#pragma HLS STREAM variable=s9 depth=4

    ntt_stage_radix4<0>(twiddles, ntt_in, s0);
    ntt_stage_radix4<1>(twiddles, s0, s1);
    ntt_stage_radix4<2>(twiddles, s1, s2);
    ntt_stage_radix4<3>(twiddles, s2, s3);
    ntt_stage_radix4<4>(twiddles, s3, s4);
    ntt_stage_radix4<5>(twiddles, s4, s5);
    ntt_stage_radix4<6>(twiddles, s5, s6);
    ntt_stage_radix4<7>(twiddles, s6, s7);
    ntt_stage_radix4<8>(twiddles, s7, s8);
    ntt_stage_radix4<9>(twiddles, s8, s9);
    mem_transfer(s9, ntt_out);
}

// ============================================================================
// TEST NTT STAGES (DEGREE_TEST = 1024)
// ============================================================================

template<int STAGE>
void ntt_stage_v1_test(
    const ap_uint<128> twiddles[TEST_DOMAIN/2],
    hls::stream<ap_uint<128>> &in_strm,
    hls::stream<ap_uint<128>> &out_strm
) {
#pragma HLS INLINE off
    
    constexpr int HALF = TEST_DOMAIN >> (STAGE + 1);
    constexpr int NUM_GROUPS = 1 << STAGE;
    constexpr int TW_STRIDE = 1 << STAGE;
    
    ap_uint<128> delay_buf[HALF];
#pragma HLS BIND_STORAGE variable=delay_buf type=ram_t2p

    for (int g = 0; g < NUM_GROUPS; g++) {
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            delay_buf[i] = in_strm.read();
        }
        
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            ap_uint<128> a = delay_buf[i];
            ap_uint<128> b = in_strm.read();
            ap_uint<128> tw = twiddles[i * TW_STRIDE];
            
            ap_uint<128> a_out, b_out;
            butterfly_dif(a, b, tw, a_out, b_out);
            
            out_strm.write(a_out);
            delay_buf[i] = b_out;
        }
        
        for (int i = 0; i < HALF; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(delay_buf[i]);
        }
    }
}

template<int STAGE>
void ntt_stage_radix4_test(
    const ap_uint<128> twiddles[TEST_DOMAIN/2],
    hls::stream<ap_uint<128>>& in_strm,
    hls::stream<ap_uint<128>>& out_strm
) {
#pragma HLS INLINE off
    
    constexpr int QUARTER = TEST_DOMAIN >> (2 * STAGE + 2);
    constexpr int NUM_GROUPS = 1 << (2 * STAGE);
    constexpr int TW_STRIDE = 1 << (2 * STAGE);
    
    ap_uint<128> buf0[QUARTER];
    ap_uint<128> buf1[QUARTER];
    ap_uint<128> buf2[QUARTER];
    
#pragma HLS BIND_STORAGE variable=buf0 type=ram_t2p impl=bram
#pragma HLS BIND_STORAGE variable=buf1 type=ram_t2p impl=bram
#pragma HLS BIND_STORAGE variable=buf2 type=ram_t2p impl=bram

    for (int g = 0; g < NUM_GROUPS; g++) {
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            buf0[i] = in_strm.read();
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            buf1[i] = in_strm.read();
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            buf2[i] = in_strm.read();
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            ap_uint<128> x0 = buf0[i];
            ap_uint<128> x1 = buf1[i];
            ap_uint<128> x2 = buf2[i];
            ap_uint<128> x3 = in_strm.read();
            
            // Twiddle indices for radix-4 DIF
            int idx_i = i * TW_STRIDE;
            int idx_i_q = (i + QUARTER) * TW_STRIDE;
            int idx_2i = (2 * i * TW_STRIDE) % (TEST_DOMAIN/2);
            
            ap_uint<128> tw_i = twiddles[idx_i];
            ap_uint<128> tw_i_q = twiddles[idx_i_q % (TEST_DOMAIN/2)];
            ap_uint<128> tw_2i = twiddles[idx_2i];
            
            ap_uint<128> y0, y1, y2, y3;
            butterfly_radix4_dif(x0, x1, x2, x3, tw_i, tw_i_q, tw_2i, y0, y1, y2, y3);
            
            out_strm.write(y0);
            buf0[i] = y1;
            buf1[i] = y2;
            buf2[i] = y3;
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(buf0[i]);
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(buf1[i]);
        }
        
        for (int i = 0; i < QUARTER; i++) {
#pragma HLS PIPELINE II=1
            out_strm.write(buf2[i]);
        }
    }
}

// ============================================================================
// TEST TOP-LEVEL NTT (Radix-2, 10 stages for 1024)
// ============================================================================

void ntt_top_test(
    const ap_uint<128> twiddles[TEST_DOMAIN/2],
    hls::stream<ap_uint<128>>& ntt_in,
    hls::stream<ap_uint<128>>& ntt_out
) {
#pragma HLS DATAFLOW
    
    hls::stream<ap_uint<128>> s0, s1, s2, s3, s4, s5, s6, s7, s8;
#pragma HLS STREAM variable=s0 depth=512
#pragma HLS STREAM variable=s1 depth=256
#pragma HLS STREAM variable=s2 depth=128
#pragma HLS STREAM variable=s3 depth=64
#pragma HLS STREAM variable=s4 depth=32
#pragma HLS STREAM variable=s5 depth=16
#pragma HLS STREAM variable=s6 depth=8
#pragma HLS STREAM variable=s7 depth=4
#pragma HLS STREAM variable=s8 depth=2
    
    ntt_stage_v1_test<0>(twiddles, ntt_in, s0);
    ntt_stage_v1_test<1>(twiddles, s0, s1);
    ntt_stage_v1_test<2>(twiddles, s1, s2);
    ntt_stage_v1_test<3>(twiddles, s2, s3);
    ntt_stage_v1_test<4>(twiddles, s3, s4);
    ntt_stage_v1_test<5>(twiddles, s4, s5);
    ntt_stage_v1_test<6>(twiddles, s5, s6);
    ntt_stage_v1_test<7>(twiddles, s6, s7);
    ntt_stage_v1_test<8>(twiddles, s7, s8);
    ntt_stage_v1_test<9>(twiddles, s8, ntt_out);
}

// ============================================================================
// TEST TOP-LEVEL NTT (Radix-4, 5 stages for 1024)
// ============================================================================

void ntt_radix4_top_test(
    const ap_uint<128> twiddles[TEST_DOMAIN/2],
    hls::stream<ap_uint<128>>& ntt_in,
    hls::stream<ap_uint<128>>& ntt_out
) {
#pragma HLS DATAFLOW
    
    hls::stream<ap_uint<128>> s0, s1, s2, s3;
#pragma HLS STREAM variable=s0 depth=256
#pragma HLS STREAM variable=s1 depth=64
#pragma HLS STREAM variable=s2 depth=16
#pragma HLS STREAM variable=s3 depth=4
    
    ntt_stage_radix4_test<0>(twiddles, ntt_in, s0);
    ntt_stage_radix4_test<1>(twiddles, s0, s1);
    ntt_stage_radix4_test<2>(twiddles, s1, s2);
    ntt_stage_radix4_test<3>(twiddles, s2, s3);
    ntt_stage_radix4_test<4>(twiddles, s3, ntt_out);
}

// ============================================================================
// Bit Reverse Permutation (Production)
// ============================================================================


