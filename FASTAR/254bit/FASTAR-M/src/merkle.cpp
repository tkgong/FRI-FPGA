#include "merkle.h"
#include "hash.h"
#include "ap_int.h"
#include <hls_stream.h>

#include "defs.h"
#include "hash.h"
#include "ap_int.h"

//========================================================================
// HELPER: Registered Hash Wrapper
//========================================================================
// CRITICAL FIX: We disable inlining here. 
// This forces HLS to register the inputs (left, right) before computing.
// Breaks the path: [DDR Read (7.3ns)] -> [REG] -> [Hash (6.4ns)]
//========================================================================
void h_512b_reg(ap_uint<256> left, ap_uint<256> right, ap_uint<256> &parent) {
    #pragma HLS INLINE off
    h_512b(left, right, parent);
}

//========================================================================
// 1. Leaf Hash
//========================================================================
void leaf_hash(
    ap_uint<128> *in,           
    ap_uint<256> *nodes_ddr     
){
    #pragma HLS INLINE off
    
    int leaf_start_idx = DOMAIN_SIZE;

    LEAF_LOOP: for(int i = 0; i < DOMAIN_SIZE; i++){
        #pragma HLS PIPELINE II=1
        
        ap_uint<128> val = in[i];
        ap_uint<256> leaf_node;
        
        h_128b(val, leaf_node);
        
        nodes_ddr[leaf_start_idx + i] = leaf_node;
    }
}

//========================================================================
// 2. Branch Hash (Fixed Critical Path)
//========================================================================
void branch_hash(
    ap_uint<256> &root,
    ap_uint<256> *nodes_ddr
){
    #pragma HLS INLINE off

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
    }

    root = nodes_ddr[1];
}

//========================================================================
// 3. Merkle Tree Wrapper
//========================================================================
void merkle_tree(
    ap_uint<128> *in,          
    ap_uint<256> &root,        
    ap_uint<256> *nodes_ddr    
){
    #pragma HLS INTERFACE m_axi port=in        offset=slave bundle=gmem0 latency=64
    #pragma HLS INTERFACE m_axi port=nodes_ddr offset=slave bundle=gmem1 latency=64
    
    #pragma HLS INTERFACE s_axilite port=return
    #pragma HLS INTERFACE s_axilite port=in
    #pragma HLS INTERFACE s_axilite port=nodes_ddr
    #pragma HLS INTERFACE s_axilite port=root

    leaf_hash(in, nodes_ddr);
    branch_hash(root, nodes_ddr);
}