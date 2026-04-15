#include "ap_int.h"
#include "defs.h"
#include <hls_stream.h>
#include "eval.h"
#include "math.h"
int bit_reverse(int x, int bits) {
    #pragma HLS INLINE
    int result = 0;
    for (int i = 0; i < bits; i++) {
        result = (result << 1) | (x & 1);
        x >>= 1;
    }
    return result;
}

void butterfly_dif(
    data_t a_in,
    data_t b_in,
    data_t twiddle,
    data_t& a_out,
    data_t& b_out
) {
#pragma HLS INLINE
    a_out = fp254_add(a_in, b_in);
    data_t diff = fp254_sub(a_in, b_in);
    b_out = fp254_mul(diff, twiddle);
}

template<int STAGE, int N>
void ntt_stage_radix2(
    const data_t twiddles[N/2],
    data_t in[N],
    data_t out[N]
){
    #pragma HLS INLINE
    constexpr int HALF = N >> (STAGE+1);
    constexpr int NUM_GROUPS = 1<<STAGE;
    constexpr int TW_STRIDE = 1<<STAGE;
    constexpr int GROUP_SIZE = N/NUM_GROUPS;

    data_t tw_local[HALF];

    for(int i = 0; i < HALF; i++){
        #pragma HLS PIPELINE II=1
        tw_local[i] = twiddles[i*TW_STRIDE];
    }

    for (int g = 0; g < NUM_GROUPS; g++) {
        int base_idx = g * GROUP_SIZE;
        for (int i = 0; i < HALF; i++) {
            #pragma HLS PIPELINE OFF
            int idx_a = base_idx + i;
            int idx_b = base_idx + i + HALF;
            data_t a_out, b_out;
            butterfly_dif(in[idx_a], in[idx_b], tw_local[i], a_out, b_out);
            out[idx_a] = a_out;
            out[idx_b] = b_out;
        }
    }
}

void ntt_N1(
    const data_t twiddles[N1/2],
    data_t in[N1],
    data_t out[N1]
){
    #pragma HLS INLINE OFF
    data_t buf0[N1];
    data_t buf1[N1];
    ntt_stage_radix2<0,N1>(twiddles, in, buf0);
    ntt_stage_radix2<1,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<2,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<3,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<4,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<5,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<6,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<7,N1>(twiddles, buf0, buf1);
    ntt_stage_radix2<8,N1>(twiddles, buf1, buf0);
    ntt_stage_radix2<9,N1>(twiddles, buf0, out);
}

void ntt_N2(
    const data_t twiddles[N2/2],
    data_t in[N2],
    data_t out[N2]
){
    #pragma HLS INLINE OFF
    data_t buf0[N2];
    data_t buf1[N2];
    ntt_stage_radix2<0,N2>(twiddles, in, buf0);
    ntt_stage_radix2<1,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<2,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<3,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<4,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<5,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<6,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<7,N2>(twiddles, buf0, buf1);
    ntt_stage_radix2<8,N2>(twiddles, buf1, buf0);
    ntt_stage_radix2<9,N2>(twiddles, buf0, out);
}

// =========================================================================
// 128-bit DDR helpers for 256-bit data_t
// base = word offset into mem_ddr (units of ap_uint<128>)
// elem_idx = which 256-bit element within that region
// =========================================================================
data_t load_ddr(ap_uint<128>* mem_ddr, int base, int elem_idx) {
#pragma HLS INLINE OFF
    data_t v;
    v.range(127,   0) = mem_ddr[base + 2 * elem_idx];
    v.range(255, 128) = mem_ddr[base + 2 * elem_idx + 1];
    return v;
}

void store_ddr(ap_uint<128>* mem_ddr, int base, int elem_idx, const data_t& v) {
#pragma HLS INLINE OFF 
    mem_ddr[base + 2 * elem_idx]     = v.range(127, 0);
    mem_ddr[base + 2 * elem_idx + 1] = v.range(255, 128);
}

#define BATCH_SIZE 128

void ntt(
    ap_uint<128> *mem_ddr,
    // All offsets in units of ap_uint<128> WORDS.
    // Element i in a region starts at word base + 2*i.
    int twid_base,
    int inter_base,
    int evals_base,
    const data_t twiddles_N1[N1/2],
    const data_t twiddles_N2[N2/2],
    hls::stream<data_t> &coef
){
    #pragma HLS INTERFACE m_axi port=mem_ddr bundle=gmem offset=slave latency=100

    // =====================================================================
    // LOOP 1: COLUMN NTT + TILED TRANSPOSE WRITE
    // =====================================================================
    column_ntt: for(int i_base = 0; i_base < N2; i_base += BATCH_SIZE) {

        data_t batch_buf[N1][BATCH_SIZE];
        #pragma HLS BIND_STORAGE variable=batch_buf type=ram_2p
        #pragma HLS ARRAY_PARTITION variable=batch_buf dim=2 complete

        fill_batch: for(int ii = 0; ii < BATCH_SIZE; ii++) {
            if (i_base + ii < N2) {
                data_t col_in[N1];
                data_t col_out[N1];

                for(int j = 0; j < N1; j++) {
                    #pragma HLS PIPELINE II=1
                    col_in[j] = coef.read();
                }

                ntt_N1(twiddles_N1, col_in, col_out);

                for(int k0 = 0; k0 < N1; k0++){
                    #pragma HLS PIPELINE II=1
                    int br_k0 = bit_reverse(k0, LOG_N1);
                    batch_buf[k0][ii] = col_out[br_k0];
                }
            }
        }

        // Flush batch to DDR: element [k0][ii] -> inter[k0*N2 + (i_base+ii)]
        flush_batch: for(int k0 = 0; k0 < N1; k0++) {
            for(int ii = 0; ii < BATCH_SIZE; ii++) {
                #pragma HLS PIPELINE
                if (i_base + ii < N2) {
                    int elem_idx = k0 * N2 + (i_base + ii);
                    store_ddr(mem_ddr, inter_base, elem_idx, batch_buf[k0][ii]);
                }
            }
        }
    }

    // =====================================================================
    // LOOP 2: TWIDDLE MULTIPLY
    // =====================================================================
    twiddle_mult_outer: for(int k0 = 0; k0 < N1; k0++){

        data_t data_cache[N2];
        data_t twid_cache[N2];
        #pragma HLS BIND_STORAGE variable=data_cache type=ram_2p
        #pragma HLS BIND_STORAGE variable=twid_cache type=ram_2p

        read_data: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE
            int elem_idx = k0 * N2 + n0;
            data_cache[n0] = load_ddr(mem_ddr, inter_base, elem_idx);
        }

        read_twid: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE
            int elem_idx = k0 * N2 + n0;
            twid_cache[n0] = load_ddr(mem_ddr, twid_base, elem_idx);
        }

        compute_phase: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE II=1
            data_cache[n0] = fp254_mul(data_cache[n0], twid_cache[n0]);
        }

        write_phase: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE
            int elem_idx = k0 * N2 + n0;
            store_ddr(mem_ddr, inter_base, elem_idx, data_cache[n0]);
        }
    }

    // =====================================================================
    // LOOP 3: ROW NTT
    // =====================================================================
    row_ntt: for(int k0 = 0; k0 < N1; k0++){

        data_t row_buf[N2];
        #pragma HLS BIND_STORAGE variable=row_buf type=ram_2p

        read_row: for(int n0 = 0; n0 < N2; n0++){
            #pragma HLS PIPELINE
            int elem_idx = k0 * N2 + n0;
            row_buf[n0] = load_ddr(mem_ddr, inter_base, elem_idx);
        }

        data_t row_out[N2];
        ntt_N2(twiddles_N2, row_buf, row_out);

        write_row: for(int k1 = 0; k1 < N2; k1++){
            #pragma HLS PIPELINE
            int br_k1 = bit_reverse(k1, LOG_N2);
            int elem_idx = k0 * N2 + k1;
            store_ddr(mem_ddr, evals_base, elem_idx, row_out[br_k1]);
        }
    }
}