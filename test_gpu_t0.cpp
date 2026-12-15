// GPU: dlopen .so, load_bion, сохранить V_m на тике 0 для сравнения с CPU.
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
    if (!h) { printf("[GPU-T0] dlopen FAIL: %s\n", dlerror()); return 1; }
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    printf("[GPU-T0] rc=%d\n", rc); fflush(stdout);
    BionData* gpu = (BionData*)bion_data(sim);
    printf("[GPU-T0] seg=%u\n", gpu->num_segments); fflush(stdout);
    FILE* f = fopen("/tmp/gpu_vm_t0.bin", "wb");
    fwrite(&gpu->num_segments, sizeof(uint32_t), 1, f);
    for (uint32_t i = 0; i < gpu->num_segments; i++) { float vm = gpu->segments[i].V_m; fwrite(&vm, 4, 1, f); }
    fclose(f);
    printf("[GPU-T0] saved\n");
    return 0;
}
