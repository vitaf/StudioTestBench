// GPU: вывести ионы (intra/extra) + V_m первых сегментов.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include "bion_loader.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    const char* so = getenv("BIOCORE_GPU_BACKEND_SO");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    if (!so) so = "/home/mindcopy/workarea/develop/MindCopy/BioNeuronCore/build/libbiocore_gpu_backend.so";
    void* h = dlopen(so, RTLD_NOW);
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    BionData* d = (BionData*)bion_data(sim);
    printf("[GPU-ION] rc=%d seg=%u\n", rc, d->num_segments);
    for (uint32_t i = 0; i < 3; i++) {
        printf("seg=%u vm=%.4f mc=%u  intra(K=%.4f Na=%.4f Ca=%.4f Cl=%.4f)  extra(K=%.4f Na=%.4f)\n",
            i, d->segments[i].V_m, d->segments[i].modifier_count,
            d->segments[i].intra_ions[0], d->segments[i].intra_ions[1],
            d->segments[i].intra_ions[2], d->segments[i].intra_ions[3],
            d->segments[i].extra_ions[0], d->segments[i].extra_ions[1]);
    }
    return 0;
}
