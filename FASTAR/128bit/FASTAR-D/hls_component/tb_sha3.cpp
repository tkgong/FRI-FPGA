#include <iostream>
#include <iomanip>
#include "ap_int.h"
#include "sha3.h"
// =========================================================
// HELPER: Print State
// =========================================================
void print_state(ap_uint<64> state[25]) {
    for(int i=0; i<5; i++) {
        for(int j=0; j<5; j++) {
            std::cout << std::hex << std::setw(16) << std::setfill('0') 
                      << state[i + 5*j] << " ";
        }
        std::cout << std::endl;
    }
    std::cout << std::dec;
}

// =========================================================
// MAIN TESTBENCH
// =========================================================
int main() {
    std::cout << ">> STARTING VERIFICATION..." << std::endl;

    // 1. Setup Data
    ap_uint<64> state_gold[25];
    ap_uint<64> state_dut[25]; // DUT = Device Under Test (v2)

    // 2. Initialize with Random Data
    // We use a fixed seed for reproducibility
    srand(42); 

    for (int i = 0; i < 25; i++) {
        // Create 64-bit random numbers
        unsigned long long low = rand();
        unsigned long long high = rand();
        ap_uint<64> val = (ap_uint<64>)(high << 32) | low;
        
        state_gold[i] = val;
        state_dut[i]  = val;
    }

    std::cout << ">> INPUT STATE INITIALIZED." << std::endl;

    // 3. Run Original (Golden Reference)
    KECCAK_f(state_gold);

    // 4. Run New Version (DUT)
    KECCAK_f_v2(state_dut);

    // 5. Compare Results
    int errors = 0;
    for (int i = 0; i < 25; i++) {
        if (state_gold[i] != state_dut[i]) {
            std::cout << "[ERROR] Mismatch at index " << i << std::endl;
            std::cout << "  Expected: " << std::hex << state_gold[i] << std::endl;
            std::cout << "  Actual:   " << std::hex << state_dut[i] << std::endl;
            errors++;
        }
    }

    // 6. Final Report
    if (errors == 0) {
        std::cout << "-------------------------------------------------" << std::endl;
        std::cout << "   PASS: KECCAK_f_v2 MATCHES ORIGINAL EXACTLY    " << std::endl;
        std::cout << "-------------------------------------------------" << std::endl;
        return 0;
    } else {
        std::cout << "-------------------------------------------------" << std::endl;
        std::cout << "   FAIL: FOUND " << errors << " MISMATCHES" << std::endl;
        std::cout << "-------------------------------------------------" << std::endl;
        return 1;
    }
}