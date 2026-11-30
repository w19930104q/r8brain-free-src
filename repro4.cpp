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
    
    // Input: non-repeating pattern, amplitude 0.8
    double input[InLen];
    for (int i = 0; i < InLen; i++) {
        double t = (double)i / SrcRate;
        double freq = 200.0 + 3800.0 * i / (InLen - 1);
        input[i] = 0.8 * sin(2.0 * M_PI * freq * t);
    }
    
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    double* op;
    
    // === Round 1 ===
    printf("=== Round 1: feed -> drain1 -> drain2 ===\n");
    
    // Step 1: feed 1024
    int feed_out = resampler.process(input, InLen, op);
    printf("feed(1024): out=%d\n", feed_out);
    
    // Step 2: first drain — feed zeros and collect ALL output until silence
    printf("\n--- Drain 1 ---\n");
    double d1[200000];
    int d1_total = 0;
    int d1_passes = 0;
    for (int pass = 0; pass < 50; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n == 0 && d1_passes > 0) break;
        if (d1_total + n <= 200000) {
            memcpy(d1 + d1_total, op, n * sizeof(double));
            d1_total += n;
        }
        d1_passes++;
        
        // Check if all zeros
        if (n > 0) {
            bool all_zero = true;
            for (int i = 0; i < n; i++) {
                if (fabs(op[i]) > 1e-15) { all_zero = false; break; }
            }
            if (all_zero && d1_total > 1000) break;
        }
    }
    printf("Drain1: %d samples, %d passes\n", d1_total, d1_passes);
    printf("Last 6: ");
    int start = d1_total - 6; if (start < 0) start = 0;
    for (int i = start; i < d1_total; i++) printf("%.10f ", d1[i]);
    printf("\n");
    // Find max in last 200 samples
    double tail_max = 0;
    int tail_start2 = d1_total - 200; if (tail_start2 < 0) tail_start2 = 0;
    for (int i = tail_start2; i < d1_total; i++)
        if (fabs(d1[i]) > tail_max) tail_max = fabs(d1[i]);
    printf("Tail max (last 200): %.12f\n", tail_max);
    
    // Step 3: second drain
    printf("\n--- Drain 2 ---\n");
    double d2[200000];
    int d2_total = 0;
    for (int pass = 0; pass < 50; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n == 0) break;
        if (d2_total + n <= 200000) {
            memcpy(d2 + d2_total, op, n * sizeof(double));
            d2_total += n;
        }
    }
    printf("Drain2: %d samples\n", d2_total);
    printf("Last 6: ");
    start = d2_total - 6; if (start < 0) start = 0;
    for (int i = start; i < d2_total; i++) printf("%.10f ", d2[i]);
    printf("\n");
    // Check if drain2 has significant non-zero content
    double d2_max = 0;
    int d2_max_pos = -1;
    for (int i = 0; i < d2_total; i++) {
        if (fabs(d2[i]) > d2_max) { d2_max = fabs(d2[i]); d2_max_pos = i; }
    }
    printf("Drain2 max amplitude: %.12f at pos %d\n", d2_max, d2_max_pos);
    if (d2_max_pos >= 0) {
        printf("  D2[%d] = %.10f\n", d2_max_pos, d2[d2_max_pos]);
    }
    
    // === Round 2: clear and redo ===
    printf("\n=== Round 2: clear -> feed -> drain1 ===\n");
    resampler.clear();
    
    feed_out = resampler.process(input, InLen, op);
    printf("feed(1024): out=%d\n", feed_out);
    
    double d1b[200000];
    int d1b_total = 0;
    for (int pass = 0; pass < 50; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n == 0 && d1b_total > 0) break;
        if (d1b_total + n <= 200000) {
            memcpy(d1b + d1b_total, op, n * sizeof(double));
            d1b_total += n;
        }
        if (n > 0) {
            bool all_zero = true;
            for (int i = 0; i < n; i++) {
                if (fabs(op[i]) > 1e-15) { all_zero = false; break; }
            }
            if (all_zero && d1b_total > 1000) break;
        }
    }
    printf("Drain1: %d samples\n", d1b_total);
    printf("Last 6: ");
    start = d1b_total - 6; if (start < 0) start = 0;
    for (int i = start; i < d1b_total; i++) printf("%.10f ", d1b[i]);
    printf("\n");
    
    // === Compare ===
    printf("\n=== Comparison ===\n");
    printf("d1_total=%d  d1b_total=%d\n", d1_total, d1b_total);
    
    // Compare every sample between d1 and d1b
    int cmp_len = d1_total < d1b_total ? d1_total : d1b_total;
    int diff_count = 0;
    double max_diff = 0;
    int max_diff_pos = -1;
    for (int i = 0; i < cmp_len; i++) {
        double d = fabs(d1[i] - d1b[i]);
        if (d > 1e-12) {
            diff_count++;
            if (d > max_diff) { max_diff = d; max_diff_pos = i; }
        }
    }
    printf("Diffs > 1e-12: %d / %d\n", diff_count, cmp_len);
    printf("Max diff: %.14f", max_diff);
    if (max_diff_pos >= 0) printf(" at pos %d: R1=%.10f R2=%.10f", 
        max_diff_pos, d1[max_diff_pos], d1b[max_diff_pos]);
    printf("\n");
    
    if (max_diff > 1e-10) {
        printf("\n*** BUG CONFIRMED: Drain outputs differ between rounds! ***\n");
    } else {
        printf("\nDrain outputs match between rounds.\n");
    }
    
    // Also check if drain2 has repeating content from drain1 tail
    if (d2_total > 0 && d2_max > 1e-10) {
        printf("\n*** BUG: Drain2 has non-zero content (repeated tail)! ***\n");
    }
    
    return 0;
}
