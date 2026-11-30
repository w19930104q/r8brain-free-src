#include "CDSPResampler.h"
#include "r8bbase.h"
#include <cstdio>
#include <cmath>
#include <cstring>

using namespace r8b;

void print_last6(const char* label, double* buf, int count) {
    printf("%s: count=%d  last6=[", label, count);
    if (count >= 6) {
        for (int i = count - 6; i < count; i++)
            printf("%.10f%s", buf[i], i < count - 1 ? ", " : "");
    } else if (count > 0) {
        for (int i = 0; i < count; i++)
            printf("%.10f%s", buf[i], i < count - 1 ? ", " : "");
    }
    printf("]\n");
}

int main() {
    const int InLen = 1024;
    const double SrcRate = 48000.0;
    const double DstRate = 44100.0;
    
    CDSPResampler24 resampler(SrcRate, DstRate, InLen);
    
    // Input: sine wave at 1kHz, amplitude 0.5
    double input[InLen];
    for (int i = 0; i < InLen; i++) {
        input[i] = 0.5 * sin(2.0 * M_PI * 1000.0 * i / SrcRate);
    }
    
    // Buffer for collecting drain output
    const int MaxOut = InLen * 2;
    double drain_buf[MaxOut * 4]; // plenty of space
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    
    printf("=== Round 1 ===\n");
    
    // Feed 1024 samples
    double* op;
    int out1 = resampler.process(input, InLen, op);
    printf("After feed 1024: output count=%d\n", out1);
    print_last6("  feed_out", op, out1);
    
    // First drain: feed zeros
    int total_drain1 = 0;
    double* drain1_ptr = drain_buf;
    for (int pass = 0; pass < 4; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n > 0) {
            memcpy(drain1_ptr, op, n * sizeof(double));
            drain1_ptr += n;
            total_drain1 += n;
        }
    }
    print_last6("  drain1", drain_buf, total_drain1);
    
    // Second drain: feed more zeros
    int total_drain2 = 0;
    double drain2_buf[MaxOut * 4];
    double* drain2_ptr = drain2_buf;
    for (int pass = 0; pass < 4; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n > 0) {
            memcpy(drain2_ptr, op, n * sizeof(double));
            drain2_ptr += n;
            total_drain2 += n;
        }
    }
    print_last6("  drain2", drain2_buf, total_drain2);
    
    // Clear and redo
    printf("\n=== Round 2 (after clear) ===\n");
    resampler.clear();
    
    out1 = resampler.process(input, InLen, op);
    printf("After feed 1024: output count=%d\n", out1);
    print_last6("  feed_out", op, out1);
    
    total_drain1 = 0;
    drain1_ptr = drain_buf;
    memset(drain_buf, 0, sizeof(drain_buf));
    for (int pass = 0; pass < 4; pass++) {
        int n = resampler.process(zeros, InLen, op);
        if (n > 0) {
            memcpy(drain1_ptr, op, n * sizeof(double));
            drain1_ptr += n;
            total_drain1 += n;
        }
    }
    print_last6("  drain1", drain_buf, total_drain1);
    
    // Compare drain1 round1 vs drain1 round2
    printf("\n=== Comparison: Round1 drain1 vs Round2 drain1 ===\n");
    
    return 0;
}
