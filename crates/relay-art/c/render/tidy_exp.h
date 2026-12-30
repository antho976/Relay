// What glibc's `expf` works by (sysdeps/ieee754/flt-32/e_expf.c, by Arm, MIT): e^x is 2^(k/32) times 2^(r/32), k whole and r at most a half. Its steps are taken here for many numbers at once, a
// fused multiply where its own build for such processors has one, so that the bits are its own; render/clean.c asks both before it goes by it.
#pragma once
#include <stdint.h>

/// Of 2^(i/32) the bits, less i/32 where its power of two goes.
static const uint64_t tidy_powers[32] = {
    0x3ff0000000000000u, 0x3fefd9b0d3158574u, 0x3fefb5586cf9890fu, 0x3fef9301d0125b51u, 0x3fef72b83c7d517bu, 0x3fef54873168b9aau, 0x3fef387a6e756238u, 0x3fef1e9df51fdee1u,
    0x3fef06fe0a31b715u, 0x3feef1a7373aa9cbu, 0x3feedea64c123422u, 0x3feece086061892du, 0x3feebfdad5362a27u, 0x3feeb42b569d4f82u, 0x3feeab07dd485429u, 0x3feea47eb03a5585u,
    0x3feea09e667f3bcdu, 0x3fee9f75e8ec5f74u, 0x3feea11473eb0187u, 0x3feea589994cce13u, 0x3feeace5422aa0dbu, 0x3feeb737b0cdc5e5u, 0x3feec49182a3f090u, 0x3feed503b23e255du,
    0x3feee89f995ad3adu, 0x3feeff76f2fb5e47u, 0x3fef199bdd85529cu, 0x3fef3720dcef9069u, 0x3fef5818dcfba487u, 0x3fef7c97337b9b5fu, 0x3fefa4afa2a490dau, 0x3fefd0765b6e4540u,
};
#define TIDY_PER 0x1.71547652b82fep+5
#define TIDY_SHIFT 0x1.8p52
#define TIDY_C0 0x1.c6af84b912394p-20
#define TIDY_C1 0x1.ebfce50fac4f3p-13
#define TIDY_C2 0x1.62e42ff0c52d6p-6
/// What is under this is nothing.
#define TIDY_NONE -0x1.9fe368p6f
