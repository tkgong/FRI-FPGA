#include <iostream>
#include <iomanip>
#include "ntt.h"
#include "math.h"
#include <hls_stream.h>
#include "ap_int.h"

constexpr int N = 16;
constexpr int LOG_N = 4;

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

ap_uint<128> get_omega_n(int n, int log_n) {
    // For N=16: exp = 2^40 / 16 = 2^36
    ap_uint<128> exp = ap_uint<128>(1) << (40 - log_n);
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
    std::cout << "===== 16-Point NTT Testbench =====" << std::endl;
    std::cout << "Testing against naive polynomial evaluation" << std::endl;
    
    // ---------------- Compute omega and twiddles ----------------
    ap_uint<128> omega_16 = get_omega_n(16, 4);
    ap_uint<128> omega_4 = fp128_pow(omega_16, 4);  // omega_4 = omega_16^4
    
    std::cout << "\nomega_16 = " << omega_16 << std::endl;
    std::cout << "omega_4  = " << omega_4 << std::endl;
    
    // Twiddles for 4-point NTT: omega_4^0, omega_4^1
    ap_uint<128> twiddles_4[2];
    twiddles_4[0] = 1;  // omega_4^0
    twiddles_4[1] = omega_4;  // omega_4^1
    
    // Twiddles for 16-point: omega_16^0 through omega_16^15
    ap_uint<128> twiddles_16[16];
    ap_uint<128> omega_pow = 1;
    for (int i = 0; i < 16; i++) {
        twiddles_16[i] = omega_pow;
        omega_pow = fp128_mul(omega_pow, omega_16);
    }
    std::cout << "Twiddles computed" << std::endl;
    
    // ---------------- Test Input (polynomial coefficients) ----------------
    ap_uint<128> coeffs[N];
    std::cout << "\nGenerating input coefficients: coeffs[i] = i + 1" << std::endl;
    for (int i = 0; i < N; i++) {
        coeffs[i] = i + 1;  // P(x) = 1 + 2x + 3x^2 + ... + 16x^15
    }
    
    // ---------------- Reference: Naive evaluation at omega^i ----------------
    ap_uint<128> ref_output[N];
    std::cout << "\nComputing reference (naive poly eval)..." << std::endl;
    omega_pow = 1;
    for (int i = 0; i < N; i++) {
        ref_output[i] = poly_eval(coeffs, omega_pow);
        omega_pow = fp128_mul(omega_pow, omega_16);
    }
    std::cout << "Reference computation complete" << std::endl;
    
    // ---------------- Run DUT: ntt_16 ----------------
    hls::stream<ap_uint<128>> in_stream;
    hls::stream<ap_uint<128>> out_stream;
    
    // Feed input coefficients
    for (int i = 0; i < N; i++) {
        in_stream.write(coeffs[i]);
    }
    
    std::cout << "\nRunning DUT..." << std::endl;
    ntt_16(twiddles_4, twiddles_16, in_stream, out_stream);
    std::cout << "DUT complete" << std::endl;
    
    // Collect DUT output
    ap_uint<128> dut_output[N];
    for (int i = 0; i < N; i++) {
        dut_output[i] = out_stream.read();
    }
    
    // ---------------- Compare Results ----------------
    std::cout << "\n===== Comparison =====" << std::endl;
    
    int errors = 0;
    
    // Check if output matches reference (may be bit-reversed or natural order depending on implementation)
    // First try natural order
    bool natural_order = true;
    for (int i = 0; i < N; i++) {
        if (dut_output[i] != ref_output[i]) {
            natural_order = false;
            break;
        }
    }
    
    if (natural_order) {
        std::cout << "Output is in NATURAL ORDER" << std::endl;
        for (int i = 0; i < N; i++) {
            bool match = (dut_output[i] == ref_output[i]);
            if (!match) {
                std::cout << "MISMATCH at output[" << i << "]:" << std::endl;
                std::cout << "  DUT: " << dut_output[i] << std::endl;
                std::cout << "  REF: " << ref_output[i] << std::endl;
                errors++;
            }
        }
    } else {
        // Try bit-reversed order
        std::cout << "Checking BIT-REVERSED ORDER" << std::endl;
        for (int i = 0; i < N; i++) {
            int br_idx = bit_reverse_idx(i, LOG_N);
            bool match = (dut_output[i] == ref_output[br_idx]);
            if (!match) {
                std::cout << "MISMATCH at output[" << i << "] (expects ref[" << br_idx << "]):" << std::endl;
                std::cout << "  DUT: " << dut_output[i] << std::endl;
                std::cout << "  REF: " << ref_output[br_idx] << std::endl;
                errors++;
            }
        }
    }
    
    // Show all outputs for small size
    if (errors == 0) {
        std::cout << "\nAll outputs:" << std::endl;
        std::cout << std::setw(6) << "Index" << " | " 
                  << std::setw(40) << "DUT Output" << " | "
                  << "Ref Output" << std::endl;
        std::cout << "-------+------------------------------------------+------------------------------------------" << std::endl;
        for (int i = 0; i < N; i++) {
            int compare_idx = natural_order ? i : bit_reverse_idx(i, LOG_N);
            std::cout << std::setw(6) << i << " | " 
                      << std::setw(40) << dut_output[i] << " | "
                      << ref_output[compare_idx] << std::endl;
        }
    }
    
    // ---------------- Summary ----------------
    std::cout << "\n===== Summary =====" << std::endl;
    std::cout << "Total points tested: " << N << std::endl;
    if (errors == 0) {
        std::cout << "✓ ALL TESTS PASSED!" << std::endl;
        return 0;
    } else {
        std::cout << "✗ FAILED with " << errors << " errors" << std::endl;
        return 1;
    }
}