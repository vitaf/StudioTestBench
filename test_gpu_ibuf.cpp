// GPU: 1 тик, сохранить I_buffer (double) для сравнения с CPU.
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
    if (!h) { printf("[GPU-IBUF] dlopen FAIL\n"); return 1; }
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto run_tick = (void(*)(void*,float))dlsym(h, "gpu_backend_run_tick");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    BionData* d = (BionData*)bion_data(sim);
    printf("[GPU-IBUF] rc=%d seg=%u\n", rc, d->num_segments); fflush(stdout);
    run_tick(sim, 0.1f);
    FILE* f = fopen("/tmp/gpu_ibuf.bin", "wb");
    fwrite(&d->num_segments, sizeof(uint32_t), 1, f);
    for (uint32_t i = 0; i < d->num_segments; i++) { double ib = d->segments[i].I_buffer; fwrite(&ib, 8, 1, f); }
    fclose(f);
    printf("[GPU-IBUF] saved\n");
    return 0;
}
