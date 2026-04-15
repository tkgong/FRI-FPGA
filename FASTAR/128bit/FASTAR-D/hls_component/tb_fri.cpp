#include "defs.h"
#include "merkle.h"
#include "eval.h"
#include "fiat_shamir.h"
#include "ap_int.h"
#include "fold.h"
#include <hls_stream.h>
#include <iostream>
#include <vector>
#include "fri_top.h"
int main() {
    std::cout << "Starting FRI Top Testbench..." << std::endl;

    // 1. Allocate Memory for DDR Simulation
    // Using std::vector to ensure heap allocation for large arrays, preventing stack overflow
    std::vector<ap_uint<128>> evals_ddr(DOMAIN_SIZE * 2);
    std::vector<ap_uint<256>> nodes_ddr(DOMAIN_SIZE * 4);

    // 2. Prepare Inputs (Dummy Data)
    // Twiddles and Offsets
    // Note: static to keep them off the stack
    static ap_uint<128> twiddles_N[DOMAIN_SIZE];
    static ap_uint<128> twiddles_N1[N1/2];
    static ap_uint<128> twiddles_N2[N2/2];
    static ap_uint<128> inv_offsets[DOMAIN_SIZE];

    for(int i = 0; i < DOMAIN_SIZE; i++) {
        twiddles_N[i] = i;
        inv_offsets[i] = i * 2;
    }
    for(int i = 0; i < N1/2; i++) twiddles_N1[i] = i;
    for(int i = 0; i < N2/2; i++) twiddles_N2[i] = i;

    // Streams
    hls::stream<ap_uint<128>> coef("coef_stream");
    hls::stream<ap_uint<256>> roots("roots_stream");
    hls::stream<ap_uint<128>> remainder("remainder_stream");
    hls::stream<ap_uint<128>> proof_evals("proof_evals_stream");
    hls::stream<ap_uint<256>> proof_paths("proof_paths_stream");

    // Fill Coefficient Stream
    // Assuming input size is DOMAIN_SIZE (or whatever NTT expects)
    std::cout << "Feeding coefficients..." << std::endl;
    for (int i = 0; i < DOMAIN_SIZE; i++) {
        coef.write(ap_uint<128>(i));
    }

    // 3. Call Top Function
    std::cout << "Calling fri_top..." << std::endl;
    fri_top(
        twiddles_N,
        twiddles_N1,
        twiddles_N2,
        inv_offsets,
        coef,
        roots,
        remainder,
        proof_evals,
        proof_paths,
        evals_ddr.data(), // Pass pointer to vector data
        nodes_ddr.data()  // Pass pointer to vector data
    );

    // 4. Drain Outputs to complete simulation
    // Since result values aren't important, we just count them to ensure throughput
    int roots_count = 0;
    while(!roots.empty()) {
        roots.read();
        roots_count++;
    }

    int rem_count = 0;
    while(!remainder.empty()) {
        remainder.read();
        rem_count++;
    }

    int evals_count = 0;
    while(!proof_evals.empty()) {
        proof_evals.read();
        evals_count++;
    }

    int paths_count = 0;
    while(!proof_paths.empty()) {
        proof_paths.read();
        paths_count++;
    }

    std::cout << "Simulation Complete." << std::endl;
    std::cout << "Roots generated: " << roots_count << std::endl;
    std::cout << "Remainder elements: " << rem_count << std::endl;
    std::cout << "Proof evals: " << evals_count << std::endl;
    std::cout << "Proof paths: " << paths_count << std::endl;

    // Basic sanity check to ensure the DUT actually did something
    if (roots_count == 0 || evals_count == 0) {
        std::cerr << "ERROR: No output generated!" << std::endl;
        return 1;
    }

    return 0;
}