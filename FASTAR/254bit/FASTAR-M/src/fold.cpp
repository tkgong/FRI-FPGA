#include "fold.h"
#include "defs.h"
#include "ap_int.h"
#include "math.h"
void fold(
    int round,
    ap_uint<128> &alpha, 
    const ap_uint<128> inv_offsets[DOMAIN_SIZE],
    int offset,
    ap_uint<128> in[DOMAIN_SIZE],
    ap_uint<128> out[DOMAIN_SIZE],
    ap_uint<128> *evals_ddr,
    int ddr_offset
){
    const ap_uint<128> INV_TWO = ap_uint<128>("170141183460469231731687278976872480769", 10);
    int N = DOMAIN_SIZE >> round;
    
    FOLD_COMPUTE: for(int i = 0; i < N; i++){
        #pragma HLS LOOP_TRIPCOUNT max=DOMAIN_SIZE/2
        #pragma HLS PIPELINE II=1
        ap_uint<128> f_x = in[i];
        ap_uint<128> f_neg_x = in[N + i];
        ap_uint<128> sum = fp128_add(f_x, f_neg_x);
        ap_uint<128> diff = fp128_sub(f_x, f_neg_x);
        
        ap_uint<128> a = fp128_mul(sum, INV_TWO);
        ap_uint<128> b_raw = fp128_mul(diff, INV_TWO);
        ap_uint<128> b = fp128_mul(b_raw, inv_offsets[offset + i]);
        ap_uint<128> alpha_b = fp128_mul(alpha, b);
        out[i] = fp128_add(a, alpha_b);
    }
    
    // Burst write to DDR
    WRITE_DDR: for(int i = 0; i < N; i++){
        #pragma HLS LOOP_TRIPCOUNT max=DOMAIN_SIZE/2
        #pragma HLS PIPELINE II=1
        evals_ddr[ddr_offset + i] = out[i];
    }
}