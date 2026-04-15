#include "sha3.h"
template <unsigned int w = 64>
ap_uint<w> ROTL(
    // inputs
    ap_uint<w> x,
    unsigned int n) {
#pragma HLS inline

    return ((x << n) | (x >> (w - n)));

}
void KECCAK_f(
    // in-out
    ap_uint<64> stateArray[25]) {
        #pragma HLS INLINE OFF
    // round index for iota
    const ap_uint<64> roundIndex[24] = {0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000,
                                        0x000000000000808b, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
                                        0x000000000000008a, 0x0000000000000088, 0x0000000080008009, 0x000000008000000a,
                                        0x000000008000808b, 0x800000000000008b, 0x8000000000008089, 0x8000000000008003,
                                        0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a,
                                        0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008};
#pragma HLS resource variable = roundIndex core = ROM_2P_LUTRAM
//#pragma HLS LATENCY min=20
LOOP_5_STEP_MAPPING:
    for (ap_uint<5> rnd = 0; rnd < 24; rnd++) {
#pragma HLS pipeline
        // 1st step theta
        ap_uint<64> rowReg[5];
#pragma HLS array_partition variable = rowReg complete
    LOOP_THETA_1:
        for (ap_uint<3> i = 0; i < 5; i++) {
#pragma HLS unroll
            rowReg[i] =
                stateArray[i] ^ stateArray[i + 5] ^ stateArray[i + 10] ^ stateArray[i + 15] ^ stateArray[i + 20];
        }

    LOOP_THETA_2:
        for (ap_uint<3> i = 0; i < 5; i++) {
#pragma HLS unroll
            ap_uint<64> tmp = rowReg[(i + 4) % 5] ^ ROTL<64>(rowReg[(i + 1) % 5], 1);
        LOOP_CALCULATE_THETA:
            for (ap_uint<5> j = 0; j < 25; j += 5) {
#pragma HLS unroll
                stateArray[i + j] ^= tmp;
            }
        }

        // 2nd step rho, and 3rd step pi
        ap_uint<64> tmpStateArray[24];
#pragma HLS array_partition variable = tmpStateArray dim = 1
        {
            tmpStateArray[0] = ROTL<64>(stateArray[1], 1);
            tmpStateArray[1] = ROTL<64>(stateArray[10], 3);
            tmpStateArray[2] = ROTL<64>(stateArray[7], 6);
            tmpStateArray[3] = ROTL<64>(stateArray[11], 10);
            tmpStateArray[4] = ROTL<64>(stateArray[17], 15);
            tmpStateArray[5] = ROTL<64>(stateArray[18], 21);
            tmpStateArray[6] = ROTL<64>(stateArray[3], 28);
            tmpStateArray[7] = ROTL<64>(stateArray[5], 36);
            tmpStateArray[8] = ROTL<64>(stateArray[16], 45);
            tmpStateArray[9] = ROTL<64>(stateArray[8], 55);
            tmpStateArray[10] = ROTL<64>(stateArray[21], 2);
            tmpStateArray[11] = ROTL<64>(stateArray[24], 14);
            tmpStateArray[12] = ROTL<64>(stateArray[4], 27);
            tmpStateArray[13] = ROTL<64>(stateArray[15], 41);
            tmpStateArray[14] = ROTL<64>(stateArray[23], 56);
            tmpStateArray[15] = ROTL<64>(stateArray[19], 8);
            tmpStateArray[16] = ROTL<64>(stateArray[13], 25);
            tmpStateArray[17] = ROTL<64>(stateArray[12], 43);
            tmpStateArray[18] = ROTL<64>(stateArray[2], 62);
            tmpStateArray[19] = ROTL<64>(stateArray[20], 18);
            tmpStateArray[20] = ROTL<64>(stateArray[14], 39);
            tmpStateArray[21] = ROTL<64>(stateArray[22], 61);
            tmpStateArray[22] = ROTL<64>(stateArray[9], 20);
            tmpStateArray[23] = ROTL<64>(stateArray[6], 44);
        }

        {
            stateArray[10] = tmpStateArray[0];
            stateArray[7] = tmpStateArray[1];
            stateArray[11] = tmpStateArray[2];
            stateArray[17] = tmpStateArray[3];
            stateArray[18] = tmpStateArray[4];
            stateArray[3] = tmpStateArray[5];
            stateArray[5] = tmpStateArray[6];
            stateArray[16] = tmpStateArray[7];
            stateArray[8] = tmpStateArray[8];
            stateArray[21] = tmpStateArray[9];
            stateArray[24] = tmpStateArray[10];
            stateArray[4] = tmpStateArray[11];
            stateArray[15] = tmpStateArray[12];
            stateArray[23] = tmpStateArray[13];
            stateArray[19] = tmpStateArray[14];
            stateArray[13] = tmpStateArray[15];
            stateArray[12] = tmpStateArray[16];
            stateArray[2] = tmpStateArray[17];
            stateArray[20] = tmpStateArray[18];
            stateArray[14] = tmpStateArray[19];
            stateArray[22] = tmpStateArray[20];
            stateArray[9] = tmpStateArray[21];
            stateArray[6] = tmpStateArray[22];
            stateArray[1] = tmpStateArray[23];
        }

    // 4th step chi
    LOOP_CHI:
        for (ap_uint<5> j = 0; j < 25; j += 5) {
#pragma HLS unroll
            ap_uint<64> stateReg[5];
#pragma HLS array_partition variable = stateReg complete
        LOOP_INIT_STATEREG:
            for (ap_uint<3> i = 0; i < 5; i++) {
#pragma HLS unroll
                stateReg[i] = stateArray[j + i];
            }
        LOOP_CALCULATE_CHI:
            for (ap_uint<3> i = 0; i < 5; i++) {
#pragma HLS unroll
                stateArray[j + i] ^= (~stateReg[(i + 1) % 5]) & stateReg[(i + 2) % 5];
            }
        }

        // 5th step iota
        stateArray[0] ^= roundIndex[rnd];
    }

} // end KECCAK_f
void keccak_round_unit(ap_uint<64> stateArray[25], ap_uint<64> rc) {
    // PREVENT HLS from flattening this function. 
    // This makes it a distinct "block" of hardware we can count and allocate.
    #pragma HLS INLINE OFF
    
    // We need parallel access to inputs to finish this unit in 1 cycle
    #pragma HLS array_partition variable=stateArray complete

    // --- THETA STEP ---
    ap_uint<64> rowReg[5];
    #pragma HLS array_partition variable=rowReg complete
    
    LOOP_THETA_1:
    for (ap_uint<3> i = 0; i < 5; i++) {
        #pragma HLS UNROLL
        rowReg[i] = stateArray[i] ^ stateArray[i + 5] ^ stateArray[i + 10] ^ stateArray[i + 15] ^ stateArray[i + 20];
    }

    LOOP_THETA_2:
    for (ap_uint<3> i = 0; i < 5; i++) {
        #pragma HLS UNROLL
        ap_uint<64> tmp = rowReg[(i + 4) % 5] ^ ROTL<64>(rowReg[(i + 1) % 5], 1);
        for (ap_uint<5> j = 0; j < 25; j += 5) {
            #pragma HLS UNROLL
            stateArray[i + j] ^= tmp;
        }
    }

    // --- RHO & PI STEPS (Wire Shuffle) ---
    ap_uint<64> tmpState[24];
    #pragma HLS array_partition variable=tmpState complete

    // Explicit mapping for optimal FPGA routing
    tmpState[0] = ROTL<64>(stateArray[1], 1);    tmpState[1] = ROTL<64>(stateArray[10], 3);
    tmpState[2] = ROTL<64>(stateArray[7], 6);    tmpState[3] = ROTL<64>(stateArray[11], 10);
    tmpState[4] = ROTL<64>(stateArray[17], 15);  tmpState[5] = ROTL<64>(stateArray[18], 21);
    tmpState[6] = ROTL<64>(stateArray[3], 28);   tmpState[7] = ROTL<64>(stateArray[5], 36);
    tmpState[8] = ROTL<64>(stateArray[16], 45);  tmpState[9] = ROTL<64>(stateArray[8], 55);
    tmpState[10] = ROTL<64>(stateArray[21], 2);  tmpState[11] = ROTL<64>(stateArray[24], 14);
    tmpState[12] = ROTL<64>(stateArray[4], 27);  tmpState[13] = ROTL<64>(stateArray[15], 41);
    tmpState[14] = ROTL<64>(stateArray[23], 56); tmpState[15] = ROTL<64>(stateArray[19], 8);
    tmpState[16] = ROTL<64>(stateArray[13], 25); tmpState[17] = ROTL<64>(stateArray[12], 43);
    tmpState[18] = ROTL<64>(stateArray[2], 62);  tmpState[19] = ROTL<64>(stateArray[20], 18);
    tmpState[20] = ROTL<64>(stateArray[14], 39); tmpState[21] = ROTL<64>(stateArray[22], 61);
    tmpState[22] = ROTL<64>(stateArray[9], 20);  tmpState[23] = ROTL<64>(stateArray[6], 44);

    stateArray[10] = tmpState[0];  stateArray[7] = tmpState[1];
    stateArray[11] = tmpState[2];  stateArray[17] = tmpState[3];
    stateArray[18] = tmpState[4];  stateArray[3] = tmpState[5];
    stateArray[5] = tmpState[6];   stateArray[16] = tmpState[7];
    stateArray[8] = tmpState[8];   stateArray[21] = tmpState[9];
    stateArray[24] = tmpState[10]; stateArray[4] = tmpState[11];
    stateArray[15] = tmpState[12]; stateArray[23] = tmpState[13];
    stateArray[19] = tmpState[14]; stateArray[13] = tmpState[15];
    stateArray[12] = tmpState[16]; stateArray[2] = tmpState[17];
    stateArray[20] = tmpState[18]; stateArray[14] = tmpState[19];
    stateArray[22] = tmpState[20]; stateArray[9] = tmpState[21];
    stateArray[6] = tmpState[22];  stateArray[1] = tmpState[23];

    // --- CHI STEP ---
    LOOP_CHI:
    for (ap_uint<5> j = 0; j < 25; j += 5) {
        #pragma HLS UNROLL
        ap_uint<64> s[5];
        #pragma HLS array_partition variable=s complete
        for (int i=0; i<5; i++) { 
            #pragma HLS UNROLL 
            s[i] = stateArray[j+i]; 
            }
        for (int i=0; i<5; i++) { 
            #pragma HLS UNROLL 
            stateArray[j+i] ^= (~s[(i+1)%5]) & s[(i+2)%5]; 
            }
    }

    // --- IOTA ---
    stateArray[0] ^= rc;
}

// ==========================================================
// 3. THE CONTROLLER (Resource Managed)
// ==========================================================
void KECCAK_f_v2(ap_uint<64> stateArray[25]) {
    #pragma HLS INLINE OFF
    #pragma HLS array_partition variable=stateArray complete

    const ap_uint<64> roundIndex[24] = {
        0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000,
        0x000000000000808b, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
        0x000000000000008a, 0x0000000000000088, 0x0000000080008009, 0x000000008000000a,
        0x000000008000808b, 0x800000000000008b, 0x8000000000008089, 0x8000000000008003,
        0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a,
        0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008
    };
    #pragma HLS bind_storage variable=roundIndex type=rom_2p impl=lutram

    // -------------------------------------------------------------
    // CONTROL KNOB: LIMIT THE NUMBER OF HARDWARE COPIES
    // limit=1: Smallest Area, 24 cycles
    // limit=2: Double Area, 12 cycles
    // limit=4: Quad Area, 6 cycles
    // -------------------------------------------------------------
    #pragma HLS ALLOCATION function instances=keccak_round_unit limit=1
    LOOP_ROUNDS:
    for (int rnd = 0; rnd < 24; rnd++) {
        // DO NOT PIPELINE THIS LOOP. Let the ALLOCATION limit control execution.
        #pragma HLS PIPELINE
        keccak_round_unit(stateArray, roundIndex[rnd]);
    }
}
void sha3Digest(
    hls::stream<ap_uint<64>> &msgStrm,
    ap_uint<128> msgLen,
    ap_uint<256> &digest
) {
    const ap_uint<8> sizeR = 136;      // 200 - 64
    const ap_uint<5> numMsgWord = 17;  // 136 / 8

    ap_uint<128> blkNumReg = msgLen / sizeR;
    ap_uint<128> blkNum = blkNumReg + 1;

    blockType stateArray;
    #pragma HLS ARRAY_PARTITION variable=stateArray.M complete

    LOOP_INIT_STATE_ARRAYS:
    for (ap_uint<5> i = 0; i < 25; i++) {
        #pragma HLS UNROLL
        stateArray.M[i] = 0x0UL;
    }

    ap_uint<128> left = msgLen;

    LOOP_SHA3_DIGEST_NBLK:
    for (ap_uint<128> n = 0; n < blkNum; n++) {
        #pragma HLS LOOP_TRIPCOUNT min=1 max=10 avg=1
        
        if ((left >> 3) >= numMsgWord) {
            LOOP_GEN_FULL_MESSAGE_BLK:
            for (ap_uint<5> i = 0; i < numMsgWord; ++i) {
                #pragma HLS PIPELINE II=1
                ap_uint<64> msgReg = msgStrm.read();
                stateArray.M[i] ^= msgReg;
            }
            left -= sizeR;
        } else {
            LOOP_GEN_LAST_BLK:
            for (ap_uint<5> i = 0; i < numMsgWord; ++i) {
                #pragma HLS PIPELINE II=1
                
                if (i < (left >> 3)) {
                    ap_uint<64> msgReg = msgStrm.read();
                    stateArray.M[i] ^= msgReg;
                } else if (i == (left >> 3)) {
                    ap_uint<3> e = left & 0x7UL;
                    if (e == 0) {
                        stateArray.M[i] ^= 0x0000000000000006UL;
                    } else if (e == 1) {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x00000000000000ffUL;
                        stateArray.M[i] ^= (msgReg | 0x0000000000000600UL);
                    } else if (e == 2) {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x000000000000ffffUL;
                        stateArray.M[i] ^= (msgReg | 0x0000000000060000UL);
                    } else if (e == 3) {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x0000000000ffffffUL;
                        stateArray.M[i] ^= (msgReg | 0x0000000006000000UL);
                    } else if (e == 4) {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x00000000ffffffffUL;
                        stateArray.M[i] ^= (msgReg | 0x0000000600000000UL);
                    } else if (e == 5) {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x000000ffffffffffUL;
                        stateArray.M[i] ^= (msgReg | 0x0000060000000000UL);
                    } else if (e == 6) {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x0000ffffffffffffUL;
                        stateArray.M[i] ^= (msgReg | 0x0006000000000000UL);
                    } else {
                        ap_uint<64> msgReg = msgStrm.read();
                        msgReg &= 0x00ffffffffffffffUL;
                        stateArray.M[i] ^= (msgReg | 0x0600000000000000UL);
                    }
                }
                
                if (i == (numMsgWord - 1)) {
                    stateArray.M[i] ^= 0x8000000000000000UL;
                }
            }
        }

        KECCAK_f_v2(stateArray.M);
    }

    digest.range(63, 0)    = stateArray.M[0];
    digest.range(127, 64)  = stateArray.M[1];
    digest.range(191, 128) = stateArray.M[2];
    digest.range(255, 192) = stateArray.M[3];
}

void sha3_256(
    hls::stream<ap_uint<64>> &msgStrm,
    ap_uint<128> msgLen,
    ap_uint<256> &digest
) {
    sha3Digest(msgStrm, msgLen, digest);
}