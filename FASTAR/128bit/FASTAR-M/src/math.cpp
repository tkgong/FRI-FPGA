#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
#include "math.h"

ap_uint<128> fp128_reduce(ap_uint<256> x) {
#pragma HLS inline OFF
    // 2^128 ≡ 45*2^40 - 1 (mod p)
    ap_uint<128> lo = x.range(127, 0);
    ap_uint<128> hi = x.range(255, 128);
    
    // Round 1: lo + hi * (45*2^40) - hi
    ap_uint<192> hi_times_45 = ap_uint<192>(hi) * 45;
    ap_uint<192> tmp = ap_uint<192>(lo) 
                     + (hi_times_45 << 40) 
                     - ap_uint<192>(hi);
    
    // Round 2 (if overflow into bits 128+)
    ap_uint<128> lo2 = tmp.range(127, 0);
    ap_uint<64> hi2 = tmp.range(191, 128);
    
    ap_uint<144> hi2_times_45 = ap_uint<144>(hi2) * 45;
    ap_uint<144> result = ap_uint<144>(lo2) 
                        + (hi2_times_45 << 40) 
                        - ap_uint<144>(hi2);
    
    // Round 3 (rare, but possible)
    ap_uint<128> lo3 = result.range(127, 0);
    ap_uint<16> hi3 = result.range(143, 128);
    
    ap_uint<129> final_result = ap_uint<129>(lo3) 
                              + (ap_uint<129>(hi3) * 45 << 40) 
                              - ap_uint<129>(hi3);
    
    // Final correction
    if (final_result >= PRIME_128) final_result -= PRIME_128;
    return final_result.range(127, 0);
}

ap_uint<128> fp128_add(ap_uint<128> x1, ap_uint<128> x2) {
#pragma HLS inline OFF
    ap_uint<129> sum = ap_uint<129>(x1) + ap_uint<129>(x2);
    return (sum >= PRIME_128) ? ap_uint<128>(sum - PRIME_128) : ap_uint<128>(sum);
}

ap_uint<128> fp128_mul(ap_uint<128> x1, ap_uint<128> x2) {
#pragma HLS inline OFF
//#pragma HLS PIPELINE II = 1
    ap_uint<256> prod = x1 *x2;
    //#pragma HLS BIND_OP variable=prod op=mul impl=dsp latency=4

    return fp128_reduce(prod);
}


ap_uint<128> fp128_sub(ap_uint<128> x1, ap_uint<128> x2) {
#pragma HLS inline OFF
    ap_int<129> diff = ap_int<129>(x1) - ap_int<129>(x2);
    return (diff < 0) ? ap_uint<128>(diff + PRIME_128) : ap_uint<128>(diff);
}

