#include "CDSPResampler.h"
#include "r8bbase.h"
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>

using namespace r8b;

int main() {
    const int InLen = 1024;
    const double SrcRate = 48000.0;
    const double DstRate = 44100.0;
    
    CDSPResampler24 resampler(SrcRate, DstRate, InLen);
    
    // Input: single-cycle sine burst at 1kHz, amplitude 0.8, then silence
    double input[InLen];
    memset(input, 0, sizeof(input));
    for (int i = 0; i < 200; i++) {
        input[i] = 0.8 * sin(2.0 * M_PI * 1000.0 * i / SrcRate);
    }
    
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    double* op;
    
    // ---- Round 1 ----
    printf("=== Round 1 ===\n");
    int out1 = resampler.process(input, InLen, op);
    printf("After feed: out=%d\n", out1);
    if (out1 > 0) {
        printf("Feed last 6: ");
        for (int i = out1 - 6; i < out1; i++) printf("%.8f ", op[i]);
        printf("\n");
    }
    
    // First drain: feed zeros until output stops
    printf("\n--- Drain 1 ---\n");
    double d1_all[65536];
    int d1_total = 0;
    int zero_passes = 0;
    for (int pass = 0; pass < 30; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n == 0) break;
        if (d1_total + n <= 65536) {
            memcpy(d1_all + d1_total, op, n * sizeof(double));
            d1_total += n;
        }
        zero_passes++;
        // Check if output is all zeros
        bool all_zero = true;
        for (int i = 0; i < n; i++) {
            if (fabs(op[i]) > 1e-15) { all_zero = false; break; }
        }
        if (all_zero) break;
    }
    printf("Drain1: %d samples over %d passes\n", d1_total, zero_passes);
    printf("Last 6: ");
    for (int i = d1_total - 6; i < d1_total; i++) printf("%.10f ", d1_all[i]);
    printf("\n");
    
    // Show some non-zero tail content
    printf("Tail (last 20 non-zero-ish): ");
    int tail_start = d1_total - 20;
    if (tail_start < 0) tail_start = 0;
    for (int i = tail_start; i < d1_total; i++) printf("%.8f ", d1_all[i]);
    printf("\n");
    
    // Second drain
    printf("\n--- Drain 2 ---\n");
    double d2_all[65536];
    int d2_total = 0;
    for (int pass = 0; pass < 30; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n == 0) break;
        if (d2_total + n <= 65536) {
            memcpy(d2_all + d2_total, op, n * sizeof(double));
            d2_total += n;
        }
        bool all_zero = true;
        for (int i = 0; i < n; i++) {
            if (fabs(op[i]) > 1e-15) { all_zero = false; break; }
        }
        if (all_zero) break;
    }
    printf("Drain2: %d samples\n", d2_total);
    
    // Check if drain2 has non-zero content
    double d2_max = 0;
    int d2_max_pos = -1;
    for (int i = 0; i < d2_total; i++) {
        if (fabs(d2_all[i]) > d2_max) { d2_max = fabs(d2_all[i]); d2_max_pos = i; }
    }
    printf("Drain2 max: %.12f at pos %d\n", d2_max, d2_max_pos);
    if (d2_total >= 6) {
        printf("Last 6: ");
        for (int i = d2_total - 6; i < d2_total; i++) printf("%.10f ", d2_all[i]);
        printf("\n");
    }
    
    // ---- Round 2 after clear ----
    printf("\n=== Round 2 (after clear) ===\n");
    resampler.clear();
    
    out1 = resampler.process(input, InLen, op);
    printf("After feed: out=%d\n", out1);
    
    double d1b_all[65536];
    int d1b_total = 0;
    for (int pass = 0; pass < 30; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n == 0) break;
        if (d1b_total + n <= 65536) {
            memcpy(d1b_all + d1b_total, op, n * sizeof(double));
            d1b_total += n;
        }
        bool all_zero = true;
        for (int i = 0; i < n; i++) {
            if (fabs(op[i]) > 1e-15) { all_zero = false; break; }
        }
        if (all_zero) break;
    }
    printf("Drain1: %d samples\n", d1b_total);
    
    // Compare drain1 round1 vs round2
    printf("\n=== Comparison drain1 R1 vs R2 ===\n");
    int min_len = d1_total < d1b_total ? d1_total : d1b_total;
    double max_diff = 0;
    int diff_pos = -1;
    int diff_count = 0;
    for (int i = 0; i < min_len; i++) {
        double d = fabs(d1_all[i] - d1b_all[i]);
        if (d > 1e-12) diff_count++;
        if (d > max_diff) { max_diff = d; diff_pos = i; }
    }
    printf("Samples with diff > 1e-12: %d / %d\n", diff_count, min_len);
    printf("Max diff: %.14f at pos %d\n", max_diff, diff_pos);
    if (diff_pos >= 0) {
        printf("  R1[%d]=%.10f  R2[%d]=%.10f\n", 
            diff_pos, d1_all[diff_pos], diff_pos, d1b_all[diff_pos]);
    }
    
    // Show first 10 samples of each drain
    printf("First 10 drain1 R1: ");
    for (int i = 0; i < 10 && i < d1_total; i++) printf("%.8f ", d1_all[i]);
    printf("\n");
    printf("First 10 drain1 R2: ");
    for (int i = 0; i < 10 && i < d1b_total; i++) printf("%.8f ", d1b_all[i]);
    printf("\n");
    
    return 0;
}
