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
    hls::stream<ap_uint<128>> &remainder_strm,
    ap_uint<128> *mem_ddr,
    ap_uint<256> &query_challenge
){
    #pragma HLS ALLOCATION function instances=h_128b limit=1
    #pragma HLS ALLOCATION function instances=h_512b limit=1
    
    const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
    
    static ap_uint<128> twiddles_N1[N1/2];
    static ap_uint<128> twiddles_N2[N2/2];
    #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram

    ap_uint<256> root_i[NUM_ROUNDS]; 
    ap_uint<256> chal;
    ap_uint<128> alpha;
    hls::stream<ap_uint<64>> transcript;

    // =========================================================================
    // 0. POINTER INITIALIZATION
    // =========================================================================
    
    // Fixed offsets for Layer 0
    int ptr_twid  = 0;
    int ptr_inter = DOMAIN_SIZE;     
    
    // Dynamic Pointers (Updated manually)
    int ptr_eval_src = DOMAIN_SIZE * 2;  // R0 Evals
    int ptr_tree_src = DOMAIN_SIZE * 3;  // R0 Tree
    
    // Inverse Pointer (Starts at 7N)
    int ptr_inv      = DOMAIN_SIZE * 7;  

    // Write Head (Starts after Inverses at 8N)
    int ptr_write_head = DOMAIN_SIZE * 8;

    // =========================================================================
    // 1. LAYER 0 (BASE)
    // =========================================================================
    ntt(mem_ddr, ptr_twid, ptr_inter, ptr_eval_src, twiddles_N1, twiddles_N2, coef);
    
    L0_LEAF: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_src + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_src + ((DOMAIN_SIZE + i) << 1); 
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }
    
    L0_BRANCH: for(int i = DOMAIN_SIZE - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_src + (i << 2);
        int right = ptr_tree_src + (i << 2) + 2;
        int self  = ptr_tree_src + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   mem_ddr[self+1] = p.range(255,128);
        if (i==1) { root_i[0] = p; roots.write(p); }
    }

    // =========================================================================
    // 2. ROUND 1 (N -> N/2)
    // =========================================================================
    
    // --- MANUAL POINTER UPDATE ---
    int ptr_eval_dest = ptr_write_head;
    int ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 1);
    
    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[0].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R1: for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 1) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));
        
        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L1_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 1) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L1_BRANCH: for(int i = (DOMAIN_SIZE >> 1) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   mem_ddr[self+1] = p.range(255,128);
        if (i==1) { root_i[1] = p; roots.write(p); }
    }

    // =========================================================================
    // 3. ROUND 2 (N/2 -> N/4)
    // =========================================================================

    // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 1);
    
    // Write Head += (Evals Size) + (Tree Size)
    // Tree Size = 2 * (2 * leaves) = 4 * (N/2) = 2N
    ptr_write_head += (DOMAIN_SIZE >> 1) + (DOMAIN_SIZE << 1);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 2); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[1].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R2: for(int i = 0; i < (DOMAIN_SIZE >> 2); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 2) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L2_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 2); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 2) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L2_BRANCH: for(int i = (DOMAIN_SIZE >> 2) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   mem_ddr[self+1] = p.range(255,128);
        if (i==1) { root_i[2] = p; roots.write(p); }
    }

    
    //ROUND 3
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 2);
    
    // Write Head += (Evals Size) + (Tree Size)
    // Tree Size = 2 * (2 * leaves) = 4 * (N/2) = 2N
    ptr_write_head += (DOMAIN_SIZE >> 2) + DOMAIN_SIZE;

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 3); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[2].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R3: for(int i = 0; i < (DOMAIN_SIZE >> 3); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 3) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L3_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 3); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 3) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L3_BRANCH: for(int i = (DOMAIN_SIZE >> 3) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[3] = p; 
            roots.write(p); 
        }
    }


    //ROUND 4
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 3);
    ptr_write_head += (DOMAIN_SIZE >> 3) + (DOMAIN_SIZE>>1);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 4); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[3].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R4: for(int i = 0; i < (DOMAIN_SIZE >> 4); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 4) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L4_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 4); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 4) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L4_BRANCH: for(int i = (DOMAIN_SIZE >> 4) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[4] = p; 
            roots.write(p); 
        }
    }

    //ROUND 5
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 4);
    ptr_write_head += (DOMAIN_SIZE >> 4) + (DOMAIN_SIZE>>2);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 5); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[4].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R5: for(int i = 0; i < (DOMAIN_SIZE >> 5); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 5) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L5_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 5); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 5) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L5_BRANCH: for(int i = (DOMAIN_SIZE >> 5) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[5] = p; 
            roots.write(p); 
        }
    }


    //ROUND 6
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 5);
    ptr_write_head += (DOMAIN_SIZE >> 5) + (DOMAIN_SIZE>>3);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 6); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[5].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R6: for(int i = 0; i < (DOMAIN_SIZE >> 6); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 6) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L6_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 6); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 6) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L6_BRANCH: for(int i = (DOMAIN_SIZE >> 6) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[6] = p; 
            roots.write(p); 
        }
    }

    //ROUND 7
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 6);
    ptr_write_head += (DOMAIN_SIZE >> 6) + (DOMAIN_SIZE>>4);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 7); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[6].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R7: for(int i = 0; i < (DOMAIN_SIZE >> 7); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 7) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L7_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 7); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 7) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L7_BRANCH: for(int i = (DOMAIN_SIZE >> 7) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[7] = p; 
            roots.write(p); 
        }
    }

    //ROUND 8
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 7);
    ptr_write_head += (DOMAIN_SIZE >> 7) + (DOMAIN_SIZE>>5);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 8); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[7].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R8: for(int i = 0; i < (DOMAIN_SIZE >> 8); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 8) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L8_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 8); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 8) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L8_BRANCH: for(int i = (DOMAIN_SIZE >> 8) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[8] = p; 
            roots.write(p); 
        }
    }

    //ROUND 9
        // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    ptr_inv += (DOMAIN_SIZE >> 8);
    ptr_write_head += (DOMAIN_SIZE >> 8) + (DOMAIN_SIZE>>6);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 9); // Corrected shift

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[8].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R9: for(int i = 0; i < (DOMAIN_SIZE >> 9); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 9) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L9_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 9); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 9) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L9_BRANCH: for(int i = (DOMAIN_SIZE >> 9) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   
        l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  
        r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   
        mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[9] = p; 
            roots.write(p); 
        }
    }

    // =========================================================================
    // 11. ROUND 10 (N/512 -> N/1024)
    // =========================================================================

    // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    
    // Inverses: Consumed N/512 in R9
    ptr_inv += (DOMAIN_SIZE >> 9);
    
    // Write Head: Prev Evals (N/512) + Prev Tree (N/128)
    // Formula: (DOMAIN_SIZE >> 9) + (DOMAIN_SIZE >> 7)
    ptr_write_head += (DOMAIN_SIZE >> 9) + (DOMAIN_SIZE >> 7);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 10); // N/1024

    // Transcript: Commit to Round 9 Root
    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[9].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R10: for(int i = 0; i < (DOMAIN_SIZE >> 10); i++){
        #pragma HLS PIPELINE OFF
        
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        
        // Offset is N/1024
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 10) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L10_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 10); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 10) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L10_BRANCH: for(int i = (DOMAIN_SIZE >> 10) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[10] = p; 
            roots.write(p); 
        }
    }

    // =========================================================================
    // 11. ROUND 11
    // =========================================================================

    // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    
    // Inverses: Consumed N/512 in R9
    ptr_inv += (DOMAIN_SIZE >> 10);
    
    // Write Head: Prev Evals (N/512) + Prev Tree (N/128)
    // Formula: (DOMAIN_SIZE >> 9) + (DOMAIN_SIZE >> 7)
    ptr_write_head += (DOMAIN_SIZE >> 10) + (DOMAIN_SIZE >> 8);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 11); // N/1024

    // Transcript: Commit to Round 9 Root
    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[10].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R11: for(int i = 0; i < (DOMAIN_SIZE >> 11); i++){
        #pragma HLS PIPELINE OFF
        
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        
        // Offset is N/1024
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 11) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }

    L11_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 11); i++){
        #pragma HLS PIPELINE OFF
        ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        
        int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 11) + i) << 1);
        mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    }

    L11_BRANCH: for(int i = (DOMAIN_SIZE >> 11) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        int left  = ptr_tree_dest + (i << 2);
        int right = ptr_tree_dest + (i << 2) + 2;
        int self  = ptr_tree_dest + (i << 1);

        ap_uint<256> l, r, p;
        l.range(127,0) = mem_ddr[left];   l.range(255,128) = mem_ddr[left+1];
        r.range(127,0) = mem_ddr[right];  r.range(255,128) = mem_ddr[right+1];
        h_512b(l, r, p);
        
        mem_ddr[self] = p.range(127,0);   mem_ddr[self+1] = p.range(255,128);
        if (i==1) { 
            root_i[11] = p; 
            roots.write(p); 
        }
    }

    // =========================================================================
    // 13. ROUND 12 (N/2048 -> N/4096)
    // =========================================================================

    // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    
    // Inverses: Consumed N/2048 in R11
    ptr_inv += (DOMAIN_SIZE >> 11);
    
    // Write Head: Prev Evals (N/2048) + Prev Tree (N/512)
    // Formula: (DOMAIN_SIZE >> 11) + (DOMAIN_SIZE >> 9)
    ptr_write_head += (DOMAIN_SIZE >> 11) + (DOMAIN_SIZE >> 9);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + (DOMAIN_SIZE >> 12); // N/4096

    // Transcript: Commit to Round 11 Root
    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    // FOLD_R12: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
    //     #pragma HLS PIPELINE OFF
        
    //     ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        
    //     // Offset is N/4096
    //     ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 12) + i];
    //     ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
    //     ap_uint<128> sum  = fp128_add(fx, fneg);
    //     ap_uint<128> diff = fp128_sub(fx, fneg);
    //     ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

    //     mem_ddr[ptr_eval_dest + i] = res;      
    // }

    // L12_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
    //     #pragma HLS PIPELINE OFF
    //     ap_uint<128> val = mem_ddr[ptr_eval_dest + i];
    //     ap_uint<256> leaf;
    //     h_128b(val, leaf);
        
    //     int idx = ptr_tree_dest + (((DOMAIN_SIZE >> 12) + i) << 1);
    //     mem_ddr[idx] = leaf.range(127, 0); mem_ddr[idx+1] = leaf.range(255, 128);
    // }

    // L12_BRANCH: for(int i = (DOMAIN_SIZE >> 12) - 1; i > 0; i--){
    //     #pragma HLS PIPELINE OFF
    //     int left  = ptr_tree_dest + (i << 2);
    //     int right = ptr_tree_dest + (i << 2) + 2;
    //     int self  = ptr_tree_dest + (i << 1);

    //     ap_uint<256> l, r, p;
    //     l.range(127,0) = mem_ddr[left];   l.range(255,128) = mem_ddr[left+1];
    //     r.range(127,0) = mem_ddr[right];  r.range(255,128) = mem_ddr[right+1];
    //     h_512b(l, r, p);
        
    //     mem_ddr[self] = p.range(127,0);   mem_ddr[self+1] = p.range(255,128);
    //     if (i==1) { 
    //         root_i[12] = p; 
    //         roots.write(p); 
    //     }
    // }

    // =========================================================================
    // 14. ROUND 12 (FINAL ROUND: N/4096 -> N/8192)
    // =========================================================================
    
    // --- MANUAL POINTER UPDATE ---
    ptr_eval_src = ptr_eval_dest;
    
    // Inverses: Consumed N/4096 in R12
    ptr_inv += (DOMAIN_SIZE >> 12);
    
    // Write Head: Prev Evals (N/4096) + Prev Tree (N/1024)
    // Formula: (DOMAIN_SIZE >> 12) + (DOMAIN_SIZE >> 10)
    ptr_write_head += (DOMAIN_SIZE >> 12) + (DOMAIN_SIZE >> 10);

    ptr_eval_dest = ptr_write_head;
    // No Tree for the final remainder round usually, but we calculate dest just in case
    
    // Transcript: Commit to Round 12 Root
    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R13: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
        #pragma HLS PIPELINE OFF
        
        ap_uint<128> fx   = mem_ddr[ptr_eval_src + i];
        
        // Offset is N/8192 (DOMAIN_SIZE >> 13)
        ap_uint<128> fneg = mem_ddr[ptr_eval_src + (DOMAIN_SIZE >> 13) + i];
        ap_uint<128> inv  = mem_ddr[ptr_inv + i]; 
        
        ap_uint<128> sum  = fp128_add(fx, fneg);
        ap_uint<128> diff = fp128_sub(fx, fneg);
        ap_uint<128> res  = fp128_add(fp128_mul(sum, INV_TWO), fp128_mul(alpha, fp128_mul(fp128_mul(diff, INV_TWO), inv)));

        mem_ddr[ptr_eval_dest + i] = res;      
    }
    
    // =========================================================================
    // 15. OUTPUT & CHALLENGE GENERATION
    // =========================================================================
    
    // 1. Output Remainder to Stream
    // The remainder is the result of FOLD_R13, located at ptr_eval_dest.
    // Size is (DOMAIN_SIZE >> 13).
    OUTPUT_FINAL: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
        #pragma HLS PIPELINE II=1
        // FIX: Use mem_ddr and the calculated pointer
        ap_uint<128> data = mem_ddr[ptr_eval_dest + i];
        remainder_strm.write(data); 
    }

    // 2. Final Transcript Aggregation (for Query Challenge)
    // We re-hash all roots to ensure the challenge depends on the entire commit history.
    int msgLen = 0;
    
    FINAL_TRANSCRIPT: for(int i = 0; i < NUM_ROUNDS; i++){
        for(int j = 0; j < 4; j++){
            #pragma HLS PIPELINE II=1
            transcript.write(root_i[i].range(64*(j+1)-1, 64*j));
        }
        // Update message length logic if your get_chal requires it
        msgLen += 256/8; 
    }
    
    get_chal(transcript, msgLen, chal);
    
    query_challenge = chal;
    
}

// =========================================================
// FRI QUERY PHASE (Single DDR Channel Optimized)
// =========================================================
void fri_query(
    ap_uint<256> &query_challenge,
    ap_uint<128> *mem_ddr, // Single pointer input
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths
){
    // =====================================================
    // 1. RECONSTRUCT MEMORY MAP (OFFSETS)
    // =====================================================
    // We pre-calculate the base pointers for Evals and Trees for all rounds.
    // L0 is special (fixed offsets). R1..R13 are appended sequentially.
    
    int eval_offsets[NUM_ROUNDS];
    int tree_offsets[NUM_ROUNDS];
    #pragma HLS ARRAY_PARTITION variable=eval_offsets complete
    #pragma HLS ARRAY_PARTITION variable=tree_offsets complete

    // --- Layer 0 (Fixed) ---
    eval_offsets[0] = DOMAIN_SIZE * 2; // 2N
    tree_offsets[0] = DOMAIN_SIZE * 3; // 3N

    // --- Rounds 1 to 12 (Appended starting at 8N) ---
    int current_ptr = DOMAIN_SIZE * 8; // Start of R1
    int current_size = DOMAIN_SIZE >> 1; // Size of R1 Evals (N/2)

    CALC_OFFSETS: for(int r = 1; r < NUM_ROUNDS; r++){
        #pragma HLS PIPELINE II=1
        
        // Evals start at current pointer
        eval_offsets[r] = current_ptr;
        
        // Tree starts after Evals
        tree_offsets[r] = current_ptr + current_size;
        
        // Update pointer for NEXT round:
        // We skip (Evals) + (Tree)
        // Tree Size = 4 * Evals Size (in 128-bit slots) = 4 * current_size
        // BUT wait! "Tree Size" in our manual update logic was confusing.
        // Let's stick to the manual update logic from commit:
        // ptr_write_head += (current_size) + (current_size * 4);
        // NO, the tree in memory uses 2 * Nodes. Nodes = 2 * Leaves.
        // Total Tree Slots = 4 * Leaves.
        // Correct Update: ptr += 5 * current_size.
        
        current_ptr += current_size + (current_size << 2);
        
        // Next round size is half
        current_size = current_size >> 1;
    }

    // =====================================================
    // 2. DERIVE POSITIONS
    // =====================================================
    int positions[NUM_QUERIES];
    #pragma HLS ARRAY_PARTITION variable=positions complete

    DERIVE_POS: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS PIPELINE II=1
        int shift = (q * 16) % 256; 
        ap_uint<16> raw = query_challenge.range(shift + 15, shift);
        positions[q] = raw & (DOMAIN_SIZE - 1);
    }
    
    // =====================================================
    // 3. EXECUTE QUERIES
    // =====================================================
    QUERY_LOOP: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS LOOP_TRIPCOUNT max=NUM_QUERIES
        
        int pos = positions[q];
        int current_domain = DOMAIN_SIZE;

        // Iterate through all rounds (L0...R12)
        LAYER_LOOP: for(int r = 0; r < NUM_ROUNDS; r++){
            #pragma HLS PIPELINE OFF
            
            // A. Domain Logic
            int half = current_domain >> 1;
            int pos_lo = pos % half; 
            int pos_hi = pos_lo + half; 
            
            // B. Read Evaluation Pair
            int base_eval = eval_offsets[r];
            ap_uint<128> f_x     = mem_ddr[base_eval + pos_lo];
            ap_uint<128> f_neg_x = mem_ddr[base_eval + pos_hi];
            
            proof_evals.write(f_x);
            proof_evals.write(f_neg_x);
            
            // C. Merkle Path
            // Root index is 1. Leaves start at index (current_domain/2).
            // We need to trace from leaf 'current_idx' up to 1.
            
            int tree_base = tree_offsets[r];
            int current_idx = (current_domain >> 1) + pos_lo; 
            
            // Fixed loop bound for HLS (Log2(N) max = 13 for 8192)
            MERKLE_PATH: for(int d = 0; d < 14; d++){
                if(current_idx <= 1) break; 
                int sibling_idx = current_idx ^ 1;
                int phys_addr = tree_base + (sibling_idx << 1);
                ap_uint<128> lo = mem_ddr[phys_addr];
                ap_uint<128> hi = mem_ddr[phys_addr + 1];
                ap_uint<256> sibling;
                sibling.range(127, 0)   = lo;
                sibling.range(255, 128) = hi;
                proof_paths.write(sibling);
                current_idx >>= 1;
            }
            
            // Update Position for Next Round (Fold)
            pos = pos_lo;
            current_domain >>= 1;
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
    ap_uint<128> *mem_ddr
){
    // Map Single AXI Master
    #pragma HLS INTERFACE m_axi port=mem_ddr offset=slave bundle=gmem latency=100
    
    // Map Streams
    #pragma HLS INTERFACE axis port=coef
    #pragma HLS INTERFACE axis port=roots
    #pragma HLS INTERFACE axis port=remainder
    #pragma HLS INTERFACE axis port=proof_evals
    #pragma HLS INTERFACE axis port=proof_paths
    
    // Control
    #pragma HLS INTERFACE s_axilite port=return bundle=control
    #pragma HLS INTERFACE s_axilite port=mem_ddr bundle=control

    ap_uint<256> query_challenge;

    // 1. Commit Phase
    fri_commit(
        coef, 
        roots, 
        remainder, 
        mem_ddr, 
        query_challenge // Pass reference to capture final challenge
    );
    
    // 2. Query Phase
    fri_query(
        query_challenge, 
        mem_ddr, 
        proof_evals, 
        proof_paths
    );
}