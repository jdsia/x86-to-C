#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <windows.h>

#include "saxpy_c.h"

#define NUM_RUNS 30
#define DISPLAY_COUNT 10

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

static void run_spec_example(void) {
    float A = 2.0f;
    float X[3] = { 1.0f, 2.0f, 3.0f };
    float Y[3] = { 11.0f, 12.0f, 13.0f };
    float Z_c[3] = { 0.0f, 0.0f, 0.0f };

    saxpy_c(3, A, X, Y, Z_c);

    printf("=== Spec Example Verification (n = 3, A = %.1f) ===\n", A);
    printf("Expected: 13.0000, 16.0000, 19.0000\n");
    print_first_elements("C Kernel Z", Z_c, 3);
    printf("\n");
}

static void benchmark_size(int exponent, LARGE_INTEGER freq) {
    int n = 1 << exponent;
    size_t bytes = (size_t)n * sizeof(float);

    printf("============================================================\n");
    printf("Vector Size: n = 2^%d (%d elements, %.2f MB per vector)\n",
           exponent, n, (double)bytes / (1024.0 * 1024.0));
    printf("============================================================\n");

    float *X   = (float *)malloc(bytes);
    float *Y   = (float *)malloc(bytes);
    float *Z_c = (float *)malloc(bytes);

    if (X == NULL || Y == NULL || Z_c == NULL) {
        fprintf(stderr, "Error: Failed to allocate memory for n = 2^%d.\n", exponent);
        free(X);
        free(Y);
        free(Z_c);
        return;
    }

    uint32_t rng_state = (uint32_t)time(NULL) ^ (uint32_t)(exponent * 2654435761u);
    if (rng_state == 0) {
        rng_state = 123456789u;
    }

    float A = next_random_float(&rng_state);
    for (int i = 0; i < n; i++) {
        X[i] = next_random_float(&rng_state);
        Y[i] = next_random_float(&rng_state);
    }

    printf("Scalar A = %.4f\n", A);

    double total_c_ms = 0.0;
    for (int run = 0; run < NUM_RUNS; run++) {
        LARGE_INTEGER start, end;
        QueryPerformanceCounter(&start);
        saxpy_c(n, A, X, Y, Z_c);
        QueryPerformanceCounter(&end);

        double elapsed_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / (double)freq.QuadPart;
        total_c_ms += elapsed_ms;
    }

    double avg_c_ms = total_c_ms / (double)NUM_RUNS;

    print_first_elements("C Kernel Z", Z_c, n);
    printf("C Kernel Average Time (%d runs): %.4f ms (%.6f s)\n",
           NUM_RUNS, avg_c_ms, avg_c_ms / 1000.0);

    printf("\n");

    free(X);
    free(Y);
    free(Z_c);
}

int main(void) {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);

    printf("LBYARCH SAXPY Benchmark (C Version)\n");
    printf("Formula: Z[i] = A * X[i] + Y[i]\n\n");

    run_spec_example();

    const int exponents[] = { 20, 24, 28 };
    const int num_sizes = (int)(sizeof(exponents) / sizeof(exponents[0]));

    for (int i = 0; i < num_sizes; i++) {
        benchmark_size(exponents[i], freq);
    }

    return 0;
}
