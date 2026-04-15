#include "defs.h"
#include "ap_int.h"
#include <hls_stream.h>
#include "fri.h"
#include "ntt_small.h"
#include "merkle.h"
#include "math.h"
#include "hash.h"

void fri(
    const ap_uint<128> twiddles_N[DOMAIN_SIZE],
    const ap_uint<128> twiddles_small[N1/2],
    const ap_uint<128> inv_offsets[DOMAIN_SIZE],
    hls::stream<ap_uint<128>> &coef,
    const ap_uint<128> alpha[NUM_ROUNDS],
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder
){
    const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
    const int N = DOMAIN_SIZE / N1;
    ap_uint<128> buf[DOMAIN_SIZE];
    ap_uint<128> evals[DOMAIN_SIZE];
    ap_uint<256> tree[TREE_MAX_NODES];
    //========================================
    // LAYER 0: Four-Step NTT
    //========================================
    
    COLUMN_NTT: for(int i = 0; i < N; i++){
        #pragma HLS PIPELINE II=N
        ap_uint<128> col_in[N1];
        ap_uint<128> col_out[N1];
        for(int j = 0; j < N1; j++){
            #pragma HLS PIPELINE II=1
            col_in[j] = coef.read();
        }
        ntt_1024(twiddles_small, col_in, col_out);
        for(int k0 = 0; k0 < N1; k0++){
            #pragma HLS PIPELINE II=1
            int br_k0 = bit_reverse(k0, LOG_N1);
            buf[k0 * N + i] = col_out[br_k0];
        }
    }
    
    TWIDDLE_MUL: for(int k0 = 0; k0 < N1; k0++){
        for(int n0 = 0; n0 < N; n0++){
            #pragma HLS PIPELINE II=1
            int idx = k0 * N + n0;
            int tw_idx = k0 * n0;
            buf[idx] = fp128_mul(buf[idx], twiddles_N[tw_idx]);
        }
    }
    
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
            evals[k1 * N1 + k0] = row_out[br_k1];
        }
    }
    
    //========================================
    // LAYER 0: Merkle Commit
    //========================================
    
    LAYER0_LEAF: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE
        h_128b(evals[i], tree[i]);
    }
    
    int read_base = 0;
    int write_base = DOMAIN_SIZE;
    
    LAYER0_TREE: for(int d = 1; d <= MERKLE_DEPTH; d++){
        int num_pairs = DOMAIN_SIZE >> d;
        for(int i = 0; i < num_pairs; i++){
            #pragma HLS LOOP_TRIPCOUNT min=1 max=(DOMAIN_SIZE>>1) avg=((DOMAIN_SIZE-1)/MERKLE_DEPTH)
            #pragma HLS PIPELINE
            h_512b(tree[read_base + 2*i], tree[read_base + 2*i + 1], tree[write_base + i]);
        }
        read_base = write_base;
        write_base += num_pairs;
    }
    
    roots.write(tree[2 * DOMAIN_SIZE - 2]);
    int domain_size = DOMAIN_SIZE;
    int offset_ptr = 0;
    
    //========================================
    // OTHER LAYERS: Ping-pong between evals and buf
    // Round 0: evals -> buf
    // Round 1: buf -> evals
    // Round 2: evals -> buf
    // ...
    //========================================
    
    OTHER_LAYERS: for(int r = 0; r < NUM_ROUNDS - 1; r++){
        int half = domain_size >> 1;
        
        if((r & 1) == 0){
            // Even rounds: read from evals, write to buf
            FOLD_EVEN: for(int i = 0; i < half; i++){
                #pragma HLS LOOP_TRIPCOUNT min=DOMAIN_SIZE>>(NUM_ROUNDS-1) max=DOMAIN_SIZE/2 avg=(DOMAIN_SIZE-(DOMAIN_SIZE>>(NUM_ROUNDS-1)))/(NUM_ROUNDS-1)
                #pragma HLS PIPELINE II =1
                ap_uint<128> f_x     = evals[i];
                ap_uint<128> f_neg_x = evals[i + half];
                ap_uint<128> sum  = fp128_add(f_x, f_neg_x);
                ap_uint<128> diff = fp128_sub(f_x, f_neg_x);
                
                ap_uint<128> a       = fp128_mul(sum, INV_TWO);
                ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
                ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr + i]);
                ap_uint<128> alpha_b = fp128_mul(alpha[r], b);
                buf[i] = fp128_add(a, alpha_b);
            }
            
            domain_size = half;
            offset_ptr += half;
            
            LEAF_HASH_EVEN: for(int i = 0; i < domain_size; i++){
                #pragma HLS LOOP_TRIPCOUNT min=DOMAIN_SIZE>>(NUM_ROUNDS-1) max=DOMAIN_SIZE/2 avg=(DOMAIN_SIZE-(DOMAIN_SIZE>>(NUM_ROUNDS-1)))/(NUM_ROUNDS-1)
                #pragma HLS PIPELINE II=1
                h_128b(buf[i], tree[i]);
            }
        } else {
            // Odd rounds: read from buf, write to evals
            FOLD_ODD: for(int i = 0; i < half; i++){
                #pragma HLS LOOP_TRIPCOUNT min=DOMAIN_SIZE>>(NUM_ROUNDS-1) max=DOMAIN_SIZE/2 avg=(DOMAIN_SIZE-(DOMAIN_SIZE>>(NUM_ROUNDS-1)))/(NUM_ROUNDS-1)
                #pragma HLS PIPELINE II = 1
                ap_uint<128> f_x     = buf[i];
                ap_uint<128> f_neg_x = buf[i + half];
                ap_uint<128> sum  = fp128_add(f_x, f_neg_x);
                ap_uint<128> diff = fp128_sub(f_x, f_neg_x);
                
                ap_uint<128> a       = fp128_mul(sum, INV_TWO);
                ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
                ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr + i]);
                ap_uint<128> alpha_b = fp128_mul(alpha[r], b);
                evals[i] = fp128_add(a, alpha_b);
            }
            
            domain_size = half;
            offset_ptr += half;
            
            LEAF_HASH_ODD: for(int i = 0; i < domain_size; i++){
                #pragma HLS LOOP_TRIPCOUNT min=DOMAIN_SIZE>>(NUM_ROUNDS-1) max=DOMAIN_SIZE/2 avg=(DOMAIN_SIZE-(DOMAIN_SIZE>>(NUM_ROUNDS-1)))/(NUM_ROUNDS-1)
                #pragma HLS PIPELINE
                h_128b(evals[i], tree[i]);
            }
        }
        
        read_base = 0;
        write_base = domain_size;
        int depth = LOG_DOMAIN_SIZE - r - 1;
        
        BRANCH_HASH: for(int d = 1; d <= depth; d++){
            #pragma HLS LOOP_TRIPCOUNT min=(LOG_DOMAIN_SIZE-(NUM_ROUNDS-1)) max=(LOG_DOMAIN_SIZE-1) avg=(LOG_DOMAIN_SIZE-(NUM_ROUNDS/2))
            int num_pairs = domain_size >> d;
            for(int i = 0; i < num_pairs; i++){
                #pragma HLS PIPELINE
                #pragma HLS LOOP_TRIPCOUNT min=1 max=DOMAIN_SIZE/4 avg=DOMAIN_SIZE/(NUM_ROUNDS*LOG_DOMAIN_SIZE)
                h_512b(tree[read_base + 2*i], tree[read_base + 2*i + 1], tree[write_base + i]);
            }
            read_base = write_base;
            write_base += num_pairs;
        }
        roots.write(tree[read_base]); 
    }

    //========================================
    // FINAL FOLD: Determine which buffer has data
    //========================================
    int half = domain_size >> 1;
    
    if(((NUM_ROUNDS - 1) & 1) == 0){
        // Data is in evals
        FINAL_FOLD_FROM_EVALS: for(int i = 0; i < half; i++){
            #pragma HLS LOOP_TRIPCOUNT min=(DOMAIN_SIZE>>NUM_ROUNDS) max=(DOMAIN_SIZE>>NUM_ROUNDS) avg=(DOMAIN_SIZE>>NUM_ROUNDS)
            #pragma HLS PIPELINE II = 1
            ap_uint<128> f_x     = evals[i];
            ap_uint<128> f_neg_x = evals[i + half];
            ap_uint<128> sum  = fp128_add(f_x, f_neg_x);
            ap_uint<128> diff = fp128_sub(f_x, f_neg_x);
            ap_uint<128> a       = fp128_mul(sum, INV_TWO);
            ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
            ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr + i]);
            ap_uint<128> alpha_b = fp128_mul(alpha[NUM_ROUNDS - 1], b);
            buf[i] = fp128_add(a, alpha_b);
        }
        
        OUTPUT_FROM_BUF: for(int i = 0; i < REMAINDER_SIZE; i++){
            #pragma HLS PIPELINE II=1
            remainder.write(buf[i]);
        }
    } else {
        // Data is in buf
        FINAL_FOLD_FROM_BUF: for(int i = 0; i < half; i++){
            #pragma HLS LOOP_TRIPCOUNT min=(DOMAIN_SIZE>>NUM_ROUNDS) max=(DOMAIN_SIZE>>NUM_ROUNDS) avg=(DOMAIN_SIZE>>NUM_ROUNDS)
            #pragma HLS PIPELINE II = 1
            ap_uint<128> f_x     = buf[i];
            ap_uint<128> f_neg_x = buf[i + half];
            ap_uint<128> sum  = fp128_add(f_x, f_neg_x);
            ap_uint<128> diff = fp128_sub(f_x, f_neg_x);
            ap_uint<128> a       = fp128_mul(sum, INV_TWO);
            ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
            ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr + i]);
            ap_uint<128> alpha_b = fp128_mul(alpha[NUM_ROUNDS - 1], b);
            evals[i] = fp128_add(a, alpha_b);
        }
        
        OUTPUT_FROM_EVALS: for(int i = 0; i < REMAINDER_SIZE; i++){
            #pragma HLS PIPELINE II=1
            remainder.write(evals[i]);
        }
    }
}