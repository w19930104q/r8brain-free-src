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
    
    // 1kHz tone at 0.5 amplitude
    double in[InLen];
    for (int i = 0; i < InLen; i++)
        in[i] = 0.5 * sin(2.0 * M_PI * 1000.0 * i / Src);
    
    double zeros[InLen];
    memset(zeros, 0, sizeof(zeros));
    
    // ===== Round 1 =====
    printf("===== Round 1 =====\n");
    
    double* op;
    int feed_n = r.process(in, InLen, op);
    printf("feed 1024: out=%d\n", feed_n);
    
    // Drain 1: single process() call with zeros
    double d1_buf[16384];
    int d1_n = r.process(zeros, InLen, op);
    memcpy(d1_buf, op, d1_n * sizeof(double));
    printf("drain-1: %d samples\n", d1_n);
    
    double d1_last6[6] = {0};
    if (d1_n >= 6) memcpy(d1_last6, op + d1_n - 6, 6*sizeof(double));
    printf("  last6: [%.8f %.8f %.8f %.8f %.8f %.8f]\n",
        d1_last6[0],d1_last6[1],d1_last6[2],d1_last6[3],d1_last6[4],d1_last6[5]);
    
    // Drain 2: another single process() call with zeros
    double d2_buf[16384];
    int d2_n = r.process(zeros, InLen, op);
    memcpy(d2_buf, op, d2_n * sizeof(double));
    printf("drain-2: %d samples\n", d2_n);
    
    double d2_last6[6] = {0};
    if (d2_n >= 6) memcpy(d2_last6, op + d2_n - 6, 6*sizeof(double));
    printf("  last6: [%.8f %.8f %.8f %.8f %.8f %.8f]\n",
        d2_last6[0],d2_last6[1],d2_last6[2],d2_last6[3],d2_last6[4],d2_last6[5]);
    
    // Check if drain-2 has non-zero content (repeated tail)
    double d2_max = 0;
    for (int i = 0; i < d2_n; i++)
        if (fabs(d2_buf[i]) > d2_max) d2_max = fabs(d2_buf[i]);
    printf("  max-abs: %.12f\n", d2_max);
    
    // ===== Round 2 after clear =====
    printf("\n===== Round 2 (clear + restart) =====\n");
    r.clear();
    
    feed_n = r.process(in, InLen, op);
    printf("feed 1024: out=%d\n", feed_n);
    
    double d1b_buf[16384];
    int d1b_n = r.process(zeros, InLen, op);
    memcpy(d1b_buf, op, d1b_n * sizeof(double));
    printf("drain-1: %d samples\n", d1b_n);
    
    double d1b_last6[6] = {0};
    if (d1b_n >= 6) memcpy(d1b_last6, op + d1b_n - 6, 6*sizeof(double));
    printf("  last6: [%.8f %.8f %.8f %.8f %.8f %.8f]\n",
        d1b_last6[0],d1b_last6[1],d1b_last6[2],d1b_last6[3],d1b_last6[4],d1b_last6[5]);
    
    // ===== Comparison =====
    printf("\n===== Comparison =====\n");
    
    if (d1_n == d1b_n) {
        double maxd = 0;
        for (int i = 0; i < d1_n; i++) {
            double d = fabs(d1_buf[i] - d1b_buf[i]);
            if (d > maxd) maxd = d;
        }
        printf("R1.drain-1 vs R2.drain-1: count=%d vs %d MATCH, max-diff=%.14f %s\n",
            d1_n, d1b_n, maxd, maxd < 1e-12 ? "OK" : "DIFFER!");
    } else {
        printf("R1.drain-1 vs R2.drain-1: count=%d vs %d DIFFER!\n", d1_n, d1b_n);
    }
    
    printf("R1.drain-2 non-zero: %s\n", d2_max > 1e-10 ? "YES (repeated!)" : "NO (clean)");
    
    // ===== Table =====
    printf("\n===== Summary Table =====\n");
    printf("%-14s %7s  %s\n", "Phase", "Samples", "Last-6 Amplitudes");
    printf("%-14s %7s  %s\n", "--------------", "-------", "----------------------------------------");
    
    auto row = [](const char* label, int n, double* last6) {
        printf("%-14s %7d  [%+.8f %+.8f %+.8f %+.8f %+.8f %+.8f]\n",
            label, n, last6[0],last6[1],last6[2],last6[3],last6[4],last6[5]);
    };
    
    row("R1.drain-1", d1_n, d1_last6);
    row("R1.drain-2", d2_n, d2_last6);
    row("R2.drain-1", d1b_n, d1b_last6);
    
    return 0;
}
