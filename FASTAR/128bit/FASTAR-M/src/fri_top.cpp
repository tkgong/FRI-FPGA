#include "defs.h"
#include "hash.h"
#include "eval.h"
#include "fiat_shamir.h"
#include "ap_int.h"
#include "math.h"
#include <hls_stream.h>
#include "twiddles_N.h"
#include "twiddles_N1.h"
#include "twiddles_N2.h"
#include "inv_offsets.h"

void fri_commit(
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder_strm,
    ap_uint<128> *evals_ddr,
    const ap_uint<128> *twiddles_ddr,

    ap_uint<128> *intermediate_ddr, 
    ap_uint<256> *nodes_ddr,
    ap_uint<128> *inv_offsets_ddr,
    ap_uint<256> &query_challenge
){
    // Place this inside fri_commit, before the logic starts
#pragma HLS ALLOCATION function instances=h_128b limit=1
#pragma HLS ALLOCATION function instances=h_512b limit=1
//#pragma HLS ALLOCATION function instances=fp128_mul limit=1
    const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
    static ap_uint<128> twiddles_N1[N1/2];
    static ap_uint<128> twiddles_N2[N2/2];
#pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram
    // // Bank 0: Evaluations (Heavy R/W in later stages)
    // #pragma HLS INTERFACE m_axi port=evals_ddr        bundle=gmem0 offset=slave latency=64 max_write_burst_length=32
    
    // // Bank 1: Merkle Nodes (Heavy R/W in later stages)
    // #pragma HLS INTERFACE m_axi port=nodes_ddr        bundle=gmem1 offset=slave latency=64
    
    // // Bank 2: NTT Intermediate (Heavy R/W during NTT)
    // #pragma HLS INTERFACE m_axi port=intermediate_ddr bundle=gmem2 offset=slave latency=64 max_read_burst_length=256 max_write_burst_length=256
    
    // // Bank 3: Read-Only Data (Twiddles & Offsets)
    // #pragma HLS INTERFACE m_axi port=twiddles_ddr     bundle=gmem3 offset=slave latency=64 max_read_burst_length=256
    // #pragma HLS INTERFACE m_axi port=inv_offsets_ddr  bundle=gmem3 offset=slave latency=64
    
    // Local BRAM storage for small twiddle factors
    #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram
    ap_uint<256> root_i[NUM_ROUNDS]; 
    ap_uint<128> msgLen;
    ap_uint<256> chal;
    ap_uint<128> alpha;
    hls::stream<ap_uint<64>> transcript;
    int offset_ptr = 0;
    int node_offset = 0;
    int evals_offset = 0;
    // =========================================================================
    // 2. Execute NTT (Layer 0)
    // =========================================================================
    // Reads from 'coef' stream
    // Uses 'intermediate_ddr' as scratchpad (Matrix Transpose)
    // Writes final result to 'evals_ddr' (Offset 0)
    
    ntt(
        twiddles_ddr,      // Large twiddles from DDR (gmem3)
        twiddles_N1,       // Small twiddles (BRAM)
        twiddles_N2,       // Small twiddles (BRAM)
        coef,              // Input Stream
        intermediate_ddr,  // Scratchpad (gmem2)
        evals_ddr,         // Output (gmem0)
        0                  // ddr_offset (Start at 0 for Layer 0)
    );

    LAYER0_LEAF_HASH_LOOP: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[i];
        ap_uint<256> leaf_node;
        h_128b(val, leaf_node);
        nodes_ddr[DOMAIN_SIZE+ i] = leaf_node; 
    }
    
    BRANCH_LOOP: for(int i = DOMAIN_SIZE - 1; i > 0; i--){
        #pragma HLS PIPELINE
        
        // Burst Read Children
        ap_uint<256> left  = nodes_ddr[2 * i];
        ap_uint<256> right = nodes_ddr[2 * i + 1];
        
        ap_uint<256> parent;
        
        // Use the non-inlined wrapper to fix the 13.7ns timing violation
        h_512b(left, right, parent);

        // Write Parent
        nodes_ddr[i] = parent;
        if (i == 1){
            root_i[0] = parent; 
        }    
    }
    ap_uint<256> current_root = nodes_ddr[1];
    
    // Save for transcript/output
    root_i[0] = current_root; 
    roots.write(current_root);

 // ======================================================
    // ROUND 1
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II= 1
        transcript.write(root_i[0].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0); 

    // Setup Offsets for Round 1
    node_offset += 2*DOMAIN_SIZE; // Skip L0 Tree
    evals_offset += DOMAIN_SIZE;  // Skip L0 Evals
    offset_ptr = 0;               // Start of inv_offsets
    int half = DOMAIN_SIZE >> 1;  // R1 Size (N/2)

    // 1. FOLD PHASE (Reads L0 -> Writes R1 Evals)
    FOLD_R1: for(int i = 0; i < (DOMAIN_SIZE>>1); i++){
        #pragma HLS PIPELINE II=1
        
        ap_uint<128> f_x     = evals_ddr[i];          // Read from Base 0
        ap_uint<128> f_neg_x = evals_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 
        
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b); 
        ap_uint<128> folded  = fp128_add(a, alpha_b); 
        
        evals_ddr[evals_offset + i] = folded;      
    }

    // 2. LEAF HASH PHASE (Reads R1 Evals -> Writes R1 Leaves)
    LEAF_HASH_R1: for(int i = 0; i < (DOMAIN_SIZE>>1); i++){
        #pragma HLS PIPELINE
        
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        
        // Write to Upper Half of Heap
        nodes_ddr[node_offset + half + i] = leaf;
    }
    
    // 3. BRANCH HASH PHASE
    BRANCH_HASH_R1: for(int i = (DOMAIN_SIZE>>1) - 1; i > 0; i--){
        #pragma HLS PIPELINE 
        
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent); // Use Reg Wrapper
        
        nodes_ddr[idx_self] = parent;
    }
    
    // Extract Root
    root_i[1] = nodes_ddr[node_offset + 1];
    roots.write(root_i[1]);
    
    // ======================================================
    // ROUND 2
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[1].range(64*(i+1)-1, 64*i)); 
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 
    
    // Capture Source Address
    int r1_evals_start = evals_offset; 

    // Update Offsets
    offset_ptr   += half;       // Skip R1 Inv Offsets
    node_offset  += 2 * half;   // Skip R1 Tree 
    evals_offset += half;       // Skip R1 Evals 
    
    // Update Half for R2 (N/4)
    half = half >> 1; 
    
    // 1. FOLD PHASE (Reads R1 -> Writes R2 Evals)
    FOLD_R2: for(int i = 0; i < (DOMAIN_SIZE>>2); i++){
        #pragma HLS PIPELINE II=1
        
        ap_uint<128> f_x     = evals_ddr[r1_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r1_evals_start + half + i]; // Logic: r1_start + (N/4) + i? NO.
                                                                     // Logic: Source Size is 2*half. 
                                                                     // Left: 0..half-1. Right: half..2*half-1.
                                                                     // Correct Index: r1_start + half + i
        
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    // 2. LEAF HASH PHASE (Reads R2 Evals -> Writes R2 Leaves)
    LEAF_HASH_R2: for(int i = 0; i < (DOMAIN_SIZE>>2); i++){
        #pragma HLS PIPELINE
        
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);

        nodes_ddr[node_offset + half + i] = leaf;
    }
    
    // 3. BRANCH HASH PHASE
    BRANCH_HASH_R2: for(int i = (DOMAIN_SIZE>>2) - 1; i > 0; i--){
        #pragma HLS PIPELINE

        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent);
        
        nodes_ddr[idx_self] = parent;
    }

    // Extract Root
    root_i[2] = nodes_ddr[node_offset + 1];
    roots.write(root_i[2]);
    
    //ROUND 3
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[2].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha=chal.range(127,0); 

    int r2_evals_start = evals_offset;
    offset_ptr += half;
    node_offset += 2*half;
    evals_offset +=half;
    half = DOMAIN_SIZE >> 3;
    FOLD_R3: for(int i = 0; i < (DOMAIN_SIZE>>3); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x = evals_ddr[r2_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r2_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }
    LEAF_HASH_R3: for(int i = 0; i < (DOMAIN_SIZE>>3); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R3: for(int i = (DOMAIN_SIZE>>3)-1; i>0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent);
        
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[3] = nodes_ddr[node_offset+1];
    roots.write(root_i[3]);
    
    //ROUND 4
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[3].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha=chal.range(127,0); 

    int r3_evals_start = evals_offset;
    offset_ptr += half;
    node_offset += 2*half;
    evals_offset +=half;
    half = DOMAIN_SIZE >> 4;
    FOLD_R4: for(int i = 0; i < (DOMAIN_SIZE>>4); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x = evals_ddr[r3_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r3_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }
    LEAF_HASH_R4: for(int i = 0; i < (DOMAIN_SIZE>>4); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R4: for(int i = (DOMAIN_SIZE>>4)-1; i>0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent);
        
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[4] = nodes_ddr[node_offset+1];
    roots.write(root_i[4]);
    
    //ROUND 5
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[4].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha=chal.range(127,0); 

    int r4_evals_start = evals_offset;
    offset_ptr += half;
    node_offset += 2*half;
    evals_offset +=half;
    half = DOMAIN_SIZE >> 5;
    FOLD_R5: for(int i = 0; i < (DOMAIN_SIZE>>5); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x = evals_ddr[r4_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r4_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }
    LEAF_HASH_R5: for(int i = 0; i < (DOMAIN_SIZE>>5); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R5: for(int i = (DOMAIN_SIZE>>5)-1; i>0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent);
        
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[5] = nodes_ddr[node_offset+1];
    roots.write(root_i[5]);
    
    // ======================================================
    // ROUND 6
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[5].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r5_evals_start = evals_offset;
    
    // Update offsets using the previous 'half' (Size of Round 5)
    offset_ptr   += half;
    node_offset  += 2*half;
    evals_offset += half;
    
    // Set half for Round 6 (N/64)
    half = DOMAIN_SIZE >> 6;

    FOLD_R6: for(int i = 0; i < (DOMAIN_SIZE>>6); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[r5_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r5_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R6: for(int i = 0; i < (DOMAIN_SIZE>>6); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R6: for(int i = (DOMAIN_SIZE>>6)-1; i > 0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent);
        
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[6] = nodes_ddr[node_offset+1];
    roots.write(root_i[6]);

    // ======================================================
    // ROUND 7
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[6].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r6_evals_start = evals_offset;
    
    // Update offsets using the previous 'half' (Size of Round 6)
    offset_ptr   += half;
    node_offset  += 2*half;
    evals_offset += half;
    
    // Set half for Round 7 (N/128)
    half = DOMAIN_SIZE >> 7;

    FOLD_R7: for(int i = 0; i < (DOMAIN_SIZE>>7); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[r6_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r6_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R7: for(int i = 0; i < (DOMAIN_SIZE>>7); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R7: for(int i = (DOMAIN_SIZE>>7)-1; i > 0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;

        h_512b(left, right, parent);
        
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[7] = nodes_ddr[node_offset+1];
    roots.write(root_i[7]);

    // ======================================================
    // ROUND 8
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[7].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r7_evals_start = evals_offset;
    
    offset_ptr   += half;
    node_offset  += 2*half;
    evals_offset += half;
    half = DOMAIN_SIZE >> 8;

    FOLD_R8: for(int i = 0; i < (DOMAIN_SIZE>>8); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[r7_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r7_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R8: for(int i = 0; i < (DOMAIN_SIZE>>8); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R8: for(int i = (DOMAIN_SIZE>>8)-1; i > 0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[8] = nodes_ddr[node_offset+1];
    roots.write(root_i[8]);

    // ======================================================
    // ROUND 9
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[8].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r8_evals_start = evals_offset;
    
    offset_ptr   += half;
    node_offset  += 2*half;
    evals_offset += half;
    half = DOMAIN_SIZE >> 9;

    FOLD_R9: for(int i = 0; i < (DOMAIN_SIZE>>9); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[r8_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r8_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R9: for(int i = 0; i < (DOMAIN_SIZE>>9); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R9: for(int i = (DOMAIN_SIZE>>9)-1; i > 0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[9] = nodes_ddr[node_offset+1];
    roots.write(root_i[9]);

    // ======================================================
    // ROUND 10
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[9].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r9_evals_start = evals_offset;
    
    offset_ptr   += half;
    node_offset  += 2*half;
    evals_offset += half;
    half = DOMAIN_SIZE >> 10;

    FOLD_R10: for(int i = 0; i < (DOMAIN_SIZE>>10); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[r9_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r9_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R10: for(int i = 0; i < (DOMAIN_SIZE>>10); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R10: for(int i = (DOMAIN_SIZE>>10)-1; i > 0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[10] = nodes_ddr[node_offset+1];
    roots.write(root_i[10]);

    // ======================================================
    // ROUND 11
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[10].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r10_evals_start = evals_offset;
    
    offset_ptr   += half;
    node_offset  += 2*half;
    evals_offset += half;
    half = DOMAIN_SIZE >> 11;

    FOLD_R11: for(int i = 0; i < (DOMAIN_SIZE>>11); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[r10_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r10_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R11: for(int i = 0; i < (DOMAIN_SIZE>>11); i++){
        #pragma HLS PIPELINE
        ap_uint<128> val = evals_ddr[evals_offset + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R11: for(int i = (DOMAIN_SIZE>>11)-1; i > 0; i--){
        #pragma HLS PIPELINE
        int idx_left  = node_offset + 2*i;
        int idx_right = node_offset + (2*i+1);
        int idx_self  = node_offset + i;
        
        ap_uint<256> left  = nodes_ddr[idx_left];
        ap_uint<256> right = nodes_ddr[idx_right];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[idx_self] = parent;
    }
    
    root_i[11] = nodes_ddr[node_offset+1];
    roots.write(root_i[11]);

    // // ======================================================
    // // ROUND 12
    // // ======================================================
    // for(int i = 0; i < 4; i++){
    //     #pragma HLS PIPELINE II=1
    //     transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    // }
    // msgLen = 256/8;
    // get_chal(transcript, msgLen, chal); 
    // alpha = chal.range(127,0); 

    // int r11_evals_start = evals_offset;
    
    // offset_ptr   += half;
    // node_offset  += 2*half;
    // evals_offset += half;
    // half = DOMAIN_SIZE >> 12;

    // FOLD_R12: for(int i = 0; i < (DOMAIN_SIZE>>12); i++){
    //     #pragma HLS PIPELINE II=1
    //     ap_uint<128> f_x     = evals_ddr[r11_evals_start + i];
    //     ap_uint<128> f_neg_x = evals_ddr[r11_evals_start + half + i];
    //     ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

    //     ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
    //     ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
    //     ap_uint<128> a       = fp128_mul(sum, INV_TWO);
    //     ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
    //     ap_uint<128> b       = fp128_mul(b_raw, inv);
    //     ap_uint<128> alpha_b = fp128_mul(alpha, b);
    //     ap_uint<128> folded  = fp128_add(a, alpha_b);
        
    //     evals_ddr[evals_offset + i] = folded;
    // }

    // LEAF_HASH_R12: for(int i = 0; i < (DOMAIN_SIZE>>12); i++){
    //     #pragma HLS PIPELINE
    //     ap_uint<128> val = evals_ddr[evals_offset + i];
    //     ap_uint<256> leaf;
    //     h_128b(val, leaf);
    //     nodes_ddr[node_offset + half + i] = leaf;
    // }

    // BRANCH_HASH_R12: for(int i = (DOMAIN_SIZE>>12)-1; i > 0; i--){
    //     #pragma HLS PIPELINE
    //     int idx_left  = node_offset + 2*i;
    //     int idx_right = node_offset + (2*i+1);
    //     int idx_self  = node_offset + i;
        
    //     ap_uint<256> left  = nodes_ddr[idx_left];
    //     ap_uint<256> right = nodes_ddr[idx_right];
    //     ap_uint<256> parent;
    //     h_512b(left, right, parent);
    //     nodes_ddr[idx_self] = parent;
    // }
    
    // root_i[12] = nodes_ddr[node_offset+1];
    // roots.write(root_i[12]);
    
    // ======================================================
    // ROUND 12 - FINAL ROUND
    // ======================================================
    
    // 1. Update Transcript with Round 12 Root to get Alpha for Round 13
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    // 2. Setup Pointers
    int r12_evals_start = evals_offset;

    // Update offsets by the size of the previous round (R12)
    offset_ptr   += half;      // Skip R12 Inv Offsets
    node_offset  += 2*half;    // Skip R12 Merkle Tree
    evals_offset += half;      // Skip R12 Evals

    // Set half to the Final Round size (N/8192)
    half = DOMAIN_SIZE >> 12;
    int remainder_size = DOMAIN_SIZE >> 12;

    // 3. FOLD PHASE (DDR -> DDR)
    FOLD_R13: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
        #pragma HLS PIPELINE II=1
        
        // Read from DDR (Round 12 Output)
        ap_uint<128> f_x     = evals_ddr[r12_evals_start + i];
        ap_uint<128> f_neg_x = evals_ddr[r12_evals_start + half + i];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i]; 

        // Folding Arithmetic
        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);
        
        // Write Final Remainder to DDR
        evals_ddr[evals_offset + i] = folded;
    }

    // 4. Output Remainder to Stream (Reading back from DDR)
    // Note: If size is small, this overhead is negligible.
    OUTPUT_FINAL: for(int i = 0; i < remainder_size; i++){
        #pragma HLS PIPELINE II=1
        remainder_strm.write(evals_ddr[evals_offset + i]); // Assuming 'remainder' stream exists
    }

    // 5. Final Transcript Aggregation (for Query Challenge)
    msgLen = 0;
    FINAL_TRANSCRIPT: for(int i = 0; i < NUM_ROUNDS; i++){
        for(int j = 0; j < 4; j++){
            #pragma HLS PIPELINE II=1
            transcript.write(root_i[i].range(64*(j+1)-1, 64*j));
            msgLen += 256/8;
        }
    }
    
    get_chal(transcript, msgLen, chal);
    query_challenge = chal; 
    
}

// =========================================================
// FRI QUERY PHASE (DDR Optimized)
// =========================================================
void fri_query(
    ap_uint<256> &query_challenge,
    ap_uint<128> *evals_ddr,
    ap_uint<256> *nodes_ddr,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths
){
    // 1. Pre-calculate Offsets for every round
    // We must mirror the 'node_offset' and 'evals_offset' increment logic 
    // exactly as it appears in fri_commit to find the data in DDR.
    int tree_offsets[NUM_ROUNDS + 1]; // +1 for L0
    int eval_offsets[NUM_ROUNDS + 1];
    #pragma HLS ARRAY_PARTITION variable=tree_offsets complete
    #pragma HLS ARRAY_PARTITION variable=eval_offsets complete
    
    int t_off = 0;
    int e_off = 0;
    
    // Setup Layer 0 Offsets
    tree_offsets[0] = 0;
    eval_offsets[0] = 0;

    // Calculate offsets for Rounds 1..13 based on previous sizes
    // Logic: In commit, after L0 (size N), we did:
    // node_offset += 2*N; evals_offset += N;
    int current_domain = DOMAIN_SIZE;
    
    COMPUTE_OFFSETS: for(int r = 0; r < NUM_ROUNDS; r++){
        #pragma HLS PIPELINE II=1
        
        // The offsets for Round (r+1) start where Round (r) ended
        t_off += 2 * current_domain;
        e_off += current_domain;
        
        tree_offsets[r+1] = t_off;
        eval_offsets[r+1] = e_off;
        
        current_domain = current_domain >> 1;
    }
    
    // 2. Derive Query Positions from the Challenge
    // We extract 16 bits per query from the 256-bit challenge.
    int positions[NUM_QUERIES];
    #pragma HLS ARRAY_PARTITION variable=positions complete

    DERIVE_POS: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS PIPELINE II=1
        int shift = (q * 16) % 256; 
        ap_uint<16> raw = query_challenge.range(shift + 15, shift);
        positions[q] = raw & (DOMAIN_SIZE - 1);
    }
    
    // 3. Execute Queries
    // Reads are from DDR, so this is latency-bound. 
    // We process queries sequentially to maximize burst potential if possible,
    // though random access patterns limit burst efficiency.
    QUERY_LOOP: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS LOOP_TRIPCOUNT max=NUM_QUERIES
        
        int pos = positions[q];
        
        // Iterate through L0 and all Folding Rounds
        // Note: We only query up to NUM_ROUNDS (0..12). 
        // Round 13 is the final remainder, often treated differently, 
        // but here we follow the standard folding path logic.
        LAYER_LOOP: for(int r = 0; r < NUM_ROUNDS; r++){
            #pragma HLS LOOP_TRIPCOUNT max=NUM_ROUNDS
            
            int current_N = DOMAIN_SIZE >> r;
            int half = current_N >> 1;
            
            // In FRI, we check f(x) and f(-x).
            // x is at 'pos', -x is at 'pos + half' (in the folded domain)
            // We strictly normalize 'pos' to be the lower index.
            int pos_lo = pos % half; 
            int pos_hi = pos_lo + half;
            
            // A. Read Evaluation Pair (f(x), f(-x)) from DDR
            int base_eval_addr = eval_offsets[r];
            ap_uint<128> f_x     = evals_ddr[base_eval_addr + pos_lo];
            ap_uint<128> f_neg_x = evals_ddr[base_eval_addr + pos_hi];
            
            proof_evals.write(f_x);
            proof_evals.write(f_neg_x);
            
            // B. Open Merkle Path
            // The Merkle tree for this round is stored at tree_offsets[r].
            // The leaves of this tree are the evaluations we just read.
            // In your fri_commit, leaves are stored at index 'current_N' to '2*current_N - 1'
            // in the local heap.
            
            int current_idx = pos_lo; 
            int local_tree_offset = tree_offsets[r];
            int tree_level_size = current_N; // Number of nodes in the current level of the heap
            
            // Calculate depth: log2(current_N)
            // For L0 (N=1M), depth is 20. For R12, depth is small.
            // We use a fixed upper bound for loops.
            int depth = 0;
            // Simple log2 calc for loop bound
            for(int d=0; d<20; d++) { if((1<<d) == current_N) depth = d; } 
            
            MERKLE_PATH: for(int d = 0; d < 20; d++){
                #pragma HLS PIPELINE II=1
                if(d >= depth) break; // Emulate variable bound loop
                
                int sibling_idx = current_idx ^ 1;
                
                // Address Logic:
                // In fri_commit, you wrote: nodes_ddr[node_offset + half + i] = leaf;
                // This means the array is a standard heap.
                // Level k (where 0 is root) starts at index 2^k? 
                // No, your code writes leaves to the second half of the array.
                // Address = local_tree_offset + tree_level_size + sibling_idx
                
                ap_uint<256> sibling = nodes_ddr[local_tree_offset + tree_level_size + sibling_idx];
                proof_paths.write(sibling);
                
                // Move up to parent
                current_idx = current_idx >> 1;
                tree_level_size = tree_level_size >> 1;
            }
            
            // C. Update position for the NEXT round
            // The folding maps index 'i' and 'i+half' to 'i' in the next layer.
            pos = pos_lo;
        }
    }
}

// =========================================================
// TOP LEVEL
// =========================================================
void fri_top(
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    ap_uint<128> *evals_ddr,
    ap_uint<128> *intermediate_ddr,
    ap_uint<256> *nodes_ddr,
    ap_uint<128> *twiddles_ddr,
    ap_uint<128> *inv_offsets_ddr
){
    // Map AXI Masters
    #pragma HLS INTERFACE m_axi port=evals_ddr       offset=slave bundle=gmem0 latency=64 depth=2097152
    #pragma HLS INTERFACE m_axi port=nodes_ddr       offset=slave bundle=gmem1 latency=64 depth=4194304
    #pragma HLS INTERFACE m_axi port=intermediate_ddr offset=slave bundle=gmem2 latency=64
    #pragma HLS INTERFACE m_axi port=twiddles_ddr    offset=slave bundle=gmem3 latency=64
    #pragma HLS INTERFACE m_axi port=inv_offsets_ddr offset=slave bundle=gmem3 latency=64

    // Map AXI Streams
    #pragma HLS INTERFACE axis port=coef
    #pragma HLS INTERFACE axis port=roots
    #pragma HLS INTERFACE axis port=remainder
    #pragma HLS INTERFACE axis port=proof_evals
    #pragma HLS INTERFACE axis port=proof_paths
    
    // Map Control (S_AXILITE)
    #pragma HLS INTERFACE s_axilite port=return bundle=control
    #pragma HLS INTERFACE s_axilite port=evals_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=nodes_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=intermediate_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=twiddles_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=inv_offsets_ddr bundle=control
    
    // Local challenge storage to pass between phases
    ap_uint<256> query_challenge;

    // 1. Commit Phase
    fri_commit(
        coef, 
        roots, 
        remainder, 
        evals_ddr, 
        twiddles_ddr,
        intermediate_ddr, 
        nodes_ddr, 
        inv_offsets_ddr, 
        query_challenge
    );
    
    // 2. Query Phase
    fri_query(
        query_challenge, 
        evals_ddr, 
        nodes_ddr, 
        proof_evals, 
        proof_paths
    );
}