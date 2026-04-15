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

// =========================================================================
// 128-bit DDR helpers for 256-bit data_t / ap_uint<256>
// base = word offset (units of ap_uint<128>)
// elem_idx = which 256-bit element
// Element i lives at mem_ddr[base + 2*i], mem_ddr[base + 2*i + 1]
// =========================================================================
static data_t load_ddr(ap_uint<128>* mem_ddr, int base, int elem_idx) {
#pragma HLS INLINE OFF
    data_t v;
    v.range(127,   0) = mem_ddr[base + 2 * elem_idx];
    v.range(255, 128) = mem_ddr[base + 2 * elem_idx + 1];
    return v;
}

static void store_ddr(ap_uint<128>* mem_ddr, int base, int elem_idx, const data_t& v) {
#pragma HLS INLINE OFF
    mem_ddr[base + 2 * elem_idx]     = v.range(127, 0);
    mem_ddr[base + 2 * elem_idx + 1] = v.range(255, 128);
}

static ap_uint<256> load_256(ap_uint<128>* mem_ddr, int word_addr) {
#pragma HLS INLINE OFF 
    ap_uint<256> v;
    v.range(127,   0) = mem_ddr[word_addr];
    v.range(255, 128) = mem_ddr[word_addr + 1];
    return v;
}

static void store_256(ap_uint<128>* mem_ddr, int word_addr, const ap_uint<256>& v) {
#pragma HLS INLINE OFF 
    mem_ddr[word_addr]     = v.range(127, 0);
    mem_ddr[word_addr + 1] = v.range(255, 128);
}

void fri_commit(
    hls::stream<data_t> &coef,
    hls::stream<data_t> &roots,
    hls::stream<data_t> &remainder_strm,
    ap_uint<128> *mem_ddr,
    ap_uint<256> &query_challenge
){
    #pragma HLS ALLOCATION function instances=h_256b limit=1
    #pragma HLS ALLOCATION function instances=h_512b limit=1
    //#pragma HLS ALLOCATION operation instances=mul limit=1
    #pragma HLS ALLOCATION function instances=fp254_mul limit=1
#pragma HLS ALLOCATION function instances=fp254_add limit=1
#pragma HLS ALLOCATION function instances=fp254_sub limit=1
    const data_t INV_TWO = data_t("170141183460469231731687278976872480769");

    static data_t twiddles_N1[N1/2];
    static data_t twiddles_N2[N2/2];
    #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram

    ap_uint<256> root_i[NUM_ROUNDS];
    ap_uint<256> chal;
    data_t alpha;
    hls::stream<ap_uint<64>> transcript;

    // =========================================================================
    // MEMORY MAP (all offsets in ap_uint<128> WORDS)
    // Each 256-bit element = 2 words. N elements = 2N words.
    // Merkle tree with N leaves: 2N nodes, each 2 words = 4N words.
    //
    // Region              | Word Offset
    // --------------------|--------------------
    // Twiddles (NTT)      | 0
    // Intermediate (NTT)  | 2*DOMAIN_SIZE
    // L0 Evals            | 4*DOMAIN_SIZE
    // L0 Tree             | 6*DOMAIN_SIZE       (4*DOMAIN_SIZE words)
    // Inverses            | 10*DOMAIN_SIZE       
    // Write Head          | 12*DOMAIN_SIZE       (grows ->)
    // =========================================================================

    // Fixed offsets for Layer 0
    int ptr_twid       = 0;
    int ptr_inter      = 2 * DOMAIN_SIZE;

    // Dynamic pointers
    int ptr_eval_src   = 4 * DOMAIN_SIZE;   // L0 Evals
    int ptr_tree_src   = 6 * DOMAIN_SIZE;   // L0 Tree

    // Inverse pointer
    int ptr_inv        = 10 * DOMAIN_SIZE;

    // Write head (starts after fixed regions)
    int ptr_write_head = 12 * DOMAIN_SIZE;

    // =========================================================================
    // 1. LAYER 0 (BASE)
    // =========================================================================
    ntt(mem_ddr, ptr_twid, ptr_inter, ptr_eval_src, twiddles_N1, twiddles_N2, coef);

    L0_LEAF: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_src, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = DOMAIN_SIZE + i;
        store_256(mem_ddr, ptr_tree_src + (node_idx << 1), leaf);
    }

    L0_BRANCH: for(int i = DOMAIN_SIZE - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_src + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_src + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_src + (i << 1), p);
        if (i==1) { root_i[0] = p; roots.write(p); }
    }

    // =========================================================================
    // 2. ROUND 1 (N -> N/2)
    // =========================================================================

    int ptr_eval_dest = ptr_write_head;
    int ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 1); // evals = 2*(N/2) words

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[0].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (data_t)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R1: for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 1) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L1_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 1) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L1_BRANCH: for(int i = (DOMAIN_SIZE >> 1) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[1] = p; roots.write(p); }
    }

    // =========================================================================
    // 3. ROUND 2 (N/2 -> N/4)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 1);  // consumed N/2 elements = N words
    ptr_write_head += 2 * (DOMAIN_SIZE >> 1) + 4 * (DOMAIN_SIZE >> 1); // evals + tree

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 2);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[1].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R2: for(int i = 0; i < (DOMAIN_SIZE >> 2); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 2) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L2_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 2); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 2) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L2_BRANCH: for(int i = (DOMAIN_SIZE >> 2) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[2] = p; roots.write(p); }
    }

    // =========================================================================
    // 4. ROUND 3 (N/4 -> N/8)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 2);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 2) + 4 * (DOMAIN_SIZE >> 2);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 3);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[2].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R3: for(int i = 0; i < (DOMAIN_SIZE >> 3); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 3) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L3_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 3); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 3) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L3_BRANCH: for(int i = (DOMAIN_SIZE >> 3) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[3] = p; roots.write(p); }
    }

    // =========================================================================
    // 5. ROUND 4 (N/8 -> N/16)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 3);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 3) + 4 * (DOMAIN_SIZE >> 3);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 4);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[3].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R4: for(int i = 0; i < (DOMAIN_SIZE >> 4); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 4) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L4_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 4); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 4) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L4_BRANCH: for(int i = (DOMAIN_SIZE >> 4) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[4] = p; roots.write(p); }
    }

    // =========================================================================
    // 6. ROUND 5 (N/16 -> N/32)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 4);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 4) + 4 * (DOMAIN_SIZE >> 4);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 5);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[4].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R5: for(int i = 0; i < (DOMAIN_SIZE >> 5); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 5) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L5_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 5); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 5) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L5_BRANCH: for(int i = (DOMAIN_SIZE >> 5) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[5] = p; roots.write(p); }
    }

    // =========================================================================
    // 7. ROUND 6 (N/32 -> N/64)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 5);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 5) + 4 * (DOMAIN_SIZE >> 5);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 6);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[5].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R6: for(int i = 0; i < (DOMAIN_SIZE >> 6); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 6) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L6_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 6); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 6) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L6_BRANCH: for(int i = (DOMAIN_SIZE >> 6) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[6] = p; roots.write(p); }
    }

    // =========================================================================
    // 8. ROUND 7 (N/64 -> N/128)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 6);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 6) + 4 * (DOMAIN_SIZE >> 6);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 7);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[6].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R7: for(int i = 0; i < (DOMAIN_SIZE >> 7); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 7) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L7_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 7); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 7) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L7_BRANCH: for(int i = (DOMAIN_SIZE >> 7) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[7] = p; roots.write(p); }
    }

    // =========================================================================
    // 9. ROUND 8 (N/128 -> N/256)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 7);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 7) + 4 * (DOMAIN_SIZE >> 7);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 8);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[7].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R8: for(int i = 0; i < (DOMAIN_SIZE >> 8); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 8) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L8_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 8); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 8) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L8_BRANCH: for(int i = (DOMAIN_SIZE >> 8) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[8] = p; roots.write(p); }
    }

    // =========================================================================
    // 10. ROUND 9 (N/256 -> N/512)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 8);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 8) + 4 * (DOMAIN_SIZE >> 8);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 9);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[8].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R9: for(int i = 0; i < (DOMAIN_SIZE >> 9); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 9) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L9_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 9); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 9) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L9_BRANCH: for(int i = (DOMAIN_SIZE >> 9) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[9] = p; roots.write(p); }
    }

    // =========================================================================
    // 11. ROUND 10 (N/512 -> N/1024)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 9);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 9) + 4 * (DOMAIN_SIZE >> 9);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 10);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[9].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R10: for(int i = 0; i < (DOMAIN_SIZE >> 10); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 10) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L10_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 10); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 10) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L10_BRANCH: for(int i = (DOMAIN_SIZE >> 10) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[10] = p; roots.write(p); }
    }

    // =========================================================================
    // 12. ROUND 11 (N/1024 -> N/2048)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 10);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 10) + 4 * (DOMAIN_SIZE >> 10);

    ptr_eval_dest = ptr_write_head;
    ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 11);

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[10].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R11: for(int i = 0; i < (DOMAIN_SIZE >> 11); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 11) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    L11_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 11); i++){
        #pragma HLS PIPELINE OFF
        data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
        ap_uint<256> leaf;
        h_256b(val, leaf);
        int node_idx = (DOMAIN_SIZE >> 11) + i;
        store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    }

    L11_BRANCH: for(int i = (DOMAIN_SIZE >> 11) - 1; i > 0; i--){
        #pragma HLS PIPELINE OFF
        ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
        ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
        ap_uint<256> p;
        h_512b(l, r, p);
        store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
        if (i==1) { root_i[11] = p; roots.write(p); }
    }

    // // =========================================================================
    // // 13. ROUND 12 (N/2048 -> N/4096)
    // // =========================================================================

    // ptr_eval_src = ptr_eval_dest;
    // ptr_inv += 2 * (DOMAIN_SIZE >> 11);
    // ptr_write_head += 2 * (DOMAIN_SIZE >> 11) + 4 * (DOMAIN_SIZE >> 11);

    // ptr_eval_dest = ptr_write_head;
    // ptr_tree_dest = ptr_eval_dest + 2 * (DOMAIN_SIZE >> 12);

    // for(int i=0; i<4; i++) {
    //     #pragma HLS PIPELINE OFF
    //     transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    // }
    // get_chal(transcript, (ap_uint<128>)(256/8), chal);
    // alpha = chal.range(127,0);

    // FOLD_R12: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
    //     #pragma HLS PIPELINE
    //     data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
    //     data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 12) + i);
    //     data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

    //     data_t sum  = fp254_add(fx, fneg);
    //     data_t diff = fp254_sub(fx, fneg);
    //     data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

    //     store_ddr(mem_ddr, ptr_eval_dest, i, res);
    // }

    // L12_LEAF: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
    //     #pragma HLS PIPELINE OFF
    //     data_t val = load_ddr(mem_ddr, ptr_eval_dest, i);
    //     ap_uint<256> leaf;
    //     h_256b(val, leaf);
    //     int node_idx = (DOMAIN_SIZE >> 12) + i;
    //     store_256(mem_ddr, ptr_tree_dest + (node_idx << 1), leaf);
    // }

    // L12_BRANCH: for(int i = (DOMAIN_SIZE >> 12) - 1; i > 0; i--){
    //     #pragma HLS PIPELINE OFF
    //     ap_uint<256> l = load_256(mem_ddr, ptr_tree_dest + (i << 2));
    //     ap_uint<256> r = load_256(mem_ddr, ptr_tree_dest + (i << 2) + 2);
    //     ap_uint<256> p;
    //     h_512b(l, r, p);
    //     store_256(mem_ddr, ptr_tree_dest + (i << 1), p);
    //     if (i==1) { root_i[12] = p; roots.write(p); }
    // }

    // =========================================================================
    // 14. ROUND 13 (FINAL: N/4096 -> N/8192, no tree)
    // =========================================================================

    ptr_eval_src = ptr_eval_dest;
    ptr_inv += 2 * (DOMAIN_SIZE >> 11);
    ptr_write_head += 2 * (DOMAIN_SIZE >> 11) + 4 * (DOMAIN_SIZE >> 11);

    ptr_eval_dest = ptr_write_head;

    for(int i=0; i<4; i++) {
        #pragma HLS PIPELINE OFF
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    get_chal(transcript, (ap_uint<128>)(256/8), chal);
    alpha = chal.range(127,0);

    FOLD_R13: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
        #pragma HLS PIPELINE
        data_t fx   = load_ddr(mem_ddr, ptr_eval_src, i);
        data_t fneg = load_ddr(mem_ddr, ptr_eval_src, (DOMAIN_SIZE >> 13) + i);
        data_t inv  = load_ddr(mem_ddr, ptr_inv, i);

        data_t sum  = fp254_add(fx, fneg);
        data_t diff = fp254_sub(fx, fneg);
        data_t res  = fp254_add(fp254_mul(sum, INV_TWO), fp254_mul(alpha, fp254_mul(fp254_mul(diff, INV_TWO), inv)));

        store_ddr(mem_ddr, ptr_eval_dest, i, res);
    }

    // =========================================================================
    // 15. OUTPUT & CHALLENGE GENERATION
    // =========================================================================

    OUTPUT_FINAL: for(int i = 0; i < (DOMAIN_SIZE >> 13); i++){
        #pragma HLS PIPELINE II=1
        data_t data = load_ddr(mem_ddr, ptr_eval_dest, i);
        remainder_strm.write(data);
    }

    int msgLen = 0;
    FINAL_TRANSCRIPT: for(int i = 0; i < NUM_ROUNDS; i++){
        for(int j = 0; j < 4; j++){
            #pragma HLS PIPELINE II=1
            transcript.write(root_i[i].range(64*(j+1)-1, 64*j));
        }
        msgLen += 256/8;
    }

    get_chal(transcript, msgLen, chal);
    query_challenge = chal;
}

// =========================================================
// FRI QUERY PHASE
// =========================================================
void fri_query(
    ap_uint<256> &query_challenge,
    ap_uint<128> *mem_ddr,
    hls::stream<data_t> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths
){
    // =====================================================
    // 1. RECONSTRUCT MEMORY MAP (word offsets)
    // =====================================================
    int eval_offsets[NUM_ROUNDS];
    int tree_offsets[NUM_ROUNDS];
    #pragma HLS ARRAY_PARTITION variable=eval_offsets complete
    #pragma HLS ARRAY_PARTITION variable=tree_offsets complete

    // L0 (fixed)
    eval_offsets[0] = 4 * DOMAIN_SIZE;
    tree_offsets[0] = 6 * DOMAIN_SIZE;

    // R1..R12 appended from write_head = 12*DOMAIN_SIZE
    int current_ptr = 12 * DOMAIN_SIZE;
    int current_leaves = DOMAIN_SIZE >> 1;

    CALC_OFFSETS: for(int r = 1; r < NUM_ROUNDS; r++){
        #pragma HLS PIPELINE II=1
        eval_offsets[r] = current_ptr;
        tree_offsets[r] = current_ptr + 2 * current_leaves;

        if (r < NUM_ROUNDS - 1) {
            current_ptr += 2 * current_leaves + 4 * current_leaves;
        } else {
            current_ptr += 2 * current_leaves; // final round: no tree
        }
        current_leaves >>= 1;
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

        LAYER_LOOP: for(int r = 0; r < NUM_ROUNDS; r++){
            #pragma HLS PIPELINE OFF

            int half = current_domain >> 1;
            int pos_lo = pos % half;
            int pos_hi = pos_lo + half;

            // Read eval pair (256-bit each = 2 words)
            int base_eval = eval_offsets[r];
            data_t f_x     = load_ddr(mem_ddr, base_eval, pos_lo);
            data_t f_neg_x = load_ddr(mem_ddr, base_eval, pos_hi);

            proof_evals.write(f_x);
            proof_evals.write(f_neg_x);

            // Merkle path
            int tree_base = tree_offsets[r];
            int current_idx = half + pos_lo;

            MERKLE_PATH: for(int d = 0; d < 14; d++){
                if(current_idx <= 1) break;
                int sibling_idx = current_idx ^ 1;
                ap_uint<256> sibling = load_256(mem_ddr, tree_base + (sibling_idx << 1));
                proof_paths.write(sibling);
                current_idx >>= 1;
            }

            pos = pos_lo;
            current_domain >>= 1;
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
    ap_uint<128> *mem_ddr
){
    #pragma HLS INTERFACE m_axi port=mem_ddr offset=slave bundle=gmem latency=100

    #pragma HLS INTERFACE axis port=coef
    #pragma HLS INTERFACE axis port=roots
    #pragma HLS INTERFACE axis port=remainder
    #pragma HLS INTERFACE axis port=proof_evals
    #pragma HLS INTERFACE axis port=proof_paths

    #pragma HLS INTERFACE s_axilite port=return bundle=control
    #pragma HLS INTERFACE s_axilite port=mem_ddr bundle=control

    ap_uint<256> query_challenge;

    fri_commit(coef, roots, remainder, mem_ddr, query_challenge);
    fri_query(query_challenge, mem_ddr, proof_evals, proof_paths);
}