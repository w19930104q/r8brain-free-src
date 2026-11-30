#include "CDSPResampler.h"
#include "r8bbase.h"
#include <cstdio>
#include <cmath>
#include <cstring>

using namespace r8b;

int drain_all(CDSPResampler& r, double* zeros, int zlen, double* out, int cap) {
    int total = 0;
    for (int pass = 0; pass < 100; pass++) {
        double* op;
        int n = r.process(zeros, zlen, op);
        if (n == 0) break;
        if (total + n <= cap) {
            memcpy(out + total, op, n * sizeof(double));
            total += n;
        }
        bool z = true;
        for (int i = 0; i < n; i++) if (fabs(op[i]) > 1e-15) { z = false; break; }
        if (z && total > 100) break;
    }
    return total;
}

int main() {
    const int InLen = 1024;
    const double Src = 48000.0, Dst = 44100.0;
    
    // Try minimum-phase filter
    printf("=== min-phase 48k->44.1k ===\n");
    CDSPResampler r_min(Src, Dst, InLen, 2.0, 206.91, fprMinPhase);
    
    double in[InLen];
    for (int i = 0; i < InLen; i++)
        in[i] = 0.5 * sin(2.0 * M_PI * 1000.0 * i / Src);
    
    double zeros[InLen]; memset(zeros, 0, sizeof(zeros));
    double d1[200000], d2[200000], d1b[200000];
    double* op;
    
    // R1
    r_min.process(in, InLen, op);
    int n1 = drain_all(r_min, zeros, InLen, d1, 200000);
    double d1_last[6] = {0};
    if (n1 >= 6) memcpy(d1_last, d1 + n1 - 6, 6*sizeof(double));
    printf("R1.drain-1: %5d  last6=[%.6f %.6f %.6f %.6f %.6f %.6f]\n",
        n1, d1_last[0],d1_last[1],d1_last[2],d1_last[3],d1_last[4],d1_last[5]);
    
    int n2 = drain_all(r_min, zeros, InLen, d2, 200000);
    double d2_last[6] = {0};
    if (n2 >= 6) memcpy(d2_last, d2 + n2 - 6, 6*sizeof(double));
    printf("R1.drain-2: %5d  last6=[%.6f %.6f %.6f %.6f %.6f %.6f]\n",
        n2, d2_last[0],d2_last[1],d2_last[2],d2_last[3],d2_last[4],d2_last[5]);
    
    double d2_max = 0;
    for (int i = 0; i < n2; i++) if (fabs(d2[i]) > d2_max) d2_max = fabs(d2[i]);
    
    // clear + R2
    r_min.clear();
    r_min.process(in, InLen, op);
    int n1b = drain_all(r_min, zeros, InLen, d1b, 200000);
    double d1b_last[6] = {0};
    if (n1b >= 6) memcpy(d1b_last, d1b + n1b - 6, 6*sizeof(double));
    printf("R2.drain-1: %5d  last6=[%.6f %.6f %.6f %.6f %.6f %.6f]\n",
        n1b, d1b_last[0],d1b_last[1],d1b_last[2],d1b_last[3],d1b_last[4],d1b_last[5]);
    
    // compare
    double maxd = 0;
    int nd = n1 < n1b ? n1 : n1b;
    for (int i = 0; i < nd; i++) {
        double d = fabs(d1[i] - d1b[i]);
        if (d > maxd) maxd = d;
    }
    printf("R1-vs-R2 drain-1 max diff: %.14f  (%s)  drain-2 max: %.12f (%s)\n",
        maxd, maxd < 1e-12 ? "OK" : "DIFFER!",
        d2_max, d2_max < 1e-10 ? "clean" : "REPEATED TAIL!");
    
    printf("\n=== Table ===\n");
    printf("%-14s %7s  %s\n", "Phase", "Count", "Last-6");
    printf("R1.drain-1   %7d  [%.6f %.6f %.6f %.6f %.6f %.6f]\n",
        n1, d1_last[0],d1_last[1],d1_last[2],d1_last[3],d1_last[4],d1_last[5]);
    printf("R1.drain-2   %7d  [%.6f %.6f %.6f %.6f %.6f %.6f]\n",
        n2, d2_last[0],d2_last[1],d2_last[2],d2_last[3],d2_last[4],d2_last[5]);
    printf("R2.drain-1   %7d  [%.6f %.6f %.6f %.6f %.6f %.6f]\n",
        n1b, d1b_last[0],d1b_last[1],d1b_last[2],d1b_last[3],d1b_last[4],d1b_last[5]);
    
    return 0;
}
