#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
#include "eval.h"
#include "math.h"
#include "ntt_small.h"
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

template<int STAGE, int N> // Stages for pt 2^N NTT
void ntt_stage_radix2(
    const ap_uint<128> twiddles[N/2],
    ap_uint<128> in[N],
    ap_uint<128> out[N]
){
    #pragma HLS INLINE
    constexpr int HALF = N >> (STAGE+1);
    constexpr int NUM_GROUPS = 1<<STAGE;
    constexpr int TW_STRIDE = 1<<STAGE;
    constexpr int GROUP_SIZE = N/NUM_GROUPS;

    ap_uint<128> tw_local[HALF];

    for(int i = 0; i< HALF; i++){
        #pragma HLS PIPELINE II=1
        tw_local[i] = twiddles[i*TW_STRIDE];
    }
       // Process all groups
    for (int g = 0; g < NUM_GROUPS; g++) { 
        int base_idx = g * GROUP_SIZE;
        
        // Compute butterflies
        for (int i = 0; i < HALF; i++) {
            #pragma HLS PIPELINE OFF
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

void ntt_N1(
    const ap_uint<128> twiddles[N1/2],
    ap_uint<128> in[N1],
    ap_uint<128> out[N1]
){
    #pragma HLS INLINE OFF
    ap_uint<128> buf0[N1];
    ap_uint<128> buf1[N1];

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
    const ap_uint<128> twiddles[N2/2],
    ap_uint<128> in[N2],
    ap_uint<128> out[N2]
){
    #pragma HLS INLINE OFF
    ap_uint<128> buf0[N2];
    ap_uint<128> buf1[N2];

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
//     const ap_uint<128> twiddles[DOMAIN_SIZE],
//     const ap_uint<128> twiddles_N1[N1/2],
//     const ap_uint<128> twiddles_N2[N2/2],
//     hls::stream<ap_uint<128>> &coef,
//     ap_uint<128> eval_out[DOMAIN_SIZE],
//     ap_uint<128> *evals_ddr,
//     int ddr_offset
// ){
//     ap_uint<128> buf[DOMAIN_SIZE];
//     #pragma HLS BIND_STORAGE variable=buf type=ram_2p impl=uram
//     #pragma HLS BIND_STORAGE variable=twiddles type=ram_2p impl=uram 
//     column_ntt: for(int i = 0; i < N2; i++){
//         ap_uint<128> col_in[N1];
//         ap_uint<128> col_out[N1];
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
//             buf[idx] = fp128_mul(buf[idx], twiddles[tw_idx]);
//         }
//     }
    
//     row_ntt: for(int k0 = 0; k0 < N1; k0++){
//         ap_uint<128> row_in[N2];
//         ap_uint<128> row_out[N2];
//         for(int n0 = 0; n0 < N2; n0++){
//             #pragma HLS PIPELINE II=1
//             row_in[n0] = buf[k0 * N2 + n0];
//         }
//         ntt_N2(twiddles_N2, row_in, row_out);
//         for(int k1 = 0; k1 < N2; k1++){
//             #pragma HLS PIPELINE II=1
//             int br_k1 = bit_reverse(k1, LOG_N2);
//             int out_idx = k1 * N1 + k0;
//             ap_uint<128> val = row_out[br_k1];
//             eval_out[out_idx] = val;
//         }
//     }
    
//     // Burst write to DDR
//     WRITE_DDR: for(int i = 0; i < DOMAIN_SIZE; i++){
//         #pragma HLS PIPELINE II=1
//         evals_ddr[ddr_offset + i] = eval_out[i];
//     }
// }

#define BATCH_SIZE 256// Fits in ZCU102/104 BRAM/URAM

void ntt(
    // 1. SINGLE MEMORY INTERFACE (128-bit wide)
    ap_uint<128> *mem_ddr,

    // 2. OFFSETS (Where does each array live in mem_ddr?)
    // These are indices, not bytes. 
    // e.g., if Twiddles start at address 0x1000, offset = 0x1000 / 16
    int twid_offset,
    int inter_offset, // This acts as your "intermediate_ddr" base
    int evals_offset, // This acts as your "evals_ddr" base

    const ap_uint<128> twiddles_N1[N1/2],  // BRAM
    const ap_uint<128> twiddles_N2[N2/2],  // BRAM
    hls::stream<ap_uint<128>> &coef
){
    #pragma HLS INTERFACE m_axi port=mem_ddr      bundle=gmem offset=slave latency =100
    // #pragma HLS INTERFACE m_axi port=intermediate_ddr  bundle=gmem offset=slave max_write_burst_length=256 max_read_burst_length=256
    // #pragma HLS INTERFACE m_axi port=evals_ddr         bundle=gmem offset=slave max_write_burst_length=256

    // #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    // #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram

    // =========================================================================
    // LOOP 1: COLUMN NTT (With Tiled Transpose Write)
    // =========================================================================
    column_ntt: for(int i_base = 0; i_base < N2; i_base += BATCH_SIZE) {
        
        ap_uint<128> batch_buf[N1][BATCH_SIZE];
        #pragma HLS BIND_STORAGE variable=batch_buf type=ram_2p
        #pragma HLS ARRAY_PARTITION variable=batch_buf dim=2 complete 

        // 1. Fill Buffer (Vertical)
        fill_batch: for(int ii = 0; ii < BATCH_SIZE; ii++) {
            if (i_base + ii < N2) {
                ap_uint<128> col_in[N1];
                ap_uint<128> col_out[N1];
                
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

        // 2. Flush to DDR (Base = inter_offset)
        flush_batch: for(int k0 = 0; k0 < N1; k0++) {
            for(int ii = 0; ii < BATCH_SIZE; ii++) {
                #pragma HLS PIPELINE II=1
                if (i_base + ii < N2) {
                    int rel_addr = (k0 * N2) + (i_base + ii);
                    // ADD OFFSET HERE
                    mem_ddr[inter_offset + rel_addr] = batch_buf[k0][ii];
                }
            }
        }
    }
    
  
// =========================================================================
    // LOOP 2: TWIDDLE MULT (Hardware Split Strategy)
    // =========================================================================
    // We process one row (1024 elements) at a time using local BRAM.
    // This isolates the Math logic from the DDR latency.
    
    twiddle_mult_outer: for(int k0 = 0; k0 < N1; k0++){
        
        // 1. Define Local Caches (16KB each - Fits easily in URAM/BRAM)
        ap_uint<128> data_cache[N2];
        ap_uint<128> twid_cache[N2];
        #pragma HLS BIND_STORAGE variable=data_cache type=ram_2p
        #pragma HLS BIND_STORAGE variable=twid_cache type=ram_2p 

        // 2. LOAD PHASE: Burst Read from DDR to BRAM
        // Timing Path: DDR -> BRAM (Fast enough for 10ns)
        // A. READ DATA (Base = inter_offset)
        read_data: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            int idx = k0 * N2 + n0;
            data_cache[n0] = mem_ddr[inter_offset + idx];
        }

        // B. READ TWIDDLES (Base = twid_offset)
        // Must be a separate loop to avoid thrashing the single memory port
        read_twid: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            int idx = k0 * N2 + n0;
            twid_cache[n0] = mem_ddr[twid_offset + idx];
        }

        // 3. COMPUTE PHASE: BRAM to BRAM
        // Timing Path: BRAM -> Multiplier -> BRAM
        // Since BRAM access is ~1ns, the 6.3ns multiplier fits easily in 10ns.
        compute_phase: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            ap_uint<128> v = data_cache[n0];
            ap_uint<128> t = twid_cache[n0];
            data_cache[n0] = fp128_mul(v, t);
        }

        // 4. STORE PHASE: Burst Write from BRAM to DDR
        // D. WRITE BACK (Base = inter_offset)
        write_phase: for(int n0 = 0; n0 < N2; n0++){
             #pragma HLS PIPELINE II=1
             int idx = k0 * N2 + n0;
             mem_ddr[inter_offset + idx] = data_cache[n0];
        }
    }
    // =========================================================================
    // LOOP 3: ROW NTT (Isolated)
    // =========================================================================
    row_ntt: for(int k0 = 0; k0 < N1; k0++){
        
        ap_uint<128> row_buf[N2];
        #pragma HLS BIND_STORAGE variable=row_buf type=ram_2p 
        
        // 1. Read Row (Base = inter_offset)
        read_row: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            int lin_idx = k0 * N2 + n0;
            row_buf[n0] = mem_ddr[inter_offset + lin_idx];
        }

        // 2. Compute
        ap_uint<128> row_out[N2];
        ntt_N2(twiddles_N2, row_buf, row_out);

        // 3. Burst Write Row to DDR (Output)
        // 3. Write Row (Base = evals_offset)
        write_row: for(int k1 = 0; k1 < N2; k1++){
            #pragma HLS PIPELINE II=1
            int br_k1 = bit_reverse(k1, LOG_N2);
            int rel_addr = (k0 * N2 + k1);
            mem_ddr[evals_offset + rel_addr] = row_out[br_k1];
        }
    }
}