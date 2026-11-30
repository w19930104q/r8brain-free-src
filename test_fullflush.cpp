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
    double zeros[InLen]; memset(zeros, 0, sizeof(zeros));
    double* op;
    
    r.process(in, InLen, op);
    
    // Drain repeatedly, tracking max amplitude each time
    printf("%-12s %8s %14s %s\n", "Drain", "Samples", "Max-Abs", "Last-6");
    printf("%-12s %8s %14s %s\n", "------", "-------", "-------", "------");
    
    double all_bufs[10][16384];
    int all_counts[10];
    
    for (int d = 0; d < 10; d++) {
        int n = r.process(zeros, InLen, op);
        if (n == 0) break;
        memcpy(all_bufs[d], op, n * sizeof(double));
        all_counts[d] = n;
        
        double maxv = 0;
        for (int i = 0; i < n; i++)
            if (fabs(op[i]) > maxv) maxv = fabs(op[i]);
        
        double l6[6] = {0};
        if (n >= 6) memcpy(l6, op + n - 6, 6*sizeof(double));
        
        char label[16];
        snprintf(label, sizeof(label), "drain-%d", d+1);
        printf("%-12s %8d %14.10f [%+.6f %+.6f %+.6f %+.6f %+.6f %+.6f]\n",
            label, n, maxv, l6[0],l6[1],l6[2],l6[3],l6[4],l6[5]);
        
        if (maxv < 1e-12 && d >= 2) break;
    }
    
    // Now clear and redo, checking only drain-1 vs drain-1
    printf("\n--- After clear + redo ---\n");
    r.clear();
    r.process(in, InLen, op);
    int n1b = r.process(zeros, InLen, op);
    
    printf("R2.drain-1: %d samples\n", n1b);
    // Compare with R1.drain-1
    double maxd = 0;
    for (int i = 0; i < n1b && i < all_counts[0]; i++) {
        double d = fabs(op[i] - all_bufs[0][i]);
        if (d > maxd) maxd = d;
    }
    printf("R1.drain-1 vs R2.drain-1 max diff: %.14f %s\n", 
        maxd, maxd < 1e-12 ? "OK (no cross-session leakage)" : "BUG!");
    
    return 0;
}
