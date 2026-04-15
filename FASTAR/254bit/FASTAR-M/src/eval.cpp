#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
#include "eval.h"
#include "math.h"
#include "ntt_small.h"
int bit_reverse(int x, int bits) {
    #pragma HLS INLINE
    int result = 0;
    for (int i = 0; i < bits; i++) {
        result = (result << 1) | (x & 1);
        x >>= 1;
    }
    return result;
}
void butterfly_dif(
    data_t a_in,
    data_t b_in,
    data_t twiddle,
    data_t& a_out,
    data_t& b_out
) {
#pragma HLS INLINE OFF
    a_out = fp254_add(a_in, b_in);
    data_t diff = fp254_sub(a_in, b_in);
    b_out = fp254_mul(diff, twiddle);
}

template<int STAGE, int N> // Stages for pt 2^N NTT
void ntt_stage_radix2(
    const data_t twiddles[N/2],
    data_t in[N],
    data_t out[N]
){
    #pragma HLS INLINE
    constexpr int HALF = N >> (STAGE+1);
    constexpr int NUM_GROUPS = 1<<STAGE;
    constexpr int TW_STRIDE = 1<<STAGE;
    constexpr int GROUP_SIZE = N/NUM_GROUPS;

    data_t tw_local[HALF];

    for(int i = 0; i< HALF; i++){
        #pragma HLS PIPELINE II=1
        tw_local[i] = twiddles[i*TW_STRIDE];
    }
       // Process all groups
    for (int g = 0; g < NUM_GROUPS; g++) { 
        int base_idx = g * GROUP_SIZE;
        
        // Compute butterflies
        for (int i = 0; i < HALF; i++) {
            int idx_a = base_idx + i;
            int idx_b = base_idx + i + HALF;
            #pragma HLS PIPELINE
            data_t a = in[idx_a];
            data_t b = in[idx_b];
            data_t tw = tw_local[i];
            
            data_t a_out, b_out;
            butterfly_dif(a, b, tw, a_out, b_out);
            
            out[idx_a] = a_out;
            out[idx_b] = b_out;
        }
    }
}

void ntt_N1(
    const data_t twiddles[N1/2],
    data_t in[N1],
    data_t out[N1]
){
    #pragma HLS INLINE OFF
    data_t buf0[N1];
    data_t buf1[N1];

    ntt_stage_radix2<0,N1>(twiddles, in, buf0);
    ntt_stage_radix2<1,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<2,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<3,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<4,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<5,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<6,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<7,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<8,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<9,N1>(twiddles, buf0, out);
}

void ntt_N2(
    const data_t twiddles[N2/2],
    data_t in[N2],
    data_t out[N2]
){
    #pragma HLS INLINE OFF
    data_t buf0[N2];
    data_t buf1[N2];

    ntt_stage_radix2<0,N2>(twiddles, in, buf0);
    ntt_stage_radix2<1,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<2,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<3,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<4,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<5,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<6,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<7,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<8,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<9,N2>(twiddles, buf0, out);
}

// void ntt(
//     const data_t twiddles[DOMAIN_SIZE],
//     const data_t twiddles_N1[N1/2],
//     const data_t twiddles_N2[N2/2],
//     hls::stream<data_t> &coef,
//     data_t eval_out[DOMAIN_SIZE],
//     data_t *evals_ddr,
//     int ddr_offset
// ){
//     data_t buf[DOMAIN_SIZE];
//     #pragma HLS BIND_STORAGE variable=buf type=ram_2p impl=uram
//     #pragma HLS BIND_STORAGE variable=twiddles type=ram_2p impl=uram 
//     column_ntt: for(int i = 0; i < N2; i++){
//         data_t col_in[N1];
//         data_t col_out[N1];
//         for(int j = 0; j < N1; j++){
//             #pragma HLS PIPELINE II=1
//             col_in[j] = coef.read();
//         }
//         ntt_N1(twiddles_N1, col_in, col_out); 
//         for(int k0 = 0; k0 < N1; k0++){
//             #pragma HLS PIPELINE II=1
//             int br_k0 = bit_reverse(k0, LOG_N1);
//             buf[k0 * N2 + i] = col_out[br_k0];
//         }
//     }
    
//     twiddle_mult: for(int k0 = 0; k0 < N1; k0++){
//         for(int n0 = 0; n0 < N2; n0++){
//             #pragma HLS PIPELINE II=1
//             int idx = k0 * N2 + n0;
//             int tw_idx = k0 * n0;
//             buf[idx] = fp254_mul(buf[idx], twiddles[tw_idx]);
//         }
//     }
    
//     row_ntt: for(int k0 = 0; k0 < N1; k0++){
//         data_t row_in[N2];
//         data_t row_out[N2];
//         for(int n0 = 0; n0 < N2; n0++){
//             #pragma HLS PIPELINE II=1
//             row_in[n0] = buf[k0 * N2 + n0];
//         }
//         ntt_N2(twiddles_N2, row_in, row_out);
//         for(int k1 = 0; k1 < N2; k1++){
//             #pragma HLS PIPELINE II=1
//             int br_k1 = bit_reverse(k1, LOG_N2);
//             int out_idx = k1 * N1 + k0;
//             data_t val = row_out[br_k1];
//             eval_out[out_idx] = val;
//         }
//     }
    
//     // Burst write to DDR
//     WRITE_DDR: for(int i = 0; i < DOMAIN_SIZE; i++){
//         #pragma HLS PIPELINE II=1
//         evals_ddr[ddr_offset + i] = eval_out[i];
//     }
// }

#define BATCH_SIZE 16 // Fits in ZCU102/104 BRAM/URAM
data_t load_data_t(const ap_uint<128>* mem, int idx) {
#pragma HLS INLINE
    data_t v;
    v.range(127,   0) = mem[2 * idx];
    v.range(255, 128) = mem[2 * idx + 1];
    return v;
}

void store_data_t(ap_uint<128>* mem, int idx, const data_t& v) {
#pragma HLS INLINE
    mem[2 * idx]     = v.range(127, 0);
    mem[2 * idx + 1] = v.range(255, 128);
}

void ntt(
    ap_uint<128> *twiddles_ddr,
    const data_t twiddles_N1[N1/2],
    const data_t twiddles_N2[N2/2],
    hls::stream<data_t> &coef,
    ap_uint<128> *intermediate_ddr,
    ap_uint<128> *evals_ddr,
    int ddr_offset
){
    #pragma HLS INTERFACE m_axi port=twiddles_ddr      bundle=gmem0 offset=slave max_read_burst_length=256
    #pragma HLS INTERFACE m_axi port=intermediate_ddr  bundle=gmem1 offset=slave max_write_burst_length=256 max_read_burst_length=256
    #pragma HLS INTERFACE m_axi port=evals_ddr         bundle=gmem2 offset=slave max_write_burst_length=256

    #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram

    column_ntt: for(int i_base = 0; i_base < N2; i_base += BATCH_SIZE) {
        data_t batch_buf[N1][BATCH_SIZE];
        #pragma HLS BIND_STORAGE variable=batch_buf type=ram_2p impl=uram
        #pragma HLS ARRAY_PARTITION variable=batch_buf dim=2 complete

        fill_batch: for(int ii = 0; ii < BATCH_SIZE; ii++) {
            if (i_base + ii < N2) {
                data_t col_in[N1];
                data_t col_out[N1];

                for(int j = 0; j < N1; j++) {
                    #pragma HLS PIPELINE II=1
                    col_in[j] = coef.read();
                }

                ntt_N1(twiddles_N1, col_in, col_out);

                for(int k0 = 0; k0 < N1; k0++){
                    #pragma HLS PIPELINE II=1
                    int br_k0 = bit_reverse(k0, LOG_N1);
                    batch_buf[k0][ii] = col_out[br_k0];
                }
            }
        }

        flush_batch: for(int k0 = 0; k0 < N1; k0++) {
            for(int ii = 0; ii < BATCH_SIZE; ii++) {
                #pragma HLS PIPELINE
                if (i_base + ii < N2) {
                    int ddr_addr = (k0 * N2) + (i_base + ii);
                    store_data_t(intermediate_ddr, ddr_addr, batch_buf[k0][ii]);
                }
            }
        }
    }

    twiddle_mult_outer: for(int k0 = 0; k0 < N1; k0++){
        data_t data_cache[N2];
        data_t twid_cache[N2];
        #pragma HLS BIND_STORAGE variable=data_cache type=ram_2p
        #pragma HLS BIND_STORAGE variable=twid_cache type=ram_2p

        read_phase: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE
            int idx = k0 * N2 + n0;
            data_cache[n0] = load_data_t(intermediate_ddr, idx);
            twid_cache[n0] = load_data_t(twiddles_ddr, idx);
        }

        compute_phase: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            data_t v = data_cache[n0];
            data_t t = twid_cache[n0];
            data_cache[n0] = fp254_mul(v, t);
        }

        write_phase: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            int idx = k0 * N2 + n0;
            store_data_t(intermediate_ddr, idx, data_cache[n0]);
        }
    }

    row_ntt: for(int k0 = 0; k0 < N1; k0++){
        data_t row_buf[N2];
        #pragma HLS BIND_STORAGE variable=row_buf type=ram_2p impl=uram

        read_row: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE
            int lin_idx = k0 * N2 + n0;
            row_buf[n0] = load_data_t(intermediate_ddr, lin_idx);
        }

        data_t row_out[N2];
        ntt_N2(twiddles_N2, row_buf, row_out);

        write_row: for(int k1 = 0; k1 < N2; k1++){
            #pragma HLS PIPELINE
            int br_k1 = bit_reverse(k1, LOG_N2);
            int out_idx = ddr_offset + (k0 * N2 + k1);
            store_data_t(evals_ddr, out_idx, row_out[br_k1]);
        }
    }
}