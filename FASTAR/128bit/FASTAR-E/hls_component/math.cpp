#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
#include "math.h"

ap_uint<64> fp64_reduce(ap_uint<128> x) {
#pragma HLS inline
    // 2^64 ≡ 2^32 - 1 (mod p)
    ap_uint<64> lo = x.range(63, 0);
    ap_uint<64> hi = x.range(127, 64);
    
    // Round 1: lo + hi*2^32 - hi
    ap_uint<96> tmp = ap_uint<96>(lo) 
                    + (ap_uint<96>(hi) << 32) 
                    - ap_uint<96>(hi);
    
    // Round 2
    ap_uint<64> lo2 = tmp.range(63, 0);
    ap_uint<32> hi2 = tmp.range(95, 64);
    
    ap_uint<65> result = ap_uint<65>(lo2) 
                       + (ap_uint<65>(hi2) << 32) 
                       - ap_uint<65>(hi2);
    
    // Final correction
    if (result >= PRIME_64) result -= PRIME_64;
    return result.range(63, 0);
}

ap_uint<64> fp64_add(ap_uint<64> x1, ap_uint<64> x2) {
#pragma HLS inline
    ap_uint<65> sum = ap_uint<65>(x1) + ap_uint<65>(x2);
    return (sum >= PRIME_64) ? ap_uint<64>(sum - PRIME_64) : ap_uint<64>(sum);
}

ap_uint<64> fp64_mul(ap_uint<64> x1, ap_uint<64> x2) {
#pragma HLS inline
    ap_uint<128> prod = ap_uint<128>(x1) * ap_uint<128>(x2);
   // #pragma HLS BIND_OP variable=prod op=mul impl=dsp latency=2

    return fp64_reduce(prod);
}

// ============================================================================
// Winterfell 128-bit Field (p = 2^128 - 45*2^40 + 1)
// ============================================================================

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
#pragma HLS PIPELINE II = 1
    ap_uint<256> prod = ap_uint<256>(x1) * ap_uint<256>(x2);
    //#pragma HLS BIND_OP variable=prod op=mul impl=dsp latency=4

    return fp128_reduce(prod);
}

ap_uint<64> fp64_sub(ap_uint<64> x1, ap_uint<64> x2) {
#pragma HLS inline
    // If x1 >= x2, result is x1 - x2
    // If x1 < x2, result is p - (x2 - x1) = x1 - x2 + p
    ap_int<65> diff = ap_int<65>(x1) - ap_int<65>(x2);
    return (diff < 0) ? ap_uint<64>(diff + PRIME_64) : ap_uint<64>(diff);
}

ap_uint<128> fp128_sub(ap_uint<128> x1, ap_uint<128> x2) {
#pragma HLS inline OFF
    ap_int<129> diff = ap_int<129>(x1) - ap_int<129>(x2);
    return (diff < 0) ? ap_uint<128>(diff + PRIME_128) : ap_uint<128>(diff);
}

// ============================================================================
// Fused Multiply-Add: computes (a * b + c) mod p
// More efficient than separate fp128_mul + fp128_add
// ============================================================================

void fp128_mac(ap_uint<128> a, ap_uint<128> b, ap_uint<128> c, ap_uint<128>& result) {
#pragma HLS inline
    // Compute a * b (256-bit result)
    ap_uint<256> prod = ap_uint<256>(a) * ap_uint<256>(b);
    
    // Add c before reduction (saves a modular add)
    ap_uint<257> sum = ap_uint<257>(prod) + ap_uint<257>(c);
    
    // Reduction: 2^128 ≡ 45*2^40 - 1 (mod p)
    ap_uint<128> lo = sum.range(127, 0);
    ap_uint<129> hi = sum.range(256, 128);
    
    // Round 1: lo + hi * (45*2^40 - 1)
    ap_uint<192> hi_times_45 = ap_uint<192>(hi) * 45;
    ap_uint<192> tmp = ap_uint<192>(lo) 
                     + (hi_times_45 << 40) 
                     - ap_uint<192>(hi);
    
    // Round 2
    ap_uint<128> lo2 = tmp.range(127, 0);
    ap_uint<64> hi2 = tmp.range(191, 128);
    
    ap_uint<144> hi2_times_45 = ap_uint<144>(hi2) * 45;
    ap_uint<144> result2 = ap_uint<144>(lo2) 
                         + (hi2_times_45 << 40) 
                         - ap_uint<144>(hi2);
    
    // Round 3
    ap_uint<128> lo3 = result2.range(127, 0);
    ap_uint<16> hi3 = result2.range(143, 128);
    
    ap_uint<129> final_result = ap_uint<129>(lo3) 
                              + (ap_uint<129>(hi3) * 45 << 40) 
                              - ap_uint<129>(hi3);
    
    // Final correction
    if (final_result >= PRIME_128) final_result -= PRIME_128;
    result = final_result.range(127, 0);
}