#include "merkle.h"
#include "hash.h"
#include "ap_int.h"
#include <hls_stream.h>

// void leaf_hash(hls::stream<ap_uint<128>> &in_strm, hls::stream<ap_uint<256>> &leaf_strm){
//     for(int i = 0; i < DOMAIN_SIZE; i++){
// //#pragma HLS PIPELINE II=1
//         ap_uint<128> in = in_strm.read();
//         ap_uint<256> leaf;
//         h_128b(in, leaf);
//         leaf_strm.write(leaf);
//     }
// }

// void branch_hash(
//     hls::stream<ap_uint<256>> &leaf_strm, 
//     ap_uint<256> &root,
//     const int merkle_depth
// ) {   
//     const int N = 1 << merkle_depth;
//     ap_uint<256> node[TREE_MAX_NODES];
// #pragma HLS BIND_STORAGE variable=node type=ram_2p impl=uram
//     int offset = 0;
//     for(int d = 1; d <= merkle_depth; d++){
//         int pairs = N >> d;
//         if (d == 1){
//             for(int i = 0; i < pairs; i++){
//                 #pragma HLS PIPELINE II=1
//                 ap_uint<256> left = leaf_strm.read();
//                 ap_uint<256> right = leaf_strm.read();
//                 node[2*i] = left;
//                 node[2*i + 1] = right;
//                 h_512b(left, right, node[N + i]);
//             }
//             offset = N;
//         }
//         else {
//             int prev_offset = offset;
//             int prev_size = N >> (d - 1);
//             offset = prev_offset + prev_size;
//             for(int i = 0; i < pairs; i++){
//                 #pragma HLS PIPELINE II=1
//                 ap_uint<256> left = node[prev_offset + 2*i];
//                 ap_uint<256> right = node[prev_offset + 2*i + 1];
//                 h_512b(left, right, node[offset + i]);
//             }
//         }
//     }
//     root = node[2*N - 2];
// }

// void merkle_tree(hls::stream<ap_uint<128>> &in_strm, ap_uint<256> &root, const int merkle_depth){
//     #pragma HLS DATAFLOW
//     hls::stream<ap_uint<256>> leaf_strm;
//     #pragma HLS STREAM variable=leaf_strm depth=1024
//     leaf_hash(in_strm, leaf_strm,LOG_DOMAIN_SIZE);
//     branch_hash(leaf_strm, root,LOG_DOMAIN_SIZE);
// }

void leaf_hash(
    int tree_depth,
    hls::stream<ap_uint<128>> &in,
    hls::stream<ap_uint<256>> &leaf
){
    const int N = 1 << tree_depth;
    LEAF_HASH_LOOP: for(int i = 0; i < N; i++){
        #pragma HLS LOOP_TRIPCOUNT max=DOMAIN_SIZE
        #pragma HLS PIPELINE II=1
        ap_uint<128> hin = in.read();
        ap_uint<256> hout;
        h_128b(hin, hout);
        leaf.write(hout);
    }
}

void branch_hash(
    int tree_depth,
    int ddr_offset,
    hls::stream<ap_uint<256>> &in,
    ap_uint<256> &root,
    ap_uint<256> *nodes_ddr
){
    int N = 1 << tree_depth;
    
    ap_uint<256> nodes[TREE_MAX_NODES];
    
    READ_LEAVES: for(int i = 0; i < N; i++){
        #pragma HLS LOOP_TRIPCOUNT max=DOMAIN_SIZE
        #pragma HLS PIPELINE II=1
        nodes[i] = in.read();
    }
    
    int rd_ptr = 0;
    int wr_ptr = N;
    
    TREE_LEVELS: for(int d = 1; d <= tree_depth; d++){
        #pragma HLS LOOP_TRIPCOUNT max=LOG_DOMAIN_SIZE
        
        int num_pairs = N >> d;
        
        HASH_PAIRS: for(int i = 0; i < num_pairs; i++){
            #pragma HLS LOOP_TRIPCOUNT max=DOMAIN_SIZE/2
            #pragma HLS PIPELINE II=3
            h_512b(nodes[rd_ptr + 2*i], nodes[rd_ptr + 2*i + 1], nodes[wr_ptr + i]);
        }
        
        rd_ptr = wr_ptr;
        wr_ptr += num_pairs;
    }
    
    root = nodes[2*N - 2];
    
    int total_nodes = 2*N - 1;
    WRITE_DDR: for(int i = 0; i < total_nodes; i++){
        #pragma HLS LOOP_TRIPCOUNT max=TREE_MAX_NODES
        #pragma HLS PIPELINE II=1
        nodes_ddr[ddr_offset + i] = nodes[i];
    }
}

void merkle_tree(
    int tree_depth,
    int ddr_offset,
    hls::stream<ap_uint<128>> &in,
    ap_uint<256> &root,
    ap_uint<256> *nodes_ddr
){
    //#pragma HLS DATAFLOW
    hls::stream<ap_uint<256>> leaf;
    #pragma HLS STREAM variable=leaf depth=1024
    leaf_hash(tree_depth, in, leaf);
    branch_hash(tree_depth, ddr_offset, leaf, root, nodes_ddr);
}


void merkle_top(    
    hls::stream<ap_uint<128>> &in,
    ap_uint<256> &root,
    ap_uint<256> *nodes_ddr
){
    #pragma HLS INTERFACE m_axi port=nodes_ddr depth=TREE_MAX_NODES max_write_burst_length=64 num_write_outstanding=16 offset=slave bundle=gmem0
    merkle_tree(10, 0, in,root, nodes_ddr);
}