#include <iostream>
#include <iomanip>
#include "ap_int.h"
#include "math.h" 
#include <hls_stream.h> // Added for hls::stream

// ==========================================================================
// 1. HELPER: PERMUTE NATURAL INPUT -> COLUMN ORDER STREAM
// ==========================================================================
// This pushes data into the hls::stream in the specific column-major order
// required by the hardware kernel.
void permute_to_stream(const ap_uint<128> natural_in[], hls::stream<ap_uint<128>> &out_stream, int num_cols, int col_height) {
    // Iterate over columns (Groups)
    for (int c = 0; c < num_cols; c++) {           
        // Iterate down the column (Stride)
        for (int r = 0; r < col_height; r++) {     
            int original_idx = r * num_cols + c;
            out_stream.write(natural_in[original_idx]);
        }
    }
}

unsigned int bit_reverse(unsigned int x, int bits) {
    unsigned int n = 0;
    for (int i = 0; i < bits; i++) {
        n <<= 1; n |= (x & 1); x >>= 1;
    }
    return n;
}

// ==========================================================================
// 2. LOCAL NTT IMPLEMENTATION
// ==========================================================================
static void butterfly_dif_local(ap_uint<128> a_in, ap_uint<128> b_in, ap_uint<128> twiddle, ap_uint<128>& a_out, ap_uint<128>& b_out) {
    a_out = fp128_add(a_in, b_in);
    ap_uint<128> diff = fp128_sub(a_in, b_in);
    b_out = fp128_mul(diff, twiddle);
}

template<int STAGE, int N> 
void ntt_stage_local(const ap_uint<128> twiddles[N/2], ap_uint<128> in[N], ap_uint<128> out[N]){
    const int HALF = N >> (STAGE+1);
    const int NUM_GROUPS = 1<<STAGE;
    const int TW_STRIDE = 1<<STAGE;
    const int GROUP_SIZE = N/NUM_GROUPS;

    for (int g = 0; g < NUM_GROUPS; g++) { 
        int base_idx = g * GROUP_SIZE;
        for (int i = 0; i < HALF; i++) {
            ap_uint<128> tw = twiddles[i * TW_STRIDE];
            ap_uint<128> a = in[base_idx + i];
            ap_uint<128> b = in[base_idx + i + HALF];
            ap_uint<128> a_out, b_out;
            butterfly_dif_local(a, b, tw, a_out, b_out);
            out[base_idx + i] = a_out;
            out[base_idx + i + HALF] = b_out;
        }
    }
}

void NTT_16_local(const ap_uint<128> twiddles[8], ap_uint<128> in[16], ap_uint<128> out[16]){
    ap_uint<128> buf0[16], buf1[16];
    ntt_stage_local<0,16>(twiddles, in, buf0);
    ntt_stage_local<1,16>(twiddles, buf0, buf1);
    ntt_stage_local<2,16>(twiddles, buf1, buf0);
    ntt_stage_local<3,16>(twiddles, buf0, out);
}

void NTT_8_local(const ap_uint<128> twiddles[4], ap_uint<128> in[8], ap_uint<128> out[8]){
    ap_uint<128> buf0[8], buf1[8];
    ntt_stage_local<0,8>(twiddles, in, buf0);
    ntt_stage_local<1,8>(twiddles, buf0, buf1);
    ntt_stage_local<2,8>(twiddles, buf1, out);
}

// ==========================================================================
// 3. KERNEL: 256 -> 16 x 16 (Using hls::stream)
// ==========================================================================
void run_fri_decomposition_256(
    const ap_uint<128> twiddles_N[256], 
    const ap_uint<128> twiddles_small[8], 
    hls::stream<ap_uint<128>> &in_stream, // CHANGED TO STREAM
    ap_uint<128> eval_out[256]
) {
    const int N_SMALL = 16;       
    const int N_GROUPS = 16;      
    const int LOG_N_SMALL = 4;
    ap_uint<128> buf[256];

    // STEP 1: COLUMN NTT
    for(int i = 0; i < N_GROUPS; i++){
        ap_uint<128> col_in[16];
        ap_uint<128> col_out[16];

        // Read linearly from stream (Hardware behavior)
        for(int j = 0; j < N_SMALL; j++){
            col_in[j] = in_stream.read(); 
        }

        NTT_16_local(twiddles_small, col_in, col_out);

        // Store + Unscramble
        for(int k0 = 0; k0 < N_SMALL; k0++){
            int br_k0 = bit_reverse(k0, LOG_N_SMALL);
            buf[k0 * N_GROUPS + i] = col_out[br_k0];
        }
    }

    // STEP 2: TWIDDLE MULTIPLICATION
    for(int k0 = 0; k0 < N_SMALL; k0++){
        for(int n0 = 0; n0 < N_GROUPS; n0++){
            int idx = k0 * N_GROUPS + n0;
            int tw_idx = k0 * n0; 
            buf[idx] = fp128_mul(buf[idx], twiddles_N[tw_idx]);
        }
    }

    // STEP 3: ROW NTT
    for(int k0 = 0; k0 < N_SMALL; k0++){
        ap_uint<128> row_in[16];
        ap_uint<128> row_out[16];
        
        for(int n0 = 0; n0 < N_GROUPS; n0++){
            row_in[n0] = buf[k0 * N_GROUPS + n0];
        }
        NTT_16_local(twiddles_small, row_in, row_out);
        
        for(int k1 = 0; k1 < N_GROUPS; k1++){
            int br_k1 = bit_reverse(k1, LOG_N_SMALL);
            eval_out[k1 * N_SMALL + k0] = row_out[br_k1];
        }
    }
}

// ==========================================================================
// 4. KERNEL: 128 -> 16 x 8 (Using hls::stream)
// ==========================================================================
void run_fri_decomposition_128(
    const ap_uint<128> twiddles_N[128],    
    const ap_uint<128> twiddles_16[8],     
    const ap_uint<128> twiddles_8[4],      
    hls::stream<ap_uint<128>> &in_stream, // CHANGED TO STREAM
    ap_uint<128> eval_out[128]
) {
    const int N_COL = 16;      // Height
    const int N_ROW = 8;       // Width
    const int LOG_N_COL = 4;
    const int LOG_N_ROW = 3;
    ap_uint<128> buf[128];

    // STEP 1: 8 Instances of NTT_16 (Columns)
    for(int i = 0; i < N_ROW; i++){ 
        ap_uint<128> col_in[16];
        ap_uint<128> col_out[16];

        // Read linearly from stream
        for(int j = 0; j < N_COL; j++){
            col_in[j] = in_stream.read(); 
        }

        NTT_16_local(twiddles_16, col_in, col_out);

        // Transpose Store
        for(int k_col = 0; k_col < N_COL; k_col++){
            int br_k = bit_reverse(k_col, LOG_N_COL);
            buf[k_col * N_ROW + i] = col_out[br_k];
        }
    }

    // STEP 2: Twiddle Multiplication
    for(int k_col = 0; k_col < N_COL; k_col++){
        for(int n_row = 0; n_row < N_ROW; n_row++){
            int idx = k_col * N_ROW + n_row;
            int tw_idx = k_col * n_row; 
            buf[idx] = fp128_mul(buf[idx], twiddles_N[tw_idx]);
        }
    }

    // STEP 3: 16 Instances of NTT_8 (Rows)
    for(int k_col = 0; k_col < N_COL; k_col++){
        ap_uint<128> row_in[8];
        ap_uint<128> row_out[8];
        
        for(int n_row = 0; n_row < N_ROW; n_row++){
            row_in[n_row] = buf[k_col * N_ROW + n_row];
        }
        NTT_8_local(twiddles_8, row_in, row_out);
        
        for(int k_row = 0; k_row < N_ROW; k_row++){
            int br_k = bit_reverse(k_row, LOG_N_ROW);
            eval_out[k_row * N_COL + k_col] = row_out[br_k];
        }
    }
}

// ==========================================================================
// 5. TESTBENCH MAIN
// ==========================================================================
const ap_uint<128> TWO_ADIC_ROOT_TB = ap_uint<128>("23953097886125630542083529559205016746"); 

ap_uint<128> fp128_pow_tb(ap_uint<128> base, ap_uint<128> exp) {
    ap_uint<128> result = 1;
    while (exp > 0) {
        if (exp & 1) result = fp128_mul(result, base);
        base = fp128_mul(base, base);
        exp >>= 1;
    }
    return result;
}

ap_uint<128> poly_eval_tb(const ap_uint<128> coeffs[], ap_uint<128> x, int n) {
    ap_uint<128> result = 0;
    ap_uint<128> x_pow = 1;
    for (int i = 0; i < n; i++) {
        ap_uint<128> term = fp128_mul(coeffs[i], x_pow);
        result = fp128_add(result, term);
        x_pow = fp128_mul(x_pow, x);
    }
    return result;
}

int main() {
    int total_errors = 0;

    // ------------------------------------------------------------
    // TEST CASE 1: 256 -> 16x16
    // ------------------------------------------------------------
    {
        std::cout << "\n=================================================" << std::endl;
        std::cout << " TEST CASE 1: FRI Decomposition (256 -> 16x16)" << std::endl;
        std::cout << "=================================================" << std::endl;
        
        const int TB_DOMAIN_256 = 256;
        const int TB_LOG_N_256 = 8;
        
        ap_uint<128> in_data[TB_DOMAIN_256], dut_out[TB_DOMAIN_256];
        hls::stream<ap_uint<128>> in_stream; // STREAM OBJECT
        ap_uint<128> twiddles_N[TB_DOMAIN_256], twiddles_small[8];

        for(int i=0; i<TB_DOMAIN_256; i++) in_data[i] = i;

        // *** LOAD STREAM IN COLUMN ORDER ***
        permute_to_stream(in_data, in_stream, 16, 16);

        // Twiddles
        ap_uint<128> w_256 = fp128_pow_tb(TWO_ADIC_ROOT_TB, ap_uint<128>(1) << (40 - TB_LOG_N_256));
        ap_uint<128> curr = 1;
        for(int i=0; i<TB_DOMAIN_256; i++) { twiddles_N[i] = curr; curr = fp128_mul(curr, w_256); }

        ap_uint<128> w_16 = fp128_pow_tb(w_256, 16);
        curr = 1;
        for(int i=0; i<8; i++) { twiddles_small[i] = curr; curr = fp128_mul(curr, w_16); }

        // Run Kernel
        run_fri_decomposition_256(twiddles_N, twiddles_small, in_stream, dut_out);

        int errors = 0;
        ap_uint<128> x_pow = 1;
        for(int k=0; k<TB_DOMAIN_256; k++) {
            ap_uint<128> golden = poly_eval_tb(in_data, x_pow, TB_DOMAIN_256);
            if(dut_out[k] != golden) {
                if(errors < 5) std::cout << "FAIL at k=" << k << " Exp: " << golden.to_string(16) << " Got: " << dut_out[k].to_string(16) << std::endl;
                errors++;
            }
            x_pow = fp128_mul(x_pow, w_256);
        }
        if(errors == 0) std::cout << "PASS: 256-point Decomposition Verified." << std::endl;
        else std::cout << "FAIL: " << errors << " mismatches." << std::endl;
        total_errors += errors;
    }

    // ------------------------------------------------------------
    // TEST CASE 2: 128 -> 16x8
    // ------------------------------------------------------------
    {
        std::cout << "\n=================================================" << std::endl;
        std::cout << " TEST CASE 2: FRI Decomposition (128 -> 16x8)" << std::endl;
        std::cout << "=================================================" << std::endl;
        
        const int TB_DOMAIN_128 = 128;
        const int TB_LOG_N_128 = 7;
        
        ap_uint<128> in_data[TB_DOMAIN_128], dut_out[TB_DOMAIN_128];
        hls::stream<ap_uint<128>> in_stream; // STREAM OBJECT
        ap_uint<128> twiddles_N[TB_DOMAIN_128], twiddles_16[8], twiddles_8[4];

        for(int i=0; i<TB_DOMAIN_128; i++) in_data[i] = i;

        // *** LOAD STREAM IN COLUMN ORDER ***
        // Groups (Num Cols) = 8, Height = 16
        permute_to_stream(in_data, in_stream, 8, 16);

        // Twiddles
        ap_uint<128> w_128 = fp128_pow_tb(TWO_ADIC_ROOT_TB, ap_uint<128>(1) << (40 - TB_LOG_N_128));
        ap_uint<128> curr = 1;
        for(int i=0; i<TB_DOMAIN_128; i++) { twiddles_N[i] = curr; curr = fp128_mul(curr, w_128); }

        ap_uint<128> w_16 = fp128_pow_tb(w_128, 8);
        curr = 1;
        for(int i=0; i<8; i++) { twiddles_16[i] = curr; curr = fp128_mul(curr, w_16); }

        ap_uint<128> w_8 = fp128_pow_tb(w_128, 16);
        curr = 1;
        for(int i=0; i<4; i++) { twiddles_8[i] = curr; curr = fp128_mul(curr, w_8); }

        // Run Kernel
        run_fri_decomposition_128(twiddles_N, twiddles_16, twiddles_8, in_stream, dut_out);

        int errors = 0;
        ap_uint<128> x_pow = 1;
        for(int k=0; k<TB_DOMAIN_128; k++) {
            ap_uint<128> golden = poly_eval_tb(in_data, x_pow, TB_DOMAIN_128);
            if(dut_out[k] != golden) {
                if(errors < 5) std::cout << "FAIL at k=" << k << " Exp: " << golden.to_string(16) << " Got: " << dut_out[k].to_string(16) << std::endl;
                errors++;
            }
            x_pow = fp128_mul(x_pow, w_128);
        }
        if(errors == 0) std::cout << "PASS: 128-point Decomposition Verified." << std::endl;
        else std::cout << "FAIL: " << errors << " mismatches." << std::endl;
        total_errors += errors;
    }

    if(total_errors == 0) return 0;
    else return 1;
}