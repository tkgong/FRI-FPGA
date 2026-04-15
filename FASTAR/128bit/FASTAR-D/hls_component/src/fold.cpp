// #include "fold.h"
// #include "defs.h"
// #include "ap_int.h"
// #include "math.h"
// void fold(
//     ap_uint<128> &alpha, 
//     ap_uint<256> *evals_ddr
// ){
//     const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
//     int ddr_offset = 0;
//     FOLD_COMPUTE_R1: for(int i = 0; i < DOMAIN_SIZE/2; i++){
//         #pragma HLS PIPELINE II=1
//         ap_uint<128> f_x = buf[i];
//         ap_uint<128> f_neg_x = buf[N + i];
//         data_t sum, diff, a, b_raw, b, alpha_b;
//         fp128_add(f_x, f_neg_x,sum);
//         fp128_sub(f_x, f_neg_x, diff);
//         fp128_mul(sum, INV_TWO, a);
//         fp128_mul(diff, INV_TWO,b_raw);
//         fp128_mul(b_raw, inv_offsets[offset + i],b);
//         fp128_mul(alpha, b, alpha_b);
//         eval[i] = fp128_add(a, alpha_b);
//     }
    
//     // Burst write to DDR
//     WRITE_DDR: for(int i = 0; i < N; i++){
//         #pragma HLS LOOP_TRIPCOUNT max=DOMAIN_SIZE/2
//         #pragma HLS PIPELINE II=1
//         evals_ddr[ddr_offset + i] = out[i];
//     }
// }