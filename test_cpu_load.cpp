// Диагностика: изолированная CPU-загрузка .bion (bion_load_host) — работает ли libbiocore_gcc.a.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "bion_loader.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    BionData d; memset(&d, 0, sizeof(d));
    int rc = bion_load_host(path, &d);
    printf("[CPU-LOAD] rc=%d seg=%u syn=%u conn=%u\n", rc, d.num_segments, d.num_synapses, d.num_connections);
    fflush(stdout);
    bion_unload_host(&d);
    printf("[CPU-LOAD] DONE\n");
    return 0;
}
