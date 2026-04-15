#include "defs.h"
#include "ap_int.h"
#include <hls_stream.h>
// template<int TREE_DEPTH>
// void leaf_hash(
//     hls::stream<ap_uint<128>> &in,
//     hls::stream<ap_uint<256>> &out
// );

// void merkle_tree(
//     int tree_depth,
//     int ddr_offset,
//     hls::stream<ap_uint<128>> &in,
//     ap_uint<256> &root,
//     ap_uint<256> *nodes_ddr
// );