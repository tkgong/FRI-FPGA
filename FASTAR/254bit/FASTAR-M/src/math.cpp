#include "ap_int.h"
#include <hls_stream.h> 
#include "defs.h"
#include "math.h"

// data_t fp254_add(data_t x1, data_t x2) {
// #pragma HLS INLINE
//     ap_uint<257> sum = ap_uint<257>(x1) + ap_uint<257>(x2);

//     if (sum >= ap_uint<257>(PRIME_254)) {
//         return data_t(sum - ap_uint<257>(PRIME_254));
//     } else {
//         return data_t(sum);
//     }
// }

// data_t fp254_sub(data_t x1, data_t x2) {
// #pragma HLS INLINE
//     if (x1 >= x2) {
//         return data_t(x1 - x2);
//     } else {
//         return data_t(ap_uint<257>(x1) + ap_uint<257>(PRIME_254) - ap_uint<257>(x2));
//     }
// }
data_t fp254_add(data_t x1, data_t x2) {
#pragma HLS INLINE
    ap_uint<257> sum = ap_uint<257>(x1) + ap_uint<257>(x2);
#pragma HLS BIND_OP variable=sum op=add impl=fabric
    ap_uint<257> diff = sum - ap_uint<257>(PRIME_254);
#pragma HLS BIND_OP variable=diff op=sub impl=fabric
    if (sum >= ap_uint<257>(PRIME_254)) {
        return data_t(diff);
    } else {
        return data_t(sum);
    }
}

data_t fp254_sub(data_t x1, data_t x2) {
#pragma HLS INLINE
    data_t d1 = data_t(x1 - x2);
#pragma HLS BIND_OP variable=d1 op=sub impl=fabric
    ap_uint<257> d2 = ap_uint<257>(x1) + ap_uint<257>(PRIME_254) - ap_uint<257>(x2);
#pragma HLS BIND_OP variable=d2 op=add impl=fabric
    if (x1 >= x2) {
        return d1;
    } else {
        return data_t(d2);
    }
}
// data_t fp254_mul(data_t x1, data_t x2) {
//     #pragma HLS INLINE 
//     //#pragma HLS allocation operation instances=mul limit=3
    
//     ap_uint<512> prod = ap_uint<256>(x1) * ap_uint<256>(x2);
    
//     ap_uint<768> prod_mu = ap_uint<512>(prod) * ap_uint<256>(BN254_MU);
//     ap_uint<256> q = prod_mu >> 508;
    
//     ap_uint<512> qp = ap_uint<256>(q) * ap_uint<256>(PRIME_254);
    
//     ap_uint<513> r_ext = ap_uint<513>(prod) - ap_uint<513>(qp);
//     #pragma HLS BIND_OP variable=r_ext op=sub impl=fabric
    
//     ap_uint<256> r = r_ext.range(255, 0);
    
//     ap_uint<256> r2 = r - ap_uint<256>(PRIME_254);
//     #pragma HLS BIND_OP variable=r2 op=sub impl=fabric
    
//     if (r >= ap_uint<256>(PRIME_254)) r = r2;
    
//     ap_uint<256> r3 = r - ap_uint<256>(PRIME_254);
//     #pragma HLS BIND_OP variable=r3 op=sub impl=fabric
    
//     if (r >= ap_uint<256>(PRIME_254)) r = r3;
    
//     return data_t(r);
// }

// data_t fp254_mul(data_t x1, data_t x2) {
//     #pragma HLS INLINE OFF
//     ap_uint<256> a = x1;
//     ap_uint<256> b = x2;
//     ap_uint<256> res = 0;
//     for (int i = 0; i < 256; i++) {
//         #pragma HLS PIPELINE II=1
//         if (b[0] == 1) {
//             ap_uint<257> sum = ap_uint<257>(res) + ap_uint<257>(a);
//             if (sum >= ap_uint<257>(PRIME_254)) {
//                 res = sum - ap_uint<257>(PRIME_254);
//             } else {
//                 res = sum;
//             }
//         }
//         ap_uint<257> a_shl = ap_uint<257>(a) << 1;
//         if (a_shl >= ap_uint<257>(PRIME_254)) {
//             a = a_shl - ap_uint<257>(PRIME_254);
//         } else {
//             a = a_shl;
//         }
//         b >>= 1;
//     }   
//     return data_t(res);
// }

ap_uint<512> mul_256(data_t x1, data_t x2){
    #pragma HLS INLINE OFF
    return x1 * x2;
}
data_t fp254_mul(data_t x1, data_t x2) {
    #pragma HLS INLINE OFF
    //#pragma HLS ALLOCATION operation instances=mul limit=1
    //#pragma HLS ALLOCATION function instances = mul_256 limit = 2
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