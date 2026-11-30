#include "CDSPResampler.h"
#include "r8bbase.h"
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>

using namespace r8b;

// Feed zeros and collect all output until silence
int drain_to_silence(CDSPResampler24& resampler, double* zeros, int zero_len,
                      double* out_buf, int out_cap) {
    int total = 0;
    for (int pass = 0; pass < 100; pass++) {
        double* op;
        int n = resampler.process(zeros, zero_len, op);
        if (n == 0) break;
        
        bool all_zero = true;
        for (int i = 0; i < n; i++) {
            if (fabs(op[i]) > 1e-15) { all_zero = false; break; }
        }
        
        if (total + n <= out_cap) {
            memcpy(out_buf + total, op, n * sizeof(double));
            total += n;
        }
        
        if (all_zero && total > 100) break;
    }
    return total;
}

int main() {
    const int InLen = 1024;
    const double SrcRate = 48000.0;
    const double DstRate = 44100.0;
    
    CDSPResampler24 resampler(SrcRate, DstRate, InLen);
    
    // Input: 1kHz tone at 0.5 amplitude (steady-state, non-decaying)
    double input[InLen];
    for (int i = 0; i < InLen; i++) {
        input[i] = 0.5 * sin(2.0 * M_PI * 1000.0 * i / SrcRate);
    }
    
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    
    const int OutCap = 200000;
    double* d1 = new double[OutCap];
    double* d2 = new double[OutCap];
    double* d1b = new double[OutCap];
    
    // ==================== Round 1 ====================
    printf("========== Round 1 ==========\n");
    
    double* op;
    int feed_out = resampler.process(input, InLen, op);
    printf("feed(1024 frames): output=%d samples\n", feed_out);
    
    // Drain 1
    int d1_total = drain_to_silence(resampler, zeros, InLen, d1, OutCap);
    printf("drain-1:        %5d samples\n", d1_total);
    printf("  last-6: ");
    if (d1_total >= 6) {
        for (int i = d1_total - 6; i < d1_total; i++)
            printf("%+.8f ", d1[i]);
    }
    printf("\n");
    
    // Drain 2
    int d2_total = drain_to_silence(resampler, zeros, InLen, d2, OutCap);
    printf("drain-2:        %5d samples\n", d2_total);
    printf("  last-6: ");
    if (d2_total >= 6) {
        for (int i = d2_total - 6; i < d2_total; i++)
            printf("%+.8f ", d2[i]);
    }
    printf("\n");
    
    // Check if drain-2 has significant non-zero content (repeated tail)
    double d2_max = 0;
    for (int i = 0; i < d2_total; i++)
        if (fabs(d2[i]) > d2_max) d2_max = fabs(d2[i]);
    printf("  max-abs: %.12f\n", d2_max);
    
    // ==================== Round 2 (after clear) ====================
    printf("\n========== Round 2 (clear + restart) ==========\n");
    resampler.clear();
    
    feed_out = resampler.process(input, InLen, op);
    printf("feed(1024 frames): output=%d samples\n", feed_out);
    
    // Drain 1
    int d1b_total = drain_to_silence(resampler, zeros, InLen, d1b, OutCap);
    printf("drain-1:        %5d samples\n", d1b_total);
    printf("  last-6: ");
    if (d1b_total >= 6) {
        for (int i = d1b_total - 6; i < d1b_total; i++)
            printf("%+.8f ", d1b[i]);
    }
    printf("\n");
    
    // ==================== Comparison ====================
    printf("\n========== Comparison ==========\n");
    printf("drain-1 R1 vs R2: count %d vs %d  %s\n",
        d1_total, d1b_total,
        d1_total == d1b_total ? "MATCH" : "DIFFER");
    
    if (d1_total == d1b_total && d1_total > 0) {
        double max_diff = 0;
        int diff_pos = -1;
        for (int i = 0; i < d1_total; i++) {
            double d = fabs(d1[i] - d1b[i]);
            if (d > max_diff) { max_diff = d; diff_pos = i; }
        }
        printf("drain-1 max sample diff: %.14f", max_diff);
        if (diff_pos >= 0)
            printf(" @[%d] R1=%.10f R2=%.10f", diff_pos, d1[diff_pos], d1b[diff_pos]);
        printf("\n");
        printf("drain-1 content: %s\n", max_diff < 1e-12 ? "IDENTICAL" : "DIFFERS");
    }
    
    printf("\ndrain-2 R1 non-zero: %s\n", d2_max > 1e-10 ? "YES (repeated tail!)" : "NO (clean)");
    
    // ==================== Summary Table ====================
    printf("\n========== Summary Table ==========\n");
    printf("%-12s %8s  %s\n", "Phase", "Samples", "Last-6 Amplitudes");
    printf("%-12s %8s  %s\n", "------------", "--------", "--------------------------------------------------");
    
    auto print_row = [](const char* label, int count, double* buf) {
        printf("%-12s %8d  ", label, count);
        if (count >= 6) {
            for (int i = count - 6; i < count; i++)
                printf("%+.8f ", buf[i]);
        }
        printf("\n");
    };
    
    print_row("R1.drain-1", d1_total, d1);
    print_row("R1.drain-2", d2_total, d2);
    print_row("R2.drain-1", d1b_total, d1b);
    
    delete[] d1;
    delete[] d2;
    delete[] d1b;
    
    return 0;
}
