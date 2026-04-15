#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
#include "math.h"

// ============================================================================
// Winterfell 128-bit Field (p = 2^128 - 45*2^40 + 1)
// ============================================================================

data_t fp128_add(data_t x1, data_t x2) {
#pragma HLS inline OFF
    ap_uint<129> sum = ap_uint<129>(x1) + ap_uint<129>(x2);
    data_t y; 
    if (sum >= ap_uint<129>(PRIME_128)) {
        y = sum - ap_uint<129>(PRIME_128);
    } else {
        y = sum.range(127, 0);
    }
    return y;
}

data_t fp128_sub(data_t x1, data_t x2) {
#pragma HLS inline OFF
    data_t y;
    if (x1 >= x2) {
        y = x1 - x2;
    } else {
        y = data_t(ap_uint<129>(x1) + ap_uint<129>(PRIME_128) - ap_uint<129>(x2));
    }
    return y;
}


data_t fp128_mul(data_t x1, data_t x2) {
#pragma HLS inline OFF
    data_t y;
    ap_uint<256> prod = ap_uint<256>(x1) * ap_uint<256>(x2);

    data_t lo = prod.range(127, 0);
    data_t hi = prod.range(255, 128);

    // 2^128 ≡ 45*2^40 - 1 (mod p)
    ap_uint<192> hi_times_45 = ap_uint<192>(hi) * 45;
    ap_uint<192> tmp = ap_uint<192>(lo)
                     + (hi_times_45 << 40)
                     - ap_uint<192>(hi);

    // Round 2
    data_t lo2 = tmp.range(127, 0);
    ap_uint<64>  hi2 = tmp.range(191, 128);

    ap_uint<144> hi2_times_45 = ap_uint<144>(hi2) * 45;
    ap_uint<144> result = ap_uint<144>(lo2)
                        + (hi2_times_45 << 40)
                        - ap_uint<144>(hi2);

    // Round 3
    data_t lo3 = result.range(127, 0);
    ap_uint<16>  hi3 = result.range(143, 128);

    ap_uint<129> final_result = ap_uint<129>(lo3)
                              + ((ap_uint<129>(hi3) * 45) << 40)
                              - ap_uint<129>(hi3);

    if (final_result >= ap_uint<129>(PRIME_128)) {
        y = (final_result - ap_uint<129>(PRIME_128)).range(127, 0);
    } else {
        y = final_result.range(127, 0);
    }

    return y;
}
