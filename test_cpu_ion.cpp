// CPU: вывести ионы (intra/extra) первых сегментов.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "bion_loader.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    BionData d; memset(&d, 0, sizeof(d));
    int rc = bion_load_host(path, &d);
    printf("[CPU-ION] rc=%d seg=%u\n", rc, d.num_segments);
    for (uint32_t i = 0; i < 3; i++) {
        printf("seg=%u vm=%.4f mc=%u  intra(K=%.4f Na=%.4f Ca=%.4f Cl=%.4f)  extra(K=%.4f Na=%.4f)\n",
            i, d.segments[i].V_m, d.segments[i].modifier_count,
            d.segments[i].intra_ions[0], d.segments[i].intra_ions[1],
            d.segments[i].intra_ions[2], d.segments[i].intra_ions[3],
            d.segments[i].extra_ions[0], d.segments[i].extra_ions[1]);
    }
    bion_unload_host(&d);
    return 0;
}
