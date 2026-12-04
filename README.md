# LBYARCH — x86-64 to C Interface Programming (SAXPY Kernel)

### Members
- **Ethan Sia**
- **Matthew Hallasgo**

Implementation and comparative performance analysis of the single-precision **SAXPY** (`Z[i] = A * X[i] + Y[i]`) kernel in **C** and **x86-64 Assembly (NASM, Windows x64 ABI)** using functional **scalar SIMD** registers and instructions.

---

## Project Structure

The final, complete Visual Studio project is located in [`LBYARCH-x86-to-C-Final/`](LBYARCH-x86-to-C-Final/):

| File | Description |
| --- | --- |
| `LBYARCH-x86-to-C-Final/LBYARCH-x86-to-C.sln` | Visual Studio Solution (`x64` Debug & Release) |
| `LBYARCH-x86-to-C-Final/LBYARCH-x86-to-C.vcxproj` | Visual Studio project with integrated NASM Custom Build step |
| `LBYARCH-x86-to-C-Final/main.c` | C driver program (initialization, kernel-only timing, 30-run averaging, first-10 display, correctness verification) |
| `LBYARCH-x86-to-C-Final/saxpy_c.h` / `saxpy_c.c` | C implementation of the SAXPY kernel (sanity-check reference answer key) |
| `LBYARCH-x86-to-C-Final/saxpy_asm.asm` | x86-64 NASM scalar SIMD implementation of the SAXPY kernel |

---

## Kernel Implementation Details

### Formula & Data Types
$$Z[i] = A \cdot X[i] + Y[i], \quad i \in [0, n - 1]$$

- `n`: `int` (vector length)
- `A`: `float` (single-precision scalar)
- `X`, `Y`, `Z`: `float *` (single-precision float vectors allocated dynamically on the heap)

### Windows x64 ABI Parameter Passing (`saxpy_asm`)

```c
extern void saxpy_asm(int n, float A, const float *X, const float *Y, float *Z);
```

| Parameter | Type | Windows x64 Location | Usage in `saxpy_asm.asm` |
| --- | --- | --- | --- |
| `n` | `int` | `ecx` (sign-extended to `rcx`) | Loop bound (`movsxd rcx, ecx`) |
| `A` | `float` | `xmm1` | Scalar multiplier (`mulss xmm0, xmm1`) |
| `X` | `const float *` | `r8` | Base pointer for `X[i]` |
| `Y` | `const float *` | `r9` | Base pointer for `Y[i]` |
| `Z` | `float *` | `[rsp + 40]` (5th argument on stack) | Loaded into `r10`, base pointer for `Z[i]` |

### Scalar SIMD Instructions Used
`saxpy_asm.asm` strictly uses functional scalar SIMD registers (`xmm0`, `xmm1`) and scalar single-precision floating-point SIMD instructions:
- `movss xmm0, [r8 + rax * 4]` — load `X[i]`
- `mulss xmm0, xmm1` — compute `A * X[i]`
- `addss xmm0, [r9 + rax * 4]` — compute `A * X[i] + Y[i]`
- `movss [r10 + rax * 4], xmm0` — store result into `Z[i]`

---

## Test Environment & Methodology

- **CPU:** AMD Ryzen 5 5600H (x86-64)
- **RAM:** 7.4 GB usable physical memory
- **OS:** Windows (64-bit)
- **Toolchain:** Visual Studio (`x64` MSVC C17) + NASM 3.02 (`-f win64`)
- **Vector Sizes Tested:** `n = 2^20` (1,048,576), `2^24` (16,777,216), and `2^28` (268,435,456)
  - *Note on `2^30`:* A vector size of `2^30` single-precision floats requires 4 GB per vector (16 GB total for `X`, `Y`, `Z_c`, and `Z_asm`), which exceeds the 7.4 GB physical RAM on this machine. Per the specification, the largest size was reduced to `2^28` (1 GB per vector; 4 GB total).
- **Timing Method:** High-resolution `QueryPerformanceCounter` wrapping **only** the kernel function call (`saxpy_c` / `saxpy_asm`), averaged over **30 runs** per kernel per vector size. One untimed warm-up pass is executed beforehand so initial OS page faults on `Z` do not skew timed kernel measurements.
- **Correctness Verification:**
  - Verified against the specification example (`n = 3`, `A = 2.0`, `X = {1.0, 2.0, 3.0}`, `Y = {11.0, 12.0, 13.0}` → `Z = {13.0, 16.0, 19.0}`).
  - For every benchmark size, all `n` elements of `Z_asm` are checked against `Z_c` (the C reference answer key) using relative tolerance `1e-5f * max(1.0f, |Z_c[i]|)`.

---

## Comparative Execution Time (30-Run Average)

### Debug Mode (`x64`)

| Vector Size (`n`) | Elements | Memory / Vector | C Kernel Avg Time | x86-64 Kernel Avg Time | Speedup (`C / x86-64`) | Correctness Check |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `2^20` | 1,048,576 | 4.00 MB | `3.8324 ms` (`0.003832 s`) | `1.6024 ms` (`0.001602 s`) | **2.39x** (x86-64 faster) | **PASSED** (`0 / 1,048,576` errors) |
| `2^24` | 16,777,216 | 64.00 MB | `63.0868 ms` (`0.063087 s`) | `23.0715 ms` (`0.023072 s`) | **2.73x** (x86-64 faster) | **PASSED** (`0 / 16,777,216` errors) |
| `2^28` | 268,435,456 | 1,024.00 MB | `1275.5255 ms` (`1.275526 s`) | `748.4199 ms` (`0.748420 s`) | **1.70x** (x86-64 faster) | **PASSED** (`0 / 268,435,456` errors) |

### Release Mode (`x64`)

| Vector Size (`n`) | Elements | Memory / Vector | C Kernel Avg Time | x86-64 Kernel Avg Time | Ratio (`C / x86-64`) | Correctness Check |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `2^20` | 1,048,576 | 4.00 MB | `1.3231 ms` (`0.001323 s`) | `2.2371 ms` (`0.002237 s`) | `0.59x` (C 1.69x faster) | **PASSED** (`0 / 1,048,576` errors) |
| `2^24` | 16,777,216 | 64.00 MB | `20.2566 ms` (`0.020257 s`) | `21.3480 ms` (`0.021348 s`) | `0.95x` (near parity) | **PASSED** (`0 / 16,777,216` errors) |
| `2^28` | 268,435,456 | 1,024.00 MB | `673.7059 ms` (`0.673706 s`) | `578.6249 ms` (`0.578625 s`) | `1.16x` (x86-64 faster) | **PASSED** (`0 / 268,435,456` errors) |

---

## Performance Analysis

1. **Debug Mode — Hand-Written x86-64 Outperforms C by 1.70x–2.73x:**
   In Debug builds (`/Od`), the MSVC compiler disables optimizations and stores loop counters and intermediate values on the stack each iteration. In contrast, `saxpy_asm.asm` is always assembled directly into a compact, register-resident loop (`rax`, `rcx`, `r8`, `r9`, `r10`, `xmm0`, `xmm1`) with minimal instruction overhead, making it consistently ~1.7x–2.7x faster across all tested sizes.

2. **Release Mode at `n = 2^20` — Compiler Auto-Vectorization Beats Scalar SIMD:**
   At `n = 2^20`, the active working set (`X`, `Y`, `Z` = 12 MB total) fits largely within the Ryzen 5 5600H's 16 MB L3 cache. With Release optimizations enabled, MSVC auto-vectorizes and unrolls `saxpy_c` using **packed SIMD** instructions (processing multiple single-precision floats per instruction), whereas `saxpy_asm.asm` intentionally uses **scalar SIMD** (`movss`, `mulss`, `addss` — one float per iteration) as required by the specification. Because memory latency is low in L3 cache, instruction throughput matters and Release C runs faster (`1.3231 ms` vs. `2.2371 ms`).

3. **Release Mode at `n = 2^24` and `n = 2^28` — Memory-Bandwidth Bottleneck:**
   SAXPY has a very low arithmetic intensity: only 2 floating-point operations (1 multiply + 1 add) for every 12 bytes moved across memory (reading `X[i]` and `Y[i]`, writing `Z[i]`). Once the vectors exceed L3 cache (`2^24` = 192 MB active; `2^28` = 3,072 MB active), both kernels become **DRAM memory-bandwidth bound**. At `2^24`, Release C (`20.2566 ms`) and scalar x86-64 (`21.3480 ms`) converge to within ~5% of each other because the CPU spends most of its time waiting on main memory rather than floating-point execution units. At `2^28`, 4 GB of total allocations on a 7.4 GB system also sits close to physical RAM capacity, so OS memory management and cache/TLB pressure introduce additional variance between runs.

4. **Correctness:**
   Both Debug and Release builds produced **0 mismatches** across all `1,048,576`, `16,777,216`, and `268,435,456` elements as well as the `n = 3` specification example (`13.0000, 16.0000, 19.0000`), confirming exact numerical agreement between the C and x86-64 scalar SIMD kernels.

---

## Program Output & Correctness Check Screenshots

### C Version Output & Correctness Check
<!-- Replace with your screenshot after saving it in screenshots/ -->
![C Kernel Output and Correctness Check](<img width="1062" height="232" alt="unnamed" src="https://github.com/user-attachments/assets/fa378f6a-fbc0-401f-aea0-c08fcb7ee8b3" />)

### x86-64 Version Output & Correctness Check
<!-- Replace with your screenshot after saving it in screenshots/ -->
![x86-64 Kernel Output and Correctness Check](<img width="1342" height="405" alt="unnamed-1" src="https://github.com/user-attachments/assets/50843765-08cd-434f-a9a5-979372505be3" />)

<details>
<summary>Sample Console Output (Release x64)</summary>

```text
LBYARCH SAXPY Benchmark (C vs x86-64 Scalar SIMD)
Formula: Z[i] = A * X[i] + Y[i]
Runs per kernel: 30

=== Spec Example Verification (n = 3, A = 2.0) ===
Expected: 13.0000, 16.0000, 19.0000
C Kernel Z (first 3 elements):
  13.0000, 16.0000, 19.0000
Correctness Check (C): PASSED - C kernel output is correct.
x86-64 Kernel Z (first 3 elements):
  13.0000, 16.0000, 19.0000
Correctness Check (x86-64 vs C): PASSED - x86-64 kernel output is correct.

============================================================
Vector Size: n = 2^20 (1048576 elements, 4.00 MB per vector)
============================================================
Scalar A = 8.3600

C Kernel Z (first 10 elements):
  48.1316, 12.7022, 72.2173, 47.9612, 64.6348, 59.7361, 22.3077, 40.4104, 62.0850, 56.4768
C Kernel Average Time (30 runs): 1.3231 ms (0.001323 s)
Correctness Check (C): Reference sanity-check answer key generated.

x86-64 Kernel Z (first 10 elements):
  48.1316, 12.7022, 72.2173, 47.9612, 64.6348, 59.7361, 22.3077, 40.4104, 62.0850, 56.4768
x86-64 Kernel Average Time (30 runs): 2.2371 ms (0.002237 s)
Correctness Check (x86-64 vs C): PASSED - x86-64 kernel output is correct (0/1048576 errors).

============================================================
Vector Size: n = 2^24 (16777216 elements, 64.00 MB per vector)
============================================================
Scalar A = 4.4211

C Kernel Z (first 10 elements):
  17.1154, 26.5333, 21.1597, 26.3987, 17.4181, 19.3749, 8.4270, 39.6782, 23.9081, 25.5876
C Kernel Average Time (30 runs): 20.2566 ms (0.020257 s)
Correctness Check (C): Reference sanity-check answer key generated.

x86-64 Kernel Z (first 10 elements):
  17.1154, 26.5333, 21.1597, 26.3987, 17.4181, 19.3749, 8.4270, 39.6782, 23.9081, 25.5876
x86-64 Kernel Average Time (30 runs): 21.3480 ms (0.021348 s)
Correctness Check (x86-64 vs C): PASSED - x86-64 kernel output is correct (0/16777216 errors).

============================================================
Vector Size: n = 2^28 (268435456 elements, 1024.00 MB per vector)
============================================================
Scalar A = 9.7901

C Kernel Z (first 10 elements):
  34.1309, 96.9912, 75.4804, 8.8494, 9.8953, 48.0022, 23.9755, 2.9977, 96.0328, 14.4358
C Kernel Average Time (30 runs): 673.7059 ms (0.673706 s)
Correctness Check (C): Reference sanity-check answer key generated.

x86-64 Kernel Z (first 10 elements):
  34.1309, 96.9912, 75.4804, 8.8494, 9.8953, 48.0022, 23.9755, 2.9977, 96.0328, 14.4358
x86-64 Kernel Average Time (30 runs): 578.6249 ms (0.578625 s)
Correctness Check (x86-64 vs C): PASSED - x86-64 kernel output is correct (0/268435456 errors).

============================================================
Comparative Summary (30-Run Average)
============================================================
Size (n)   | C Avg (ms)      | x86-64 Avg (ms) | Status
------------------------------------------------------------
2^20       | 1.3231          | 2.2371          | PASS
2^24       | 20.2566         | 21.3480         | PASS
2^28       | 673.7059        | 578.6249        | PASS
============================================================
```

</details>

---

## Walkthrough Video (5–10 Minutes)

> **https://youtu.be/FQ7K0VI43Ls?si=Fg7SnR40HziBC83O**

---

## How to Build & Run

### Prerequisites
- **Visual Studio 2022 or 2026** with the *Desktop development with C++* workload
- **NASM** installed on `PATH` (or in `%LOCALAPPDATA%\bin\NASM\`, `C:\Program Files\NASM\`, or `C:\Program Files (x86)\NASM\`)

### Steps
1. Open `LBYARCH-x86-to-C-Final/LBYARCH-x86-to-C.sln` in Visual Studio.
2. Select **`Debug | x64`** or **`Release | x64`** from the toolbar.
3. Build and run (`Ctrl + F5`). Visual Studio automatically invokes `nasm -f win64` to assemble `saxpy_asm.asm` and links it with `main.c` and `saxpy_c.c`.
