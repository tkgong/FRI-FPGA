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

// =========================================================
// Helpers: read/write 256-bit from 128-bit DDR
// 'p' is the PHYSICAL index (128-bit slot). Element at p occupies p and p+1.
// data_t is ap_uint<256>, same type used for both evals and nodes.
// =========================================================
static data_t load_256b(ap_uint<128>* mem, int p) {
#pragma HLS INLINE
    data_t v;
    v.range(127,   0) = mem[p];
    v.range(255, 128) = mem[p + 1];
    return v;
}

static void store_256b(ap_uint<128>* mem, int p, const data_t& v) {
#pragma HLS INLINE
    mem[p]     = v.range(127, 0);
    mem[p + 1] = v.range(255, 128);
}

// =========================================================
// All offsets are PHYSICAL (128-bit slot addresses).
// A logical element i lives at physical address 2*i.
// A domain of N logical elements spans 2*N physical slots.
// A Merkle tree heap for N leaves has 2*N logical nodes = 4*N physical slots.
// =========================================================

void fri_commit(
    hls::stream<data_t> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<data_t> &remainder_strm,
    ap_uint<128> *evals_ddr,
    ap_uint<128> *twiddles_ddr,
    ap_uint<128> *intermediate_ddr, 
    ap_uint<128> *nodes_ddr,
    ap_uint<128> *inv_offsets_ddr,
    ap_uint<256> &query_challenge
){
    #pragma HLS ALLOCATION function instances=h_256b limit=1
    #pragma HLS ALLOCATION function instances=h_512b limit=1
    //#pragma HLS ALLOCATION operation instances=mul limit=3

    const data_t INV_TWO = data_t("170141183460469231731687278976872480769");
    static data_t twiddles_N1[N1/2];
    static data_t twiddles_N2[N2/2];
    #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram

    ap_uint<256> root_i[NUM_ROUNDS]; 
    data_t msgLen;
    ap_uint<256> chal;
    data_t alpha;
    hls::stream<ap_uint<64>> transcript;

    // ALL offsets are PHYSICAL (128-bit slot indices)
    int offset_ptr = 0;
    int node_offset = 0;
    int evals_offset = 0;

    // =========================================================================
    // NTT (Layer 0)
    // =========================================================================
    ntt(
        twiddles_ddr,
        twiddles_N1,
        twiddles_N2,
        coef,
        intermediate_ddr,
        evals_ddr,
        0
    );

    // =========================================================================
    // Layer 0: Leaf Hash
    // =========================================================================
    LAYER0_LEAF_HASH_LOOP: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, 2*i);
        ap_uint<256> leaf_node;
        h_256b(val, leaf_node);
        store_256b(nodes_ddr, 2*(DOMAIN_SIZE + i), leaf_node);
    }
    
    // Layer 0: Branch Hash
    BRANCH_LOOP: for(int i = DOMAIN_SIZE - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, 2*i, parent);
        if (i == 1){
            root_i[0] = parent; 
        }    
    }
    ap_uint<256> current_root = load_256b(nodes_ddr, 2);
    root_i[0] = current_root; 
    roots.write(current_root);

    // ======================================================
    // ROUND 1
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[0].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0); 

    node_offset  += 4*DOMAIN_SIZE;   // Skip L0 tree (2*N logical nodes × 2 slots)
    evals_offset += 2*DOMAIN_SIZE;   // Skip L0 evals (N logical × 2 slots)
    offset_ptr = 0;
    int half = DOMAIN_SIZE >> 1;

    FOLD_R1: for(int i = 0; i < (DOMAIN_SIZE>>1); i++){
        #pragma HLS PIPELINE 
        data_t f_x     = load_256b(evals_ddr, 2*i);
        data_t f_neg_x = load_256b(evals_ddr, 2*(i + half));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b); 
        data_t folded  = fp254_add(a, alpha_b); 
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R1: for(int i = 0; i < (DOMAIN_SIZE>>1); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }
    
    BRANCH_HASH_R1: for(int i = (DOMAIN_SIZE>>1) - 1; i > 0; i--){
        #pragma HLS PIPELINE 
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[1] = load_256b(nodes_ddr, node_offset + 2);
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
    
    int r1_evals_start = evals_offset;
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = half >> 1;
    
    FOLD_R2: for(int i = 0; i < (DOMAIN_SIZE>>2); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r1_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r1_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R2: for(int i = 0; i < (DOMAIN_SIZE>>2); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }
    
    BRANCH_HASH_R2: for(int i = (DOMAIN_SIZE>>2) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }

    root_i[2] = load_256b(nodes_ddr, node_offset + 2);
    roots.write(root_i[2]);
    
    // ======================================================
    // ROUND 3
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[2].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r2_evals_start = evals_offset;
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 3;

    FOLD_R3: for(int i = 0; i < (DOMAIN_SIZE>>3); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r2_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r2_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R3: for(int i = 0; i < (DOMAIN_SIZE>>3); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R3: for(int i = (DOMAIN_SIZE>>3)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[3] = load_256b(nodes_ddr, node_offset + 2);
    roots.write(root_i[3]);
    
    // ======================================================
    // ROUND 4
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[3].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r3_evals_start = evals_offset;
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 4;

    FOLD_R4: for(int i = 0; i < (DOMAIN_SIZE>>4); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r3_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r3_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R4: for(int i = 0; i < (DOMAIN_SIZE>>4); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R4: for(int i = (DOMAIN_SIZE>>4)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[4] = load_256b(nodes_ddr, node_offset + 2);
    roots.write(root_i[4]);
    
    // ======================================================
    // ROUND 5
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[4].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r4_evals_start = evals_offset;
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 5;

    FOLD_R5: for(int i = 0; i < (DOMAIN_SIZE>>5); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r4_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r4_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R5: for(int i = 0; i < (DOMAIN_SIZE>>5); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R5: for(int i = (DOMAIN_SIZE>>5)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[5] = load_256b(nodes_ddr, node_offset + 2);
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
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 6;

    FOLD_R6: for(int i = 0; i < (DOMAIN_SIZE>>6); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r5_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r5_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R6: for(int i = 0; i < (DOMAIN_SIZE>>6); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R6: for(int i = (DOMAIN_SIZE>>6)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[6] = load_256b(nodes_ddr, node_offset + 2);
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
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 7;

    FOLD_R7: for(int i = 0; i < (DOMAIN_SIZE>>7); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r6_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r6_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R7: for(int i = 0; i < (DOMAIN_SIZE>>7); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R7: for(int i = (DOMAIN_SIZE>>7)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[7] = load_256b(nodes_ddr, node_offset + 2);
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
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 8;

    FOLD_R8: for(int i = 0; i < (DOMAIN_SIZE>>8); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r7_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r7_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R8: for(int i = 0; i < (DOMAIN_SIZE>>8); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R8: for(int i = (DOMAIN_SIZE>>8)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[8] = load_256b(nodes_ddr, node_offset + 2);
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
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 9;

    FOLD_R9: for(int i = 0; i < (DOMAIN_SIZE>>9); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r8_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r8_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R9: for(int i = 0; i < (DOMAIN_SIZE>>9); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R9: for(int i = (DOMAIN_SIZE>>9)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[9] = load_256b(nodes_ddr, node_offset + 2);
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
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 10;

    FOLD_R10: for(int i = 0; i < (DOMAIN_SIZE>>10); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r9_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r9_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R10: for(int i = 0; i < (DOMAIN_SIZE>>10); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R10: for(int i = (DOMAIN_SIZE>>10)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[10] = load_256b(nodes_ddr, node_offset + 2);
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
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 11;

    FOLD_R11: for(int i = 0; i < (DOMAIN_SIZE>>11); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r10_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r10_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    LEAF_HASH_R11: for(int i = 0; i < (DOMAIN_SIZE>>11); i++){
        #pragma HLS PIPELINE
        data_t val = load_256b(evals_ddr, evals_offset + 2*i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    }

    BRANCH_HASH_R11: for(int i = (DOMAIN_SIZE>>11)-1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
        ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
        ap_uint<256> parent;
        h_512b(left, right, parent);
        store_256b(nodes_ddr, node_offset + 2*i, parent);
    }
    
    root_i[11] = load_256b(nodes_ddr, node_offset + 2);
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
    // offset_ptr   += 2*half;
    // node_offset  += 4*half;
    // evals_offset += 2*half;
    // half = DOMAIN_SIZE >> 12;

    // FOLD_R12: for(int i = 0; i < (DOMAIN_SIZE>>12); i++){
    //     #pragma HLS PIPELINE
    //     data_t f_x     = load_256b(evals_ddr, r11_evals_start + 2*i);
    //     data_t f_neg_x = load_256b(evals_ddr, r11_evals_start + 2*(half + i));
    //     data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
    //     data_t sum     = fp254_add(f_x, f_neg_x);
    //     data_t diff    = fp254_sub(f_x, f_neg_x);
    //     data_t a       = fp254_mul(sum, INV_TWO);
    //     data_t b_raw   = fp254_mul(diff, INV_TWO);
    //     data_t b       = fp254_mul(b_raw, inv);
    //     data_t alpha_b = fp254_mul(alpha, b);
    //     data_t folded  = fp254_add(a, alpha_b);
    //     store_256b(evals_ddr, evals_offset + 2*i, folded);
    // }

    // LEAF_HASH_R12: for(int i = 0; i < (DOMAIN_SIZE>>12); i++){
    //     #pragma HLS PIPELINE
    //     data_t val = load_256b(evals_ddr, evals_offset + 2*i);
    //     ap_uint<256> leaf;
    //     h_256b(val, leaf);
    //     store_256b(nodes_ddr, node_offset + 2*(half + i), leaf);
    // }

    // BRANCH_HASH_R12: for(int i = (DOMAIN_SIZE>>12)-1; i > 0; i--){
    //     #pragma HLS PIPELINE
    //     ap_uint<256> left  = load_256b(nodes_ddr, node_offset + 2*(2*i));
    //     ap_uint<256> right = load_256b(nodes_ddr, node_offset + 2*(2*i + 1));
    //     ap_uint<256> parent;
    //     h_512b(left, right, parent);
    //     store_256b(nodes_ddr, node_offset + 2*i, parent);
    // }
    
    // root_i[12] = load_256b(nodes_ddr, node_offset + 2);
    // roots.write(root_i[12]);
    
    // ======================================================
    // ROUND 12 - FINAL ROUND
    // ======================================================
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal); 
    alpha = chal.range(127,0); 

    int r12_evals_start = evals_offset;
    offset_ptr   += 2*half;
    node_offset  += 4*half;
    evals_offset += 2*half;
    half = DOMAIN_SIZE >> 13;
    int remainder_size = DOMAIN_SIZE >> 12;

    FOLD_R13: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
        #pragma HLS PIPELINE
        data_t f_x     = load_256b(evals_ddr, r12_evals_start + 2*i);
        data_t f_neg_x = load_256b(evals_ddr, r12_evals_start + 2*(half + i));
        data_t inv     = load_256b(inv_offsets_ddr, offset_ptr + 2*i);
        data_t sum     = fp254_add(f_x, f_neg_x);
        data_t diff    = fp254_sub(f_x, f_neg_x);
        data_t a       = fp254_mul(sum, INV_TWO);
        data_t b_raw   = fp254_mul(diff, INV_TWO);
        data_t b       = fp254_mul(b_raw, inv);
        data_t alpha_b = fp254_mul(alpha, b);
        data_t folded  = fp254_add(a, alpha_b);
        store_256b(evals_ddr, evals_offset + 2*i, folded);
    }

    OUTPUT_FINAL: for(int i = 0; i < remainder_size; i++){
        #pragma HLS PIPELINE II=1
        remainder_strm.write(load_256b(evals_ddr, evals_offset + 2*i));
    }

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
// FRI QUERY PHASE — all ap_uint<128>* DDR
// =========================================================
void fri_query(
    ap_uint<256> &query_challenge,
    ap_uint<128> *evals_ddr,
    ap_uint<128> *nodes_ddr,
    hls::stream<data_t> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths
){
    // All offsets are PHYSICAL (128-bit slot indices)
    int tree_offsets[NUM_ROUNDS + 1];
    int eval_offsets[NUM_ROUNDS + 1];
    #pragma HLS ARRAY_PARTITION variable=tree_offsets complete
    #pragma HLS ARRAY_PARTITION variable=eval_offsets complete
    
    int t_off = 0;
    int e_off = 0;
    
    tree_offsets[0] = 0;
    eval_offsets[0] = 0;

    int current_domain = DOMAIN_SIZE;
    
    COMPUTE_OFFSETS: for(int r = 0; r < NUM_ROUNDS; r++){
        #pragma HLS PIPELINE II=1
        t_off += 4 * current_domain;   // 2*N heap nodes × 2 slots each
        e_off += 2 * current_domain;   // N evals × 2 slots each
        tree_offsets[r+1] = t_off;
        eval_offsets[r+1] = e_off;
        current_domain = current_domain >> 1;
    }
    
    int positions[NUM_QUERIES];
    #pragma HLS ARRAY_PARTITION variable=positions complete

    DERIVE_POS: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS PIPELINE II=1
        int shift = (q * 16) % 256; 
        ap_uint<16> raw = query_challenge.range(shift + 15, shift);
        positions[q] = raw & (DOMAIN_SIZE - 1);
    }
    
    QUERY_LOOP: for(int q = 0; q < NUM_QUERIES; q++){
        #pragma HLS LOOP_TRIPCOUNT max=NUM_QUERIES
        
        int pos = positions[q];
        
        LAYER_LOOP: for(int r = 0; r < NUM_ROUNDS; r++){
            #pragma HLS LOOP_TRIPCOUNT max=NUM_ROUNDS
            
            int current_N = DOMAIN_SIZE >> r;
            int half_q = current_N >> 1;
            
            int pos_lo = pos % half_q; 
            int pos_hi = pos_lo + half_q;
            
            // Eval pair — physical = base + 2*logical
            int base_eval = eval_offsets[r];
            data_t f_x     = load_256b(evals_ddr, base_eval + 2*pos_lo);
            data_t f_neg_x = load_256b(evals_ddr, base_eval + 2*pos_hi);
            
            proof_evals.write(f_x);
            proof_evals.write(f_neg_x);
            
            // Merkle path
            int current_idx = pos_lo; 
            int local_tree_offset = tree_offsets[r];
            int tree_level_size = current_N;
            
            int depth = 0;
            for(int d=0; d<20; d++) { if((1<<d) == current_N) depth = d; } 
            
            MERKLE_PATH: for(int d = 0; d < 20; d++){
                #pragma HLS PIPELINE II=1
                if(d >= depth) break;
                
                int sibling_idx = current_idx ^ 1;
                // Physical = base + 2*(level_start + sibling)
                ap_uint<256> sibling = load_256b(nodes_ddr, 
                    local_tree_offset + 2*(tree_level_size + sibling_idx));
                proof_paths.write(sibling);
                
                current_idx = current_idx >> 1;
                tree_level_size = tree_level_size >> 1;
            }
            
            pos = pos_lo;
        }
    }
}

// =========================================================
// TOP LEVEL
// =========================================================
void fri_top(
    hls::stream<data_t> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<data_t> &remainder,
    hls::stream<data_t> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    ap_uint<128> *evals_ddr,
    ap_uint<128> *intermediate_ddr,
    ap_uint<128> *nodes_ddr,
    ap_uint<128> *twiddles_ddr,
    ap_uint<128> *inv_offsets_ddr
){
    // All DDR ports 128-bit. Depths in 128-bit slots (2× logical count).
    #pragma HLS INTERFACE m_axi port=evals_ddr        offset=slave bundle=gmem0 latency=64 depth=4194304
    #pragma HLS INTERFACE m_axi port=nodes_ddr        offset=slave bundle=gmem1 latency=64 depth=8388608
    #pragma HLS INTERFACE m_axi port=intermediate_ddr offset=slave bundle=gmem2 latency=64
    #pragma HLS INTERFACE m_axi port=twiddles_ddr     offset=slave bundle=gmem3 latency=64
    #pragma HLS INTERFACE m_axi port=inv_offsets_ddr  offset=slave bundle=gmem3 latency=64

    #pragma HLS INTERFACE axis port=coef
    #pragma HLS INTERFACE axis port=roots
    #pragma HLS INTERFACE axis port=remainder
    #pragma HLS INTERFACE axis port=proof_evals
    #pragma HLS INTERFACE axis port=proof_paths
    
    #pragma HLS INTERFACE s_axilite port=return bundle=control
    #pragma HLS INTERFACE s_axilite port=evals_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=nodes_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=intermediate_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=twiddles_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=inv_offsets_ddr bundle=control
    
    ap_uint<256> query_challenge;

    fri_commit(
        coef, roots, remainder, 
        evals_ddr, twiddles_ddr, intermediate_ddr, 
        nodes_ddr, inv_offsets_ddr, 
        query_challenge
    );
    
    fri_query(
        query_challenge, 
        evals_ddr, nodes_ddr, 
        proof_evals, proof_paths
    );
}