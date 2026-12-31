/* Opening a long M4A and reading its length in the browser must not jump
 * through the file for every byte of its sample table: a folder of 64 two-hour
 * tracks froze the R36 Ultra for 98 s. Counts the jumps (fseeko is wrapped by
 * the linker, see test/m4a_open.sh).
 * m4a_open <good files...> -- <files that are no audio...> */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include "../src/od2.h"
#include "../src/m4a.h"

static long g_seeks;
int __real_fseeko(FILE *f, off_t off, int whence);
int __wrap_fseeko(FILE *f, off_t off, int whence) { g_seeks++; return __real_fseeko(f, off, whence); }

int main(int argc, char **argv) {
    int bad = 0, i = 1;
    for (; i < argc && strcmp(argv[i], "--"); i++) {
        g_seeks = 0;
        M4aDec *m = m4a_open(argv[i]);
        if (!m) { fprintf(stderr, "%s: does not open\n", argv[i]); return 1; }
        long open = g_seeks;
        double real = (double)m4a_length(m) / m4a_rate(m);
        m4a_close(m);
        g_seeks = 0;
        double est = decoder_estimate_seconds(argv[i], 2000000);
        printf("m4a_open: %s %.1f s: %ld jumps to open; length %.1f s with %ld jumps\n", argv[i], real, open, est, g_seeks);
        if (open > 5000) { fprintf(stderr, "%s: %ld jumps to open\n", argv[i], open); bad = 1; }
        if (g_seeks > 200) { fprintf(stderr, "%s: %ld jumps for the length\n", argv[i], g_seeks); bad = 1; }
        /* ffmpeg leaves a gap of some ms at every join of the long files */
        if (fabs(est - real) > 0.2 + real * 0.001) { fprintf(stderr, "%s: length %.2f s, real %.2f s\n", argv[i], est, real); bad = 1; }
    }
    for (i++; i < argc; i++) {
        double est = decoder_estimate_seconds(argv[i], 2000000);
        if (est != -1) { fprintf(stderr, "%s: no audio, but a length of %.2f s\n", argv[i], est); bad = 1; }
    }
    if (!bad) puts("m4a_open: ok");
    return bad;
}
