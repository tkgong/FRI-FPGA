// ============================================================================
// Testbench for 1024-Point NTT
// Tests against naive polynomial evaluation: P(omega^i) for i = 0..N-1
// Prime: p = 2^128 - 45 * 2^40 + 1
// ============================================================================

#include <iostream>
#include <iomanip>
#include "ntt.h"
#include "math.h"
#include <hls_stream.h>
#include "ap_int.h"

constexpr int N = 1024;
constexpr int LOG_N = 10;

// Prime: p = 2^128 - 45 * 2^40 + 1
const ap_uint<128> PRIME = ap_uint<128>("340282366920938463463374557953744961537");

// Two-adicity = 40
// TWO_ADIC_ROOT = 23953097886125630542083529559205016746
const ap_uint<128> TWO_ADIC_ROOT = ap_uint<128>("23953097886125630542083529559205016746");

// ============================================================================
// fp128_pow: Modular exponentiation (square-and-multiply)
// ============================================================================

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

// ============================================================================
// Helper: Compute omega_N (N-th root of unity)
// omega_N = TWO_ADIC_ROOT^(2^40 / N)
// ============================================================================

ap_uint<128> get_omega_n() {
    // For N=1024: exp = 2^40 / 1024 = 2^30
    ap_uint<128> exp = ap_uint<128>(1) << (40 - LOG_N);
    return fp128_pow(TWO_ADIC_ROOT, exp);
}

// ============================================================================
// Reference: Naive polynomial evaluation P(x) = sum(coeff[i] * x^i)
// ============================================================================

ap_uint<128> poly_eval(const ap_uint<128> coeffs[N], ap_uint<128> x) {
    ap_uint<128> result = 0;
    ap_uint<128> x_pow = 1;
    
    for (int i = 0; i < N; i++) {
        ap_uint<128> term = fp128_mul(coeffs[i], x_pow);
        result = fp128_add(result, term);
        x_pow = fp128_mul(x_pow, x);
    }
    return result;
}

// ============================================================================
// Bit-reverse index
// ============================================================================

int bit_reverse_idx(int x, int bits) {
    int result = 0;
    for (int i = 0; i < bits; i++) {
        result = (result << 1) | (x & 1);
        x >>= 1;
    }
    return result;
}

// ============================================================================
// Main Testbench
// ============================================================================

int main() {
    std::cout << "===== 1024-Point NTT Testbench =====" << std::endl;
    std::cout << "Testing against naive polynomial evaluation" << std::endl;
    
    // ---------------- Compute omega and twiddles ----------------
    ap_uint<128> omega = get_omega_n();
    std::cout << "\nomega_1024 = " << omega << std::endl;
    
    // Twiddles: omega^0, omega^1, ..., omega^511
    ap_uint<128> twiddles[512];
    ap_uint<128> omega_pow = 1;
    for (int i = 0; i < 512; i++) {
        twiddles[i] = omega_pow;
        omega_pow = fp128_mul(omega_pow, omega);
    }
    std::cout << "Twiddles computed (512 values)" << std::endl;
    
    // ---------------- Test Input (polynomial coefficients) ----------------
    ap_uint<128> coeffs[N];
    std::cout << "\nGenerating input coefficients: coeffs[i] = i + 1" << std::endl;
    for (int i = 0; i < N; i++) {
        coeffs[i] = i + 1;  // P(x) = 1 + 2x + 3x^2 + ... + 1024x^1023
    }
    
    // ---------------- Reference: Naive evaluation at omega^i ----------------
    ap_uint<128> ref_output[N];
    std::cout << "\nComputing reference (naive poly eval)... this may take a while" << std::endl;
    omega_pow = 1;
    for (int i = 0; i < N; i++) {
        ref_output[i] = poly_eval(coeffs, omega_pow);
        omega_pow = fp128_mul(omega_pow, omega);
        if ((i + 1) % 128 == 0) {
            std::cout << "  Reference progress: " << (i + 1) << "/" << N << std::endl;
        }
    }
    std::cout << "Reference computation complete" << std::endl;
    
    // ---------------- Run DUT: ntt_top ----------------
    hls::stream<ap_uint<128>> in_stream;
    hls::stream<ap_uint<128>> out_stream;
    
    // Feed input coefficients
    for (int i = 0; i < N; i++) {
        in_stream.write(coeffs[i]);
    }
    
    std::cout << "\nRunning DUT..." << std::endl;
    ntt_1024(twiddles, in_stream, out_stream);
    std::cout << "DUT complete" << std::endl;
    
    // Collect DUT output
    ap_uint<128> dut_output[N];
    for (int i = 0; i < N; i++) {
        dut_output[i] = out_stream.read();
    }
    
    // ---------------- Compare Results ----------------
    std::cout << "\n===== Comparison =====" << std::endl;
    
    int errors = 0;
    int first_errors_to_show = 10;
    
    // DIF NTT produces bit-reversed output
    for (int i = 0; i < N; i++) {
        int br_idx = bit_reverse_idx(i, LOG_N);
        bool match = (dut_output[i] == ref_output[br_idx]);
        if (!match) {
            if (errors < first_errors_to_show) {
                std::cout << "MISMATCH at output[" << i << "] (expects ref[" << br_idx << "]):" << std::endl;
                std::cout << "  DUT: " << dut_output[i] << std::endl;
                std::cout << "  REF: " << ref_output[br_idx] << std::endl;
            }
            errors++;
        }
    }
    
    // Show some passing cases for sanity
    if (errors == 0) {
        std::cout << "Sample outputs (first 8):" << std::endl;
        std::cout << std::setw(6) << "Out" << " | " 
                  << std::setw(6) << "BR Idx" << " | "
                  << std::setw(40) << "DUT Output" << " | "
                  << "Ref Output" << std::endl;
        std::cout << "-------+--------+------------------------------------------+------------------------------------------" << std::endl;
        for (int i = 0; i < 8; i++) {
            int br_idx = bit_reverse_idx(i, LOG_N);
            std::cout << std::setw(6) << i << " | " 
                      << std::setw(6) << br_idx << " | "
                      << std::setw(40) << dut_output[i] << " | "
                      << ref_output[br_idx] << std::endl;
        }
    }
    
    // ---------------- Summary ----------------
    std::cout << "\n===== Summary =====" << std::endl;
    std::cout << "Total points tested: " << N << std::endl;
    if (errors == 0) {
        std::cout << "ALL TESTS PASSED!" << std::endl;
        return 0;
    } else {
        std::cout << "FAILED with " << errors << " errors" << std::endl;
        if (errors > first_errors_to_show) {
            std::cout << "(Only first " << first_errors_to_show << " errors shown)" << std::endl;
        }
        return 1;
    }
}