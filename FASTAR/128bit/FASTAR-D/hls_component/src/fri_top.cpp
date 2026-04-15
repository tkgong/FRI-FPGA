#include "defs.h"
#include "merkle.h"
#include "hash.h"
#include "eval.h"
#include "fiat_shamir.h"
#include "ap_int.h"
#include "fold.h"
#include "math.h"
// #include "twiddles_N.h"
// #include "twiddles_N1.h"
// #include "twiddles_N2.h"
// #include "inv_offsets.h"

void fri_commit(
    hls::stream<data_t> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<data_t> &remainder,
    data_t *evals_ddr,
    data_t *twiddles_ddr,
    data_t *intermediate_ddr,
    ap_uint<256> *nodes_ddr,
    data_t *inv_offsets_ddr,
    ap_uint<256> &query_challenge,
    data_t *buf0_ddr,
    data_t *buf1_ddr
){
    #pragma HLS INTERFACE m_axi port=evals_ddr        latency=32 depth=2097152 bundle=gmem0
    #pragma HLS INTERFACE m_axi port=nodes_ddr        latency=32 depth=4194304 bundle=gmem1
    #pragma HLS INTERFACE m_axi port=twiddles_ddr     latency=32 depth=1048576 bundle=gmem2
    #pragma HLS INTERFACE m_axi port=intermediate_ddr latency=32 depth=1048576 bundle=gmem3
    #pragma HLS INTERFACE m_axi port=inv_offsets_ddr  latency=32 depth=1048576 bundle=gmem4
    #pragma HLS INTERFACE m_axi port=buf0_ddr         latency=32 depth=1048576 bundle=gmem5
    #pragma HLS INTERFACE m_axi port=buf1_ddr         latency=32 depth=1048576 bundle=gmem6

    const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
    static ap_uint<128> twiddles_N1[N1/2] = {};
    static ap_uint<128> twiddles_N2[N2/2] = {};
    #pragma HLS BIND_STORAGE variable=twiddles_N1 type=ram_2p impl=bram
    #pragma HLS BIND_STORAGE variable=twiddles_N2 type=ram_2p impl=bram
    #pragma HLS ALLOCATION function instances=fp128_mul limit=1

    ap_uint<256> root_i[NUM_ROUNDS];
    ap_uint<128> msgLen;
    ap_uint<256> chal;
    ap_uint<128> alpha;
    hls::stream<ap_uint<64>> transcript;
    int offset_ptr = 0;
    int node_offset = 0;
    int evals_offset = 0;

    (void)query_challenge;

    ntt(twiddles_ddr, coef, intermediate_ddr, evals_ddr, 0);

    LAYER0_LEAF: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = evals_ddr[i];
        ap_uint<256> leaf_node;
        h_128b(val, leaf_node);
        nodes_ddr[DOMAIN_SIZE + i] = leaf_node;
    }

    LAYER0_BRANCH: for(int i = DOMAIN_SIZE - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[2 * i];
        ap_uint<256> right = nodes_ddr[2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[i] = parent;
    }

    ap_uint<256> current_root = nodes_ddr[1];

    root_i[0] = current_root;
    roots.write(current_root);

    // folded values are appended after the original DOMAIN_SIZE evaluations
    evals_offset = DOMAIN_SIZE;

    // ROUND 1
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[0].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    node_offset += 2 * DOMAIN_SIZE;
    offset_ptr   = 0;
    int half = DOMAIN_SIZE >> 1;

    FOLD_R1: for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = evals_ddr[i];
        ap_uint<128> f_neg_x = evals_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf0_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R1: for(int i = 0; i < (DOMAIN_SIZE >> 1); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf0_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R1: for(int i = (DOMAIN_SIZE >> 1) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[1] = nodes_ddr[node_offset + 1];
    roots.write(root_i[1]);

    // ROUND 2
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[1].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R2: for(int i = 0; i < (DOMAIN_SIZE >> 2); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf0_ddr[i];
        ap_uint<128> f_neg_x = buf0_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf1_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R2: for(int i = 0; i < (DOMAIN_SIZE >> 2); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf1_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R2: for(int i = (DOMAIN_SIZE >> 2) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[2] = nodes_ddr[node_offset + 1];
    roots.write(root_i[2]);

    // ROUND 3
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[2].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R3: for(int i = 0; i < (DOMAIN_SIZE >> 3); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf1_ddr[i];
        ap_uint<128> f_neg_x = buf1_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf0_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R3: for(int i = 0; i < (DOMAIN_SIZE >> 3); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf0_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R3: for(int i = (DOMAIN_SIZE >> 3) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[3] = nodes_ddr[node_offset + 1];
    roots.write(root_i[3]);

    // ROUND 4
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[3].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R4: for(int i = 0; i < (DOMAIN_SIZE >> 4); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf0_ddr[i];
        ap_uint<128> f_neg_x = buf0_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf1_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R4: for(int i = 0; i < (DOMAIN_SIZE >> 4); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf1_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R4: for(int i = (DOMAIN_SIZE >> 4) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[4] = nodes_ddr[node_offset + 1];
    roots.write(root_i[4]);

    // ROUND 5
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[4].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R5: for(int i = 0; i < (DOMAIN_SIZE >> 5); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf1_ddr[i];
        ap_uint<128> f_neg_x = buf1_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf0_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R5: for(int i = 0; i < (DOMAIN_SIZE >> 5); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf0_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R5: for(int i = (DOMAIN_SIZE >> 5) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[5] = nodes_ddr[node_offset + 1];
    roots.write(root_i[5]);

    // ROUND 6
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[5].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R6: for(int i = 0; i < (DOMAIN_SIZE >> 6); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf0_ddr[i];
        ap_uint<128> f_neg_x = buf0_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf1_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R6: for(int i = 0; i < (DOMAIN_SIZE >> 6); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf1_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R6: for(int i = (DOMAIN_SIZE >> 6) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[6] = nodes_ddr[node_offset + 1];
    roots.write(root_i[6]);

    // ROUND 7
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[6].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R7: for(int i = 0; i < (DOMAIN_SIZE >> 7); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf1_ddr[i];
        ap_uint<128> f_neg_x = buf1_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf0_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R7: for(int i = 0; i < (DOMAIN_SIZE >> 7); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf0_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R7: for(int i = (DOMAIN_SIZE >> 7) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[7] = nodes_ddr[node_offset + 1];
    roots.write(root_i[7]);

    // ROUND 8
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[7].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R8: for(int i = 0; i < (DOMAIN_SIZE >> 8); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf0_ddr[i];
        ap_uint<128> f_neg_x = buf0_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf1_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R8: for(int i = 0; i < (DOMAIN_SIZE >> 8); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf1_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R8: for(int i = (DOMAIN_SIZE >> 8) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[8] = nodes_ddr[node_offset + 1];
    roots.write(root_i[8]);
        
    // ROUND 9
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[8].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R9: for(int i = 0; i < (DOMAIN_SIZE >> 9); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf1_ddr[i];
        ap_uint<128> f_neg_x = buf1_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf0_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R9: for(int i = 0; i < (DOMAIN_SIZE >> 9); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf0_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R9: for(int i = (DOMAIN_SIZE >> 9) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[9] = nodes_ddr[node_offset + 1];
    roots.write(root_i[9]);

    // ROUND 10
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[9].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R10: for(int i = 0; i < (DOMAIN_SIZE >> 10); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf0_ddr[i];
        ap_uint<128> f_neg_x = buf0_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf1_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R10: for(int i = 0; i < (DOMAIN_SIZE >> 10); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf1_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R10: for(int i = (DOMAIN_SIZE >> 10) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[10] = nodes_ddr[node_offset + 1];
    roots.write(root_i[10]);

    // ROUND 11
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[10].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R11: for(int i = 0; i < (DOMAIN_SIZE >> 11); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf1_ddr[i];
        ap_uint<128> f_neg_x = buf1_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf0_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    LEAF_HASH_R11: for(int i = 0; i < (DOMAIN_SIZE >> 11); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> val = buf0_ddr[i];
        ap_uint<256> leaf;
        h_128b(val, leaf);
        nodes_ddr[node_offset + half + i] = leaf;
    }

    BRANCH_HASH_R11: for(int i = (DOMAIN_SIZE >> 11) - 1; i > 0; i--){
        #pragma HLS PIPELINE
        ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
        ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
        ap_uint<256> parent;
        h_512b(left, right, parent);
        nodes_ddr[node_offset + i] = parent;
    }

    root_i[11] = nodes_ddr[node_offset + 1];
    roots.write(root_i[11]);

    // // ROUND 12
    // for(int i = 0; i < 4; i++){
    //     #pragma HLS PIPELINE II=1
    //     transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    // }
    // msgLen = 256/8;
    // get_chal(transcript, msgLen, chal);
    // alpha = chal.range(127,0);

    // offset_ptr   += half;
    // node_offset  += 2 * half;
    // evals_offset += half;
    // half = half >> 1;

    // FOLD_R12: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
    //     #pragma HLS PIPELINE II=1
    //     ap_uint<128> f_x     = buf0_ddr[i];
    //     ap_uint<128> f_neg_x = buf0_ddr[i + half];
    //     ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

    //     ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
    //     ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
    //     ap_uint<128> a       = fp128_mul(sum, INV_TWO);
    //     ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
    //     ap_uint<128> b       = fp128_mul(b_raw, inv);
    //     ap_uint<128> alpha_b = fp128_mul(alpha, b);
    //     ap_uint<128> folded  = fp128_add(a, alpha_b);

    //     buf1_ddr[i] = folded;
    //     evals_ddr[evals_offset + i] = folded;
    // }

    // LEAF_HASH_R12: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
    //     #pragma HLS PIPELINE II=1
    //     ap_uint<128> val = buf1_ddr[i];
    //     ap_uint<256> leaf;
    //     h_128b(val, leaf);
    //     nodes_ddr[node_offset + half + i] = leaf;
    // }

    // BRANCH_HASH_R12: for(int i = (DOMAIN_SIZE >> 12) - 1; i > 0; i--){
    //     #pragma HLS PIPELINE
    //     ap_uint<256> left  = nodes_ddr[node_offset + 2 * i];
    //     ap_uint<256> right = nodes_ddr[node_offset + 2 * i + 1];
    //     ap_uint<256> parent;
    //     h_512b(left, right, parent);
    //     nodes_ddr[node_offset + i] = parent;
    // }

    // root_i[12] = nodes_ddr[node_offset + 1];
    // roots.write(root_i[12]);

    // ROUND 12-Final round
    for(int i = 0; i < 4; i++){
        #pragma HLS PIPELINE II=1
        transcript.write(root_i[11].range(64*(i+1)-1, 64*i));
    }
    msgLen = 256/8;
    get_chal(transcript, msgLen, chal);
    alpha = chal.range(127,0);

    offset_ptr   += half;
    node_offset  += 2 * half;
    evals_offset += half;
    half = half >> 1;

    FOLD_R12: for(int i = 0; i < (DOMAIN_SIZE >> 12); i++){
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x     = buf0_ddr[i];
        ap_uint<128> f_neg_x = buf0_ddr[i + half];
        ap_uint<128> inv     = inv_offsets_ddr[offset_ptr + i];

        ap_uint<128> sum     = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff    = fp128_sub(f_x, f_neg_x);
        ap_uint<128> a       = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw   = fp128_mul(diff, INV_TWO);
        ap_uint<128> b       = fp128_mul(b_raw, inv);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        ap_uint<128> folded  = fp128_add(a, alpha_b);

        buf1_ddr[i] = folded;
        evals_ddr[evals_offset + i] = folded;
    }

    // 4. Output Remainder to Stream (Reading back from DDR)
    // Note: If size is small, this overhead is negligible.
    OUTPUT_FINAL: for(int i = 0; i < REMAINDER_SIZE; i++){
        #pragma HLS PIPELINE II=1
        remainder.write(buf1_ddr[i]); // Assuming 'remainder' stream exists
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
    ap_uint<256> query_challenge,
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
    tree_offsets[0] = 0;
    eval_offsets[0] = 0;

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
            int half = current_N >> 1;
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
            for(int d=0; d<20; d++){
                if((1<<d) == current_N) depth = d; 
            } 
            
            MERKLE_PATH: for(int d = 0; d < 20; d++){
                #pragma HLS PIPELINE II=1
                if(d >= depth) break; // Emulate variable bound loop
                
                int sibling_idx = current_idx ^ 1;
                
                ap_uint<256> sibling = nodes_ddr[local_tree_offset + tree_level_size + sibling_idx];
                proof_paths.write(sibling);
                
                // Move up to parent
                current_idx = current_idx >> 1;
                tree_level_size = tree_level_size >> 1;
            }
            pos = pos_lo;
        }
    }
}

void fri_top(
    hls::stream<ap_uint<128>> &coef,
    hls::stream<ap_uint<256>> &roots,
    hls::stream<ap_uint<128>> &remainder,
    hls::stream<ap_uint<128>> &proof_evals,
    hls::stream<ap_uint<256>> &proof_paths,
    data_t *evals_ddr,
    data_t *twiddles_ddr,
    data_t *intermediate_ddr,
    ap_uint<256> *nodes_ddr,
    data_t *inv_offsets_ddr,
    data_t *buf0_ddr,
    data_t *buf1_ddr
){
    #pragma HLS INTERFACE axis port=coef
    #pragma HLS INTERFACE axis port=roots
    #pragma HLS INTERFACE axis port=remainder
    #pragma HLS INTERFACE axis port=proof_evals
    #pragma HLS INTERFACE axis port=proof_paths

    #pragma HLS INTERFACE m_axi port=evals_ddr        offset=slave latency=32 depth=2097152 bundle=gmem0
    #pragma HLS INTERFACE m_axi port=nodes_ddr        offset=slave latency=32 depth=4194304 bundle=gmem1
    #pragma HLS INTERFACE m_axi port=twiddles_ddr     offset=slave latency=32 depth=1048576 bundle=gmem2
    #pragma HLS INTERFACE m_axi port=intermediate_ddr offset=slave latency=32 depth=1048576 bundle=gmem3
    #pragma HLS INTERFACE m_axi port=inv_offsets_ddr  offset=slave latency=32 depth=1048576 bundle=gmem4
    #pragma HLS INTERFACE m_axi port=buf0_ddr         offset=slave latency=32 depth=1048576 bundle=gmem5
    #pragma HLS INTERFACE m_axi port=buf1_ddr         offset=slave latency=32 depth=1048576 bundle=gmem6

    #pragma HLS INTERFACE s_axilite port=evals_ddr        bundle=control
    #pragma HLS INTERFACE s_axilite port=twiddles_ddr     bundle=control
    #pragma HLS INTERFACE s_axilite port=intermediate_ddr bundle=control
    #pragma HLS INTERFACE s_axilite port=nodes_ddr        bundle=control
    #pragma HLS INTERFACE s_axilite port=inv_offsets_ddr  bundle=control
    #pragma HLS INTERFACE s_axilite port=buf0_ddr         bundle=control
    #pragma HLS INTERFACE s_axilite port=buf1_ddr         bundle=control
    #pragma HLS INTERFACE s_axilite port=return           bundle=control

    ap_uint<256> query_challenge;

    fri_commit(
        coef,
        roots,
        remainder,
        evals_ddr,
        twiddles_ddr,
        intermediate_ddr,
        nodes_ddr,
        inv_offsets_ddr,
        query_challenge,
        buf0_ddr,
        buf1_ddr
    );

    fri_query(
        query_challenge,
        evals_ddr,
        nodes_ddr,
        proof_evals,
        proof_paths
    );
}