#include "ap_int.h"
#include <hls_stream.h> 
#include "math.h"

// data_t is now 256-bit externally, but values are still in Fp over BN254
typedef ap_uint<256> data_t;

// x1, x2 are assumed to already be reduced: 0 <= x < PRIME_254

data_t fp254_add(data_t x1, data_t x2) {
#pragma HLS INLINE  
    ap_uint<257> sum = ap_uint<257>(x1) + ap_uint<257>(x2);

    if (sum >= ap_uint<257>(PRIME_254)) {
        return data_t(sum - ap_uint<257>(PRIME_254));
    } else {
        return data_t(sum);
    }
}

data_t fp254_sub(data_t x1, data_t x2) {
#pragma HLS INLINE  
    if (x1 >= x2) {
        return data_t(x1 - x2);
    } else {
        return data_t(ap_uint<257>(x1) + ap_uint<257>(PRIME_254) - ap_uint<257>(x2));
    }
}

// data_t fp254_mul(data_t x1, data_t x2) {
//     #pragma HLS INLINE  
//     #pragma HLS allocation operation instances=mul limit=1
//     // 256x256 -> 512
//     ap_uint<512> prod = ap_uint<256>(x1) * ap_uint<256>(x2);
//     // Barrett reduction:
//     // q = floor(prod * mu / 2^508)
//     // Use a 256-bit cast for mu so product width becomes 512 + 256 = 768
//     ap_uint<768> prod_mu = ap_uint<512>(prod) * ap_uint<256>(BN254_MU);
//     ap_uint<256> q = prod_mu >> 508;
//     // r = prod - q * p
//     ap_uint<512> qp = ap_uint<256>(q) * ap_uint<256>(PRIME_254);
//     ap_uint<513> r_ext = ap_uint<513>(prod) - ap_uint<513>(qp);
//     ap_uint<256> r = r_ext.range(255, 0);
//     if (r >= ap_uint<256>(PRIME_254)) r -= ap_uint<256>(PRIME_254);
//     if (r >= ap_uint<256>(PRIME_254)) r -= ap_uint<256>(PRIME_254);
//     return data_t(r);
// }

ap_uint<512> mul_256(data_t x1, data_t x2){
    #pragma HLS INLINE
    return x1 * x2;
}
// data_t fp254_mul(data_t x1, data_t x2) {
//     #pragma HLS INLINE OFF

//     const int N = 254;
//     #pragma HLS allocation operation instances=mul limit=1  
//     // --- Mult 1: w = num1 * num2 (256b x 256b) ---
//     // ap_uint<256> m1a = ap_uint<256>(x1);
//     // ap_uint<256> m1b = ap_uint<256>(x2);
//     // ap_uint<512> w = m1a * m1b;
//     ap_uint<512> result[3];
//     data_t in1[3];
//     data_t in2[3];
//     in1[0] = x1;
//     in2[0] = x2;
//     for(int i = 0; i < 3; i++){
//         result[i] = mul_256(in1, in2);
//     }
//     ap_uint<512> w = mul_256(x1, x2);
//     ap_uint<512> y = mul_256(w.range(2*N-1, N-1), BN254_MU);
//     ap_uint<512> z = mul_256(y.range(2*N, N+1), PRIME_254);
//     // // --- Mult 2: y = w[2N-1:N-1] * BARRETT_R (255b x 255b, fits 256x256) ---
//     // ap_uint<256> m2a = w.range(2*N-1, N-1);   // 255 bits -> zero-extended to 256
//     // ap_uint<256> m2b = ap_uint<256>(BN254_MU); // BARRETT_R, 255 bits
//     // ap_uint<512> y = m2a * m2b;

//     // // --- Mult 3: z = y[2N:N+1] * PRIME (254b x 254b, fits 256x256) ---
//     // ap_uint<256> m3a = y.range(2*N, N+1);      // 254 bits -> zero-extended to 256
//     // ap_uint<256> m3b = ap_uint<256>(PRIME_254);
//     // ap_uint<512> z = m3a * m3b;

//     // --- Reduction: x = w[N:0] - z[N:0] ---
//     ap_uint<N+1> w_lo = w.range(N, 0);
//     ap_uint<N+1> z_lo = z.range(N, 0);
//     ap_uint<N+1> x = w_lo - z_lo;

//     // Conditional subtraction (at most twice)
//     ap_int<N+2> x1_sub = ap_int<N+2>(x) - ap_int<N+2>(PRIME_254);
//     ap_int<N+2> x2_sub = ap_int<N+2>(x) - ap_int<N+2>(2 * ap_uint<N+1>(PRIME_254));

//     ap_uint<N> r;
//     if (x2_sub >= 0)
//         r = x2_sub.range(N-1, 0);
//     else if (x1_sub >= 0)
//         r = x1_sub.range(N-1, 0);
//     else
//         r = x.range(N-1, 0);

//     return data_t(r);
// }


data_t fp254_mul(data_t x1, data_t x2) {
    #pragma HLS INLINE
    //#pragma HLS ALLOCATION operation instances=mul limit=1
    #pragma HLS ALLOCATION function instances = mul_256 limit = 1
    const int N = 254;

    ap_uint<512> result[3];
    data_t in1[3], in2[3];

    in1[0] = x1;
    in2[0] = x2;

    for (int i = 0; i < 3; i++) {
        #pragma HLS UNROLL
        result[i] = mul_256(in1[i], in2[i]);
            // w = result[0], prepare mult 2 inputs
            in1[1] = result[0].range(2*N-1, N-1);
            in2[1] = BN254_MU;
            // y = result[1], prepare mult 3 inputs
            in1[2] = result[1].range(2*N, N+1);
            in2[2] = PRIME_254;
    }

    ap_uint<512> w = result[0];
    ap_uint<512> z = result[2];

    // --- Reduction: x = w[N:0] - z[N:0] ---
    ap_uint<N+1> w_lo = w.range(N, 0);
    ap_uint<N+1> z_lo = z.range(N, 0);
    ap_uint<N+1> x = w_lo - z_lo;

    // Conditional subtraction (at most twice)
    ap_int<N+2> x1_sub = ap_int<N+2>(x) - ap_int<N+2>(PRIME_254);
    ap_int<N+2> x2_sub = ap_int<N+2>(x) - ap_int<N+2>(2 * ap_uint<N+1>(PRIME_254));

    ap_uint<N> r;
    if (x2_sub >= 0)
        r = x2_sub.range(N-1, 0);
    else if (x1_sub >= 0)
        r = x1_sub.range(N-1, 0);
    else
        r = x.range(N-1, 0);

    return data_t(r);
}