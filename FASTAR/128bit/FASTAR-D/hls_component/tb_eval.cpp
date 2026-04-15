#include <iostream>
#include <iomanip>
#include "ntt.h"   // Contains the ntt_N1 prototype
#include "math.h"  // Contains fp128_mul, fp128_add, etc.
#include "defs.h"  // Contains N1 definition
#include "ap_int.h"
#include "eval.h"  // Contains implementation if not separated

// ---------------------------------------------------------
// Constants
// ---------------------------------------------------------
// Prime: p = 2^128 - 45 * 2^40 + 1
const ap_uint<128> PRIME = ap_uint<128>("340282366920938463463374557953744961537");
// Two-adicity = 40
const ap_uint<128> TWO_ADIC_ROOT = ap_uint<128>("23953097886125630542083529559205016746");

// ---------------------------------------------------------
// Helper Functions for Golden Model
// ---------------------------------------------------------
ap_uint<128> fp128_pow(ap_uint<128> base, ap_uint<128> exp) {
    ap_uint<128> result = 1;
    while (exp > 0) {
        if (exp & 1) {
            result = fp128_mul(result, base);
        }
        base = fp128_mul(base, base);
        exp >>= 1;
    }
    return result;
}

ap_uint<128> get_omega_n(int log_n) {
    // We want the (2^log_n)-th root of unity.
    // The generator is a (2^40)-th root. We need to raise it by 2^(40 - log_n).
    ap_uint<128> exp = ap_uint<128>(1) << (40 - log_n);
    return fp128_pow(TWO_ADIC_ROOT, exp);
}

// Naive O(N) evaluation of polynomial P(x) at a single point x
ap_uint<128> poly_eval(const ap_uint<128> coeffs[], ap_uint<128> x, int n) {
    ap_uint<128> result = 0;
    ap_uint<128> x_pow = 1;
    for (int i = 0; i < n; i++) {
        ap_uint<128> term = fp128_mul(coeffs[i], x_pow);
        result = fp128_add(result, term);
        x_pow = fp128_mul(x_pow, x);
    }
    return result;
}

int bit_reverse_idx(int x, int bits) {
    int result = 0;
    for (int i = 0; i < bits; i++) {
        result = (result << 1) | (x & 1);
        x >>= 1;
    }
    return result;
}

// ---------------------------------------------------------
// Main Testbench
// ---------------------------------------------------------
int main() {
    // 1. Setup Parameters
    const int LOG_N = 10; // since N1 = 1024
    
    std::cout << "=============================================" << std::endl;
    std::cout << " Running NTT Testbench (N = " << N1 << ")" << std::endl;
    std::cout << "=============================================" << std::endl;

    // 2. Allocate Arrays
    // Note: Using ap_uint<128> to match updated HLS kernel signature
    ap_uint<128> input_data[N1];
    ap_uint<128> dut_output[N1];
    ap_uint<128> twiddles[N1/2];

    // 3. Initialize Data
    // Fill input with simple pattern: 0, 1, 2, ...
    for (int i = 0; i < N1; i++) {
        input_data[i] = i; 
    }

    // 4. Precompute Twiddle Factors for HLS
    // The hardware expects standard powers of omega: [w^0, w^1, ... w^(N/2-1)]
    ap_uint<128> omega = get_omega_n(LOG_N);
    ap_uint<128> current_tw = 1;
    
    for (int i = 0; i < N1/2; i++) {
        twiddles[i] = current_tw;
        current_tw = fp128_mul(current_tw, omega);
    }

    // 5. Run Hardware Kernel
    std::cout << "[INFO] Executing ntt_N1..." << std::endl;
    ntt_N1(twiddles, input_data, dut_output);
    std::cout << "[INFO] Execution complete." << std::endl;

    // 6. Verify Results
    std::cout << "[INFO] Verifying against Naive Polynomial Evaluation..." << std::endl;
    
    int error_count = 0;
    ap_uint<128> x_pow = 1; // This tracks omega^k

    for (int k = 0; k < N1; k++) {
        // A. Golden Reference: Evaluate polynomial at x = omega^k
        ap_uint<128> golden_val = poly_eval(input_data, x_pow, N1);

        // B. DUT Result: Handle Bit-Reversal
        // The result for frequency k is at index bit_reverse(k)
        int dut_idx = bit_reverse_idx(k, LOG_N);
        ap_uint<128> hw_val = dut_output[dut_idx];

        // C. Compare
        if (hw_val != golden_val) {
            std::cout << "[FAIL] Mismatch at freq k=" << k << " (DUT index " << dut_idx << ")" << std::endl;
            std::cout << "       Expected: " << golden_val.to_string(16) << std::endl;
            std::cout << "       Got:      " << hw_val.to_string(16) << std::endl;
            error_count++;
            
            if (error_count >= 10) {
                std::cout << "[INFO] Stopping verification after 10 errors." << std::endl;
                break;
            }
        }

        // Prepare x for next iteration (x = omega^(k+1))
        x_pow = fp128_mul(x_pow, omega);
    }

    // 7. Final Status
    if (error_count == 0) {
        std::cout << "=============================================" << std::endl;
        std::cout << " TEST PASSED " << std::endl;
        std::cout << "=============================================" << std::endl;
        return 0;
    } else {
        std::cout << "=============================================" << std::endl;
        std::cout << " TEST FAILED with " << error_count << " errors." << std::endl;
        std::cout << "=============================================" << std::endl;
        return 1;
    }
}