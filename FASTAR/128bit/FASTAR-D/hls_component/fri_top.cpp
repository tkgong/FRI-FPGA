#include "defs.h"
#include "merkle.h"
#include "hash.h"
#include "eval.h"
#include "fiat_shamir.h"
#include "ap_int.h"
#include "fold.h"
#include "math.h"
#include <hls_stream.h>
#include "twiddles_N.h"
#include "twiddles_N1.h"
#include "twiddles_N2.h"
#include "inv_offsets.h"

void fri_commit(
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder,
    ap_uint<128> *evals_ddr,
    ap_uint<256> *nodes_ddr,
    ap_uint<256> &query_challenge
){
    #pragma HLS INTERFACE m_axi port=evals_ddr latency=32 depth=1048576 bundle=gmem0
    #pragma HLS INTERFACE m_axi port=nodes_ddr latency=32 depth=1048576 bundle=gmem1    
#if LOG_DOMAIN_SIZE != 20
    #error "FATAL ERROR: LOG_DOMAIN_SIZE is NOT 20! Check CFLAGS in Project Settings."
#endif

// CHECK 2: Is DOMAIN_SIZE actually 1,048,576?
#if DOMAIN_SIZE != 1048576
    #error "FATAL ERROR: DOMAIN_SIZE is NOT 2^20! The tool is synthesizing the wrong size."
#endif

// CHECK 3: Are N1 and N2 actually 1024? (The Memory Aliasing Suspects)
#if N1 != 1024
    #error "FATAL ERROR: N1 is NOT 1024! Your column loops are too short."
#endif

#if N2 != 1024
    #error "FATAL ERROR: N2 is NOT 1024! Your row loops are too short."
#endif

// CHECK 4: Do N1 * N2 actually equal DOMAIN_SIZE?
#if (N1 * N2) != 1048576
    #error "FATAL ERROR: N1 * N2 does not equal DOMAIN_SIZE. Matrix logic is broken."
#endif

// CHECK 5: C++ Static Assert (Catches Type/Shift issues the preprocessor misses)
// This runs during the actual C++ compilation phase.
static_assert(DOMAIN_SIZE == 1048576, "Static Assert Failed: DOMAIN_SIZE != 2^20");
static_assert(N1 == 1024, "Static Assert Failed: N1 != 1024");
static_assert(N2 == 1024, "Static Assert Failed: N2 != 1024");

    const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
    static ap_uint<128> twiddles_N[DOMAIN_SIZE];
    static ap_uint<128> twiddles_N1[N1/2];
    static ap_uint<128> twiddles_N2[N2/2];
    static ap_uint<128> inv_offsets[DOMAIN_SIZE];
    
    // Explicitly 32-bit Index helper type
    typedef ap_uint<32> idx_t;

    ap_uint<128> buf[DOMAIN_SIZE];
    ap_uint<128> evals[DOMAIN_SIZE];
    
    #pragma HLS BIND_STORAGE variable=buf type=ram_2p impl=uram
    #pragma HLS BIND_STORAGE variable=evals type=ram_2p impl=uram

    int node_offset = 0; // Initialize these!
    int evals_offset = 0;
    ap_uint<128> alpha;
    
    ap_uint<256> root_i[NUM_ROUNDS];
    hls::stream<ap_uint<64>> transcript;
    #pragma HLS STREAM variable=transcript depth=50
    ap_uint<256> chal; 

    // =========================================================
    // FIX 1: COLUMN_NTT (Matrix Transpose Write)
    // =========================================================
    COLUMN_NTT: for(int i = 0; i < N2; i++){
        ap_uint<128> col_in[N1];
        ap_uint<128> col_out[N1];
        for(int j = 0; j < N1; j++){
            col_in[j] = coef.read();
        }
        ntt_N1(twiddles_N1, col_in, col_out);
        for(int k = 0; k < N1; k++){
            #pragma HLS PIPELINE II=1
            int br_k = bit_reverse(k, LOG_N1);
            
            // FORCE 32-BIT MATH
            idx_t idx = (idx_t)k * (idx_t)N2 + (idx_t)i;
            
            buf[idx] = col_out[br_k]; 
        }
    }
    
    // =========================================================
    // FIX 2: TWIDDLE_MUL (Matrix Access)
    // =========================================================
     TWIDDLE_MUL: for(int k0 = 0; k0 < N1; k0++){
        for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            
            // FORCE 32-BIT MATH
            idx_t idx = (idx_t)k0 * (idx_t)N2 + (idx_t)n0;
            idx_t tw_idx = (idx_t)k0 * (idx_t)n0;
            
            buf[idx] = fp128_mul(buf[idx], twiddles_N[tw_idx]);
        }
    }

    // =========================================================
    // FIX 3: ROW_NTT (Matrix Transpose Read & Linear Write)
    // =========================================================
     ROW_NTT: for(int k0 = 0; k0 < N1; k0++){
        ap_uint<128> row_in[N2];
        ap_uint<128> row_out[N2];
        for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            
            // FORCE 32-BIT MATH
            idx_t idx = (idx_t)k0 * (idx_t)N2 + (idx_t)n0;
            
            row_in[n0] = buf[idx];
        }
        ntt_N2(twiddles_N2, row_in, row_out);
        for(int k1 = 0; k1 < N2; k1++){
            #pragma HLS PIPELINE II=1
            int br_k1 = bit_reverse(k1, LOG_N2);
            
            // FORCE 32-BIT MATH
            idx_t idx_out = (idx_t)k1 * (idx_t)N1 + (idx_t)k0;
            
            evals[idx_out] = row_out[br_k1];
        }   
    }
    
    // =========================================================
    // The rest of your code (Folding) uses simple additions
    // or bit-shifts (>>), which are generally safe from this bug.
    // =========================================================

    TRANSFER_EVALS: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE II=1
        evals_ddr[i] = evals[i];
    }

    LAYER0_LEAF: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE II=1
        ap_uint<256> node_i;
        // Hash input to create leaf
        h_128b(evals[i], node_i);
        // Write leaf directly to DDR
        nodes_ddr[i] = node_i;
    }

    MERKLE_FLAT: for(int i = 0; i < DOMAIN_SIZE-1 ; i++){
        #pragma HLS PIPELINE
        ap_uint<256> left = nodes_ddr[2*i];
        ap_uint<256> right = nodes_ddr[2*i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        
        // 3. Write parent directly to DDR
        nodes_ddr[DOMAIN_SIZE + i] = parent;
    }
ap_uint<256> final_root = nodes_ddr[2*DOMAIN_SIZE - 2];
    
    // Write to the output stream/buffer
    roots.write(final_root);

// ======================================================
    // ROUND 1
    // ======================================================
    
    // 1. Transcript & Alpha
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II= 1
        transcript.write(root_i[0].range(64*(i+1)-1, 64*i));
    }
    ap_uint<128> msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0); 

    // 2. Setup Offsets for Round 1
    node_offset += 2*DOMAIN_SIZE - 1; // Skip L0 Tree
    evals_offset += DOMAIN_SIZE;      // Skip L0 Evals
    int offset_ptr = 0;               // Start of inv_offsets
    int half = DOMAIN_SIZE >> 1;      // R1 Size (N/2)

    // 3. Fold & Commit Leaves
    for(int i=0; i < (DOMAIN_SIZE>>1); i++){
        #pragma HLS PIPELINE II = 1
        // ... [Math is correct] ...
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half];
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);
        
        buf[i] = folded_val;
        evals_ddr[evals_offset + i] = folded_val;
    }

    // 4. Hash Leaves
    for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE II=1
        // READ FROM BUF
            ap_uint<256> leaf_node;
            h_128b(buf[i], leaf_node);
            
            // Write to DDR
            nodes_ddr[node_offset + i] = leaf_node;
    }
    node_offset += half; 
    for(int i = 0; i < (DOMAIN_SIZE >> 1)- 1; i++){
        #pragma HLS PIPELINE
            ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }
    root_i[1] = nodes_ddr[node_offset + 2*half - 2];
    roots.write(root_i[1]); 
    
    // ======================================================
    // ROUND 2
    // ======================================================
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 2;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[1].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>2); i++){
        #pragma HLS PIPELINE II = 1
        
        ap_uint<128> f_x     = buf[i];
        ap_uint<128> f_neg_x = buf[i + half]; // buf is correct here
        // ... [Math is correct] ...
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        evals[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE >>2); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<256> leaf_node; 
        h_128b(evals[i], leaf_node);
        nodes_ddr[node_offset + i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>2) - 1; i++){
        #pragma HLS PIPELINE  
            ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[2] = nodes_ddr[node_offset + 2*half - 2];
    roots.write(root_i[2]);
    
    // ROUND 3
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 3;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[2].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>3); i++){
        #pragma HLS PIPELINE II = 1
        
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        buf[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>3); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(buf[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>3)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[3] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[3]);

    //ROUND 4
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 4;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[3].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>4); i++){
        #pragma HLS PIPELINE II = 1
        
        ap_uint<128> f_x     = buf[i];
        ap_uint<128> f_neg_x = buf[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        evals[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>4); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(evals[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>4)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[4] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[4]);

    //ROUND 5
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 5;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[4].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>5); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        buf[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>5); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(buf[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>5)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[5] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[5]);


    //ROUND 6
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 6;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[5].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>6); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = buf[i];
        ap_uint<128> f_neg_x = buf[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        evals[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>6); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<256> leaf_node; 
        h_128b(evals[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>6)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[6] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[6]);

    //ROUND 7
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 7;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[6].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>7); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        buf[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
       for(int i = 0; i < (DOMAIN_SIZE>>7); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(buf[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>7)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[7] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[7]);

    //ROUND 8
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 8;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[7].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>8); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = buf[i];
        ap_uint<128> f_neg_x = buf[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        evals[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
           for(int i = 0; i < (DOMAIN_SIZE>>8); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(evals[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>8)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[8] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[8]);

    //ROUND 9
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 9;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[8].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>9); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        buf[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>9); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(buf[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>9)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[9] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[9]);
    //ROUND 10
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 10;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[9].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>10); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = buf[i];
        ap_uint<128> f_neg_x = buf[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        evals[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
       for(int i = 0; i < (DOMAIN_SIZE>>10); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(evals[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>10)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[10] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[10]);

    //ROUND 11
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 11;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[10].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>11); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        buf[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>11); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(buf[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>11)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[11] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[11]);

    //ROUND 12
    offset_ptr += half; 
    node_offset += half - 1; 
    evals_offset += half;
    half = DOMAIN_SIZE >> 12;
    for(int i = 0; i < 4; i++){
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);

    // 2. Fold (Reads buf, Writes evals)
    for(int i=0; i < (DOMAIN_SIZE>>12); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = buf[i];
        ap_uint<128> f_neg_x = buf[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        evals[i] = folded_val; // Ping-pong back to evals
        evals_ddr[evals_offset + i] = folded_val;
    }
    for(int i = 0; i < (DOMAIN_SIZE>>12); i++){
        #pragma HLS PIPELINE II=1  
        ap_uint<256> leaf_node; 
        h_128b(evals[i], leaf_node);
        nodes_ddr[node_offset+i] = leaf_node;
    }
    node_offset += half;

    // 5. Hash Internals (R2)
    for(int i = 0; i < (DOMAIN_SIZE>>12)-1; i++){
        #pragma HLS PIPELINE   
         ap_uint<256> left  = nodes_ddr[node_offset + 2*i];
            ap_uint<256> right = nodes_ddr[node_offset + 2*i + 1];
            ap_uint<256> parent;
            h_512b(left, right, parent);
            nodes_ddr[node_offset + half + i] = parent;
    }

    root_i[12] = nodes_ddr[node_offset + 2*half - 2];;
    roots.write(root_i[12]);
    //ROUND 13 - FINAL ROUND
    offset_ptr += half; 
    half = DOMAIN_SIZE>> 13;
        for(int i = 0; i < 4; i++){
        transcript.write(root_i[12].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha=chal.range(127,0);
    for(int i=0; i < (DOMAIN_SIZE>>13); i++){
        #pragma HLS PIPELINE II = 1
        ap_uint<128> f_x     = evals[i];
        ap_uint<128> f_neg_x = evals[i + half]; // buf is correct here
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv_offsets[offset_ptr+ i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded_val = fp128_add(a, alpha_b);

        buf[i] = folded_val; // Ping-pong back to evals
        //evals_ddr[evals_offset + i] = folded_val;
    }
    OUTPUT_FROM_BUF: for(int i = 0; i < REMAINDER_SIZE; i++){
        #pragma HLS PIPELINE II=1
        remainder.write(buf[i]);
    }
    msgLen = 0;
    for(int i = 0; i < NUM_ROUNDS; i++){
        for(int j = 0; j < 4; j++){
            #pragma HLS PIPELINE II=1
            transcript.write(root_i[i].range(64*(j+1)-1, 64*j));
            msgLen+= 256/8;
            
        }
    }
    get_chal(transcript, msgLen, chal);
    query_challenge = chal;
    
}

//========================================
// FRI Query Phase
//========================================
void fri_query(
    ap_uint<256> &query_challenge,
    ap_uint<128> *evals_ddr,
    ap_uint<256> *nodes_ddr,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths
){
    // Optimization: Calculate offsets once at start
    // These match the 'node_offset' and 'evals_offset' increment logic 
    // from your manual unrolling in fri_commit.
    int tree_offsets[NUM_ROUNDS];
    int eval_offsets[NUM_ROUNDS];
    #pragma HLS ARRAY_PARTITION variable=tree_offsets complete
    #pragma HLS ARRAY_PARTITION variable=eval_offsets complete
    
    int t_off = 0;
    int e_off = 0;
    
    COMPUTE_OFFSETS: for(int r = 0; r < NUM_ROUNDS; r++){
        #pragma HLS PIPELINE II=1
        int N = DOMAIN_SIZE >> r;
        tree_offsets[r] = t_off;
        eval_offsets[r] = e_off;
        
        // In fri_commit, you write Leaves + Internals = 2*N - 1 nodes
        // except for the last round, but the offset logic holds.
        t_off += (2 * N) - 2; // Note: In commit you did 2*N-2 for the root index logic, 
                              // but allocated space is likely aligned. 
                              // Standard Merkle size is 2*N-1. 
                              // Adjusting to 2*N-1 to match standard linearized tree layout.
        t_off += 1; // Correction for 0-indexing safety
        e_off += N;
    }
    
    // Derive query positions from the random challenge
    // We extract 16 bits per query. 
    int positions[NUM_QUERIES];
    #pragma HLS ARRAY_PARTITION variable=positions complete

    DERIVE_POS: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS PIPELINE II=1
        // Ensure we don't shift out of the 256-bit bound
        int shift = (q * 16) % 256; 
        ap_uint<16> raw = query_challenge.range(shift + 15, shift);
        
        // Initial position is modulo the Domain Size
        positions[q] = raw & (DOMAIN_SIZE - 1);
    }
    
    // =========================================================
    // EXECUTE QUERIES
    // =========================================================
    // Outer loop over queries. 
    // Since DDR access is high latency, we treat this sequentially.
    QUERY_LOOP: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS LOOP_TRIPCOUNT max=NUM_QUERIES
        
        int pos = positions[q];
        
        // For each layer of the FRI Commit
        LAYER_LOOP: for(int r = 0; r < NUM_ROUNDS; r++){
            #pragma HLS LOOP_TRIPCOUNT max=NUM_ROUNDS
            
            // Current Layer Domain Size
            int tree_depth = LOG_DOMAIN_SIZE - r;
            int N = 1 << tree_depth;
            int half = N >> 1;
            
            // Fold position to current layer
            // If pos was 5, and N=16 (half=8), pos_lo is 5.
            // If pos was 13, pos_lo is 5.
            int pos_lo = pos % half; 
            int pos_hi = pos_lo + half;
            
            // 1. Read Evaluation Pair (f(x), f(-x)) from DDR
            // -----------------------------------------------
            int base_eval_addr = eval_offsets[r];
            ap_uint<128> f_x = evals_ddr[base_eval_addr + pos_lo];
            ap_uint<128> f_neg_x = evals_ddr[base_eval_addr + pos_hi];
            
            proof_evals.write(f_x);
            proof_evals.write(f_neg_x);
            
            // 2. Open Merkle Path
            // -----------------------------------------------
            int current_idx = pos_lo; // We are proving existence of value at pos_lo
            int current_tree_offset = tree_offsets[r];
            int current_level_size = N; 
            
            // Iterate up the tree for this layer
            MERKLE_PATH: for(int d = 0; d < tree_depth; d++){
                #pragma HLS PIPELINE II=1
                #pragma HLS LOOP_TRIPCOUNT max=20 // Max depth for 2^20
                
                int sibling_idx = current_idx ^ 1;
                
                // Read sibling hash from DDR
                // Memory Layout: [Level 0 (Leaves)] [Level 1] [Level 2] ...
                // current_tree_offset updates to point to the start of the current level
                ap_uint<256> sibling = nodes_ddr[current_tree_offset + sibling_idx];
                proof_paths.write(sibling);
                
                // Move up to parent
                current_idx = current_idx >> 1;
                
                // Move offset past the current level
                current_tree_offset += current_level_size;
                current_level_size = current_level_size >> 1;
            }
            
            // Update position for the NEXT round (folding)
            // The position in the next layer is simply pos mod (next_domain_size)
            // which is equivalent to pos_lo.
            pos = pos_lo;
        }
    }
}

//========================================
// FRI Top Level
//========================================
void fri_top(
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    ap_uint<128> *evals_ddr,
    ap_uint<256> *nodes_ddr
){
    // AXI Master ports for DDR access
    #pragma HLS INTERFACE m_axi port=evals_ddr offset=slave latency=32 \
        depth=2097152 max_write_burst_length=32 max_read_burst_length=32 bundle=gmem0
        
    #pragma HLS INTERFACE m_axi port=nodes_ddr offset=slave latency=32 \
        depth=4194304 max_write_burst_length=32 max_read_burst_length=32 bundle=gmem1
    
    // AXI Stream ports
    #pragma HLS INTERFACE axis port=coef
    #pragma HLS INTERFACE axis port=roots
    #pragma HLS INTERFACE axis port=remainder
    #pragma HLS INTERFACE axis port=proof_evals
    #pragma HLS INTERFACE axis port=proof_paths

    // Control interface (AXI-Lite)
    // Required to start the IP and set base addresses for evals_ddr/nodes_ddr
    #pragma HLS INTERFACE s_axilite port=return bundle=control
    #pragma HLS INTERFACE s_axilite port=evals_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=nodes_ddr bundle=control

    ap_uint<256> query_challenge;
    
    // 1. Commit Phase
    // Note: twiddles and offsets are STATIC inside fri_commit, so we do not pass them here.
    fri_commit(
        coef, 
        roots, 
        remainder,
        evals_ddr, 
        nodes_ddr,
        query_challenge
    );
    
    // 2. Query Phase
    // Depends on query_challenge produced by fri_commit
    fri_query(
        query_challenge,
        evals_ddr, 
        nodes_ddr,
        proof_evals,
        proof_paths
    );
}