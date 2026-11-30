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
    
    // Input: a non-repeating pattern to make differences obvious
    double input[InLen];
    for (int i = 0; i < InLen; i++) {
        // Chirp from 100Hz to 4kHz, amplitude 0.5
        double t = (double)i / SrcRate;
        double freq = 100.0 + 3900.0 * i / (InLen - 1);
        double phase = 2.0 * M_PI * freq * t;
        input[i] = 0.5 * sin(phase);
    }
    
    const int MaxOut = InLen * 4;
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    
    // ---- Round 1 ----
    printf("=== Round 1 ===\n");
    
    double* op;
    int out1 = resampler.process(input, InLen, op);
    printf("After feed: out=%d\n", out1);
    
    // Drain until silence — collect all output
    double drain1_all[MaxOut * 10];
    int drain1_total = 0;
    for (int pass = 0; pass < 20; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n > 0 && drain1_total + n <= (int)(sizeof(drain1_all)/sizeof(double))) {
            memcpy(drain1_all + drain1_total, op, n * sizeof(double));
            drain1_total += n;
        }
        if (n == 0) break;
    }
    printf("Drain1 total: %d samples\n", drain1_total);
    
    // Second drain
    double drain2_all[MaxOut * 10];
    int drain2_total = 0;
    for (int pass = 0; pass < 20; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n > 0 && drain2_total + n <= (int)(sizeof(drain2_all)/sizeof(double))) {
            memcpy(drain2_all + drain2_total, op, n * sizeof(double));
            drain2_total += n;
        }
        if (n == 0) break;
    }
    printf("Drain2 total: %d samples\n", drain2_total);
    
    // Show last 6 of drain1 and drain2
    printf("Drain1 last 6: ");
    for (int i = drain1_total - 6; i < drain1_total; i++)
        printf("%.8f ", drain1_all[i]);
    printf("\n");
    
    printf("Drain2 last 6: ");
    if (drain2_total >= 6) {
        for (int i = drain2_total - 6; i < drain2_total; i++)
            printf("%.8f ", drain2_all[i]);
    }
    printf("\n");
    
    // Check if drain2 has significant non-zero content (repeated tail)
    double drain2_max = 0;
    for (int i = 0; i < drain2_total; i++) {
        if (fabs(drain2_all[i]) > drain2_max) drain2_max = fabs(drain2_all[i]);
    }
    printf("Drain2 max amplitude: %.10f\n", drain2_max);
    
    // ---- Round 2 after clear ----
    printf("\n=== Round 2 (after clear) ===\n");
    resampler.clear();
    
    out1 = resampler.process(input, InLen, op);
    printf("After feed: out=%d\n", out1);
    
    double drain1b_all[MaxOut * 10];
    int drain1b_total = 0;
    for (int pass = 0; pass < 20; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n > 0 && drain1b_total + n <= (int)(sizeof(drain1b_all)/sizeof(double))) {
            memcpy(drain1b_all + drain1b_total, op, n * sizeof(double));
            drain1b_total += n;
        }
        if (n == 0) break;
    }
    printf("Drain1 total: %d samples\n", drain1b_total);
    
    // Compare drain1 round1 vs round2
    printf("\n=== Comparison ===\n");
    int min_len = drain1_total < drain1b_total ? drain1_total : drain1b_total;
    double max_diff = 0;
    int diff_pos = -1;
    for (int i = 0; i < min_len; i++) {
        double d = fabs(drain1_all[i] - drain1b_all[i]);
        if (d > max_diff) { max_diff = d; diff_pos = i; }
    }
    printf("Max difference between rounds: %.12f at sample %d\n", max_diff, diff_pos);
    if (diff_pos >= 0) {
        printf("  Round1[%d]=%.10f  Round2[%d]=%.10f\n", 
            diff_pos, drain1_all[diff_pos], diff_pos, drain1b_all[diff_pos]);
    }
    
    // Also compare drain2 round1 vs drain1 round2 — if drain2 has old tail, 
    // it might match the beginning of drain1b
    if (drain2_total > 0 && drain1b_total > 0) {
        double corr_max = 0;
        for (int i = 0; i < min_len && i < drain2_total; i++) {
            double d = fabs(drain2_all[i] - drain1b_all[i]);
            if (d > corr_max) corr_max = d;
        }
        printf("Max diff (drain2_round1 vs drain1_round2) first %d samples: %.12f\n",
            min_len < drain2_total ? min_len : drain2_total, corr_max);
    }
    
    return 0;
}
