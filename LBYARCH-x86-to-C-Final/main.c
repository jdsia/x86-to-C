#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#include <windows.h>

#include "saxpy_c.h"

extern void saxpy_asm(int n, float A, const float *X, const float *Y, float *Z);

#define NUM_RUNS 30
#define DISPLAY_COUNT 10
#define EPSILON 1e-5f

typedef struct {
    int exponent;
    int n;
    double avg_c_ms;
    double avg_asm_ms;
    int mismatches;
    int allocated;
} BenchmarkResult;

static float next_random_float(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return ((float)(x & 0x00FFFFFFu) / (float)0x01000000u) * 10.0f;
}

static void print_first_elements(const char *label, const float *Z, int n) {
    int count = (n < DISPLAY_COUNT) ? n : DISPLAY_COUNT;
    printf("%s (first %d elements):\n  ", label, count);
    for (int i = 0; i < count; i++) {
        printf("%.4f", Z[i]);
        if (i < count - 1) {
            printf(", ");
        }
    }
    printf("\n");
}

static int verify_output(const float *reference, const float *candidate, int n) {
    int mismatches = 0;
    for (int i = 0; i < n; i++) {
        float tol = EPSILON * fmaxf(1.0f, fabsf(reference[i]));
        if (fabsf(reference[i] - candidate[i]) > tol) {
            mismatches++;
        }
    }
    return mismatches;
}

static void run_spec_example(void) {
    float A = 2.0f;
    float X[3] = { 1.0f, 2.0f, 3.0f };
    float Y[3] = { 11.0f, 12.0f, 13.0f };
    float expected[3] = { 13.0f, 16.0f, 19.0f };
    float Z_c[3] = { 0.0f, 0.0f, 0.0f };
    float Z_asm[3] = { 0.0f, 0.0f, 0.0f };

    saxpy_c(3, A, X, Y, Z_c);
    saxpy_asm(3, A, X, Y, Z_asm);

    int c_errors = verify_output(expected, Z_c, 3);
    int asm_errors = verify_output(Z_c, Z_asm, 3);

    printf("=== Spec Example Verification (n = 3, A = %.1f) ===\n", A);
    printf("Expected: 13.0000, 16.0000, 19.0000\n");
    print_first_elements("C Kernel Z", Z_c, 3);
    if (c_errors == 0) {
        printf("Correctness Check (C): PASSED - C kernel output is correct.\n");
    } else {
        printf("Correctness Check (C): FAILED - %d error(s) found.\n", c_errors);
    }

    print_first_elements("x86-64 Kernel Z", Z_asm, 3);
    if (asm_errors == 0) {
        printf("Correctness Check (x86-64 vs C): PASSED - x86-64 kernel output is correct.\n\n");
    } else {
        printf("Correctness Check (x86-64 vs C): FAILED - %d error(s) found.\n\n", asm_errors);
    }
}

static BenchmarkResult benchmark_size(int exponent, LARGE_INTEGER freq) {
    BenchmarkResult result;
    result.exponent = exponent;
    result.n = 1 << exponent;
    result.avg_c_ms = 0.0;
    result.avg_asm_ms = 0.0;
    result.mismatches = -1;
    result.allocated = 0;

    int n = result.n;
    size_t bytes = (size_t)n * sizeof(float);

    printf("============================================================\n");
    printf("Vector Size: n = 2^%d (%d elements, %.2f MB per vector)\n",
           exponent, n, (double)bytes / (1024.0 * 1024.0));
    printf("============================================================\n");

    float *X     = (float *)malloc(bytes);
    float *Y     = (float *)malloc(bytes);
    float *Z_c   = (float *)malloc(bytes);
    float *Z_asm = (float *)malloc(bytes);

    if (X == NULL || Y == NULL || Z_c == NULL || Z_asm == NULL) {
        fprintf(stderr, "Error: Failed to allocate memory for n = 2^%d.\n", exponent);
        free(X);
        free(Y);
        free(Z_c);
        free(Z_asm);
        return result;
    }

    result.allocated = 1;

    uint32_t rng_state = (uint32_t)time(NULL) ^ (uint32_t)(exponent * 2654435761u);
    if (rng_state == 0) {
        rng_state = 123456789u;
    }

    float A = next_random_float(&rng_state);
    for (int i = 0; i < n; i++) {
        X[i] = next_random_float(&rng_state);
        Y[i] = next_random_float(&rng_state);
    }

    printf("Scalar A = %.4f\n\n", A);

    /* Untimed warm-up: first write to Z triggers page faults that are not kernel time */
    saxpy_c(n, A, X, Y, Z_c);
    saxpy_asm(n, A, X, Y, Z_asm);

    double total_c_ms = 0.0;
    for (int run = 0; run < NUM_RUNS; run++) {
        LARGE_INTEGER start, end;
        QueryPerformanceCounter(&start);
        saxpy_c(n, A, X, Y, Z_c);
        QueryPerformanceCounter(&end);

        total_c_ms += (double)(end.QuadPart - start.QuadPart) * 1000.0 / (double)freq.QuadPart;
    }
    result.avg_c_ms = total_c_ms / (double)NUM_RUNS;

    print_first_elements("C Kernel Z", Z_c, n);
    printf("C Kernel Average Time (%d runs): %.4f ms (%.6f s)\n",
           NUM_RUNS, result.avg_c_ms, result.avg_c_ms / 1000.0);
    printf("Correctness Check (C): Reference sanity-check answer key generated.\n\n");

    double total_asm_ms = 0.0;
    for (int run = 0; run < NUM_RUNS; run++) {
        LARGE_INTEGER start, end;
        QueryPerformanceCounter(&start);
        saxpy_asm(n, A, X, Y, Z_asm);
        QueryPerformanceCounter(&end);

        total_asm_ms += (double)(end.QuadPart - start.QuadPart) * 1000.0 / (double)freq.QuadPart;
    }
    result.avg_asm_ms = total_asm_ms / (double)NUM_RUNS;

    result.mismatches = verify_output(Z_c, Z_asm, n);

    print_first_elements("x86-64 Kernel Z", Z_asm, n);
    printf("x86-64 Kernel Average Time (%d runs): %.4f ms (%.6f s)\n",
           NUM_RUNS, result.avg_asm_ms, result.avg_asm_ms / 1000.0);

    if (result.mismatches == 0) {
        printf("Correctness Check (x86-64 vs C): PASSED - x86-64 kernel output is correct (0/%d errors).\n\n", n);
    } else {
        printf("Correctness Check (x86-64 vs C): FAILED - %d/%d element(s) mismatched.\n\n",
               result.mismatches, n);
    }

    free(X);
    free(Y);
    free(Z_c);
    free(Z_asm);

    return result;
}

int main(void) {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);

    printf("LBYARCH SAXPY Benchmark (C vs x86-64 Scalar SIMD)\n");
    printf("Formula: Z[i] = A * X[i] + Y[i]\n");
    printf("Runs per kernel: %d\n\n", NUM_RUNS);

    run_spec_example();

    const int exponents[] = { 20, 24, 28 };
    const int num_sizes = (int)(sizeof(exponents) / sizeof(exponents[0]));
    BenchmarkResult results[3];

    for (int i = 0; i < num_sizes; i++) {
        results[i] = benchmark_size(exponents[i], freq);
    }

    printf("============================================================\n");
    printf("Comparative Summary (%d-Run Average)\n", NUM_RUNS);
    printf("============================================================\n");
    printf("%-10s | %-15s | %-15s | %-10s\n", "Size (n)", "C Avg (ms)", "x86-64 Avg (ms)", "Status");
    printf("------------------------------------------------------------\n");
    for (int i = 0; i < num_sizes; i++) {
        if (results[i].allocated) {
            printf("2^%-8d | %-15.4f | %-15.4f | %s\n",
                   results[i].exponent,
                   results[i].avg_c_ms,
                   results[i].avg_asm_ms,
                   (results[i].mismatches == 0) ? "PASS" : "FAIL");
        } else {
            printf("2^%-8d | %-15s | %-15s | %s\n",
                   results[i].exponent, "N/A", "N/A", "OOM");
        }
    }
    printf("============================================================\n");

    return 0;
}
