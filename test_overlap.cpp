#include "CDSPResampler.h"
#include "r8bbase.h"
#include <cstdio>
#include <cmath>
#include <cstring>

using namespace r8b;

int main() {
    const int InLen = 1024;
    const double Src = 48000.0, Dst = 44100.0;
    
    CDSPResampler24 r(Src, Dst, InLen);
    
    double in[InLen];
    for (int i = 0; i < InLen; i++)
        in[i] = 0.5 * sin(2.0 * M_PI * 1000.0 * i / Src);
    
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    double* op;
    
    // Round 1
    r.process(in, InLen, op);
    
    double d1[16384];
    int d1_n = r.process(zeros, InLen, op);
    memcpy(d1, op, d1_n * sizeof(double));
    
    double d2[16384];
    int d2_n = r.process(zeros, InLen, op);
    memcpy(d2, op, d2_n * sizeof(double));
    
    printf("Drain-1: %d samples\n", d1_n);
    printf("Drain-2: %d samples\n", d2_n);
    
    // Show last 10 of drain-1
    printf("\nDrain-1 last 10:\n");
    for (int i = d1_n - 10; i < d1_n; i++)
        printf("  [%3d] %+.10f\n", i, d1[i]);
    
    // Show first 10 of drain-2
    printf("\nDrain-2 first 10:\n");
    for (int i = 0; i < 10 && i < d2_n; i++)
        printf("  [%3d] %+.10f\n", i, d2[i]);
    
    // Show drain-2 around where max occurs
    double d2_max = 0;
    int d2_max_pos = -1;
    for (int i = 0; i < d2_n; i++) {
        if (fabs(d2[i]) > d2_max) { d2_max = fabs(d2[i]); d2_max_pos = i; }
    }
    printf("\nDrain-2 max: %.10f at position %d\n", d2_max, d2_max_pos);
    printf("Drain-2 around max:\n");
    for (int i = d2_max_pos - 3; i <= d2_max_pos + 3 && i < d2_n; i++)
        printf("  [%3d] %+.10f\n", i, i >= 0 ? d2[i] : 0.0);
    
    // Check for repetition: does drain-2 beginning match drain-1 end?
    // Compare drain-1[last-N .. last-1] with drain-2[0 .. N-1]
    int check_len = d1_n < d2_n ? d1_n : d2_n;
    if (check_len > 20) check_len = 20;
    
    printf("\nOverlap check (d1 tail vs d2 head, %d samples):\n", check_len);
    double overlap_max_diff = 0;
    for (int i = 0; i < check_len; i++) {
        double d = fabs(d1[d1_n - check_len + i] - d2[i]);
        if (d > overlap_max_diff) overlap_max_diff = d;
        printf("  d1[%d]=%+.8f  d2[%d]=%+.8f  diff=%.10f\n",
            d1_n - check_len + i, d1[d1_n - check_len + i],
            i, d2[i], d);
    }
    printf("Max overlap diff: %.12f\n", overlap_max_diff);
    
    // Also compare: does drain-1[a..b] match drain-2[c..d] for any alignment?
    // Check if ANY segment in drain-1 repeats in drain-2
    printf("\nSearching for repeated segments...\n");
    int seg_len = d1_n < 50 ? d1_n : 50;
    double best_corr = 0;
    int best_shift = 0;
    for (int shift = 0; shift < d2_n - seg_len; shift++) {
        double corr = 0;
        for (int i = 0; i < seg_len; i++) {
            corr += d1[d1_n - seg_len + i] * d2[shift + i];
        }
        if (fabs(corr) > fabs(best_corr)) {
            best_corr = corr;
            best_shift = shift;
        }
    }
    printf("Best correlation of d1 last-%d with d2: %.10f at shift %d\n",
        seg_len, best_corr, best_shift);
    
    return 0;
}
