#include "saxpy_c.h"

void saxpy_c(int n, float A, const float *X, const float *Y, float *Z) {
    for (int i = 0; i < n; i++) {
        Z[i] = A * X[i] + Y[i];
    }
}
