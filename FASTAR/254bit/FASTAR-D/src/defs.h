#include "ap_int.h"
#include <hls_stream.h>
// =========================================================
// 1. DEFINITIONS
// =========================================================
#define LOG_BLOWUP_FACTOR 0
#define BLOWUP_FACTOR (1<<LOG_BLOWUP_FACTOR)
#define LOG_POLY_DEGREE 17
#define POLY_DEGREE (1<<LOG_POLY_DEGREE)
#define LOG_DOMAIN_SIZE (LOG_BLOWUP_FACTOR + LOG_POLY_DEGREE)

#define LOG_REMAINDER_SIZE 5
#define LOG_REMAINDER_DOMAIN (LOG_BLOWUP_FACTOR+LOG_REMAINDER_SIZE)
#define REMAINDER_SIZE (1 << LOG_REMAINDER_SIZE)
#define REMAINDER_DOMAIN (1<<LOG_REMAINDER_DOMAIN)

#define NUM_ROUNDS 12
#define DOMAIN_SIZE (1<<LOG_DOMAIN_SIZE)
#define TREE_MAX_NODES (2*DOMAIN_SIZE-1)

#define LOG_MEM_BANK 2
#define MEM_BANKS (1<<LOG_MEM_BANK)

#define LOG_TEST_SIZE 10
#define TEST_DOMAIN (1<<LOG_TEST_SIZE)

#define LOG_N1 9
#define LOG_N2 8
#define N1 (1<<LOG_N1)
#define N2 (1<<LOG_N2)

#define MERKLE_DEPTH LOG_DOMAIN_SIZE
#define FOLDING_FACTOR 2
#define NUM_QUERIES 50

extern const ap_uint<128> PRIME_128;
extern const ap_uint<254> PRIME_254;
extern const ap_uint<255> BN254_MU;
typedef ap_uint<256> data_t;