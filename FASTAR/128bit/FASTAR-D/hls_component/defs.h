#include "ap_int.h"

// =========================================================
// 1. DEFINITIONS
// =========================================================
#define LOG_BLOWUP_FACTOR 0
#define BLOWUP_FACTOR (1<<LOG_BLOWUP_FACTOR)
#define LOG_POLY_DEGREE 20
#define POLY_DEGREE (1<<LOG_POLY_DEGREE)
#define LOG_DOMAIN_SIZE (LOG_BLOWUP_FACTOR + LOG_POLY_DEGREE)

#define LOG_REMAINDER_SIZE 7
#define LOG_REMAINDER_DOMAIN (LOG_BLOWUP_FACTOR+LOG_REMAINDER_SIZE)
#define REMAINDER_SIZE (1 << LOG_REMAINDER_SIZE)
#define REMAINDER_DOMAIN (1<<LOG_REMAINDER_DOMAIN)

#define NUM_ROUNDS 13
#define DOMAIN_SIZE (1<<LOG_DOMAIN_SIZE)
#define TREE_MAX_NODES (2*DOMAIN_SIZE-1)

#define LOG_MEM_BANK 2
#define MEM_BANKS (1<<LOG_MEM_BANK)

#define LOG_TEST_SIZE 10
#define TEST_DOMAIN (1<<LOG_TEST_SIZE)

#define LOG_N1 10
#define LOG_N2 10
#define N1 (1<<LOG_N1)
#define N2 (1<<LOG_N2)

#define MERKLE_DEPTH LOG_DOMAIN_SIZE
#define FOLDING_FACTOR 2
#define NUM_QUERIES 50

extern const ap_uint<64> PRIME_64;
extern const ap_uint<128> PRIME_128;

// =========================================================
// 2. THE COMPILER "TRUTH SERUM" CHECKS (ADD THIS!)
// =========================================================

// CHECK 1: Is LOG_DOMAIN_SIZE actually 20?
#if LOG_DOMAIN_SIZE != 20
    #error "FATAL ERROR: LOG_DOMAIN_SIZE is NOT 20! Check CFLAGS in Project Settings."
#endif

// CHECK 2: Is DOMAIN_SIZE actually 1,048,576?
#if DOMAIN_SIZE != 1048576
    #error "FATAL ERROR: DOMAIN_SIZE is NOT 2^20! The tool is synthesizing the wrong size."
#endif

// CHECK 3: Are N1 and N2 actually 1024? (The Memory Aliasing Suspects)
#if N1 != 1024
    #error "FATAL ERROR: N1 is NOT 1024! Your column loops are too short."
#endif

#if N2 != 1024
    #error "FATAL ERROR: N2 is NOT 1024! Your row loops are too short."
#endif

// CHECK 4: Do N1 * N2 actually equal DOMAIN_SIZE?
#if (N1 * N2) != 1048576
    #error "FATAL ERROR: N1 * N2 does not equal DOMAIN_SIZE. Matrix logic is broken."
#endif

// CHECK 5: C++ Static Assert (Catches Type/Shift issues the preprocessor misses)
// This runs during the actual C++ compilation phase.
static_assert(DOMAIN_SIZE == 1048576, "Static Assert Failed: DOMAIN_SIZE != 2^20");
static_assert(N1 == 1024, "Static Assert Failed: N1 != 1024");
static_assert(N2 == 1024, "Static Assert Failed: N2 != 1024");

// If the synthesis runs past this point, your definitions are 100% correct.