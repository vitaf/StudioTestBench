// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// Диагностический мини-тест: load полной морфологии в GPU-бэкенд + 50 тиков,
// чтобы поймать, на каком тике/ядре появляется CUDA:700.
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include "bion_loader.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    const char* so = getenv("BIOCORE_GPU_BACKEND_SO");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    if (!so) so = "/home/mindcopy/workarea/develop/MindCopy/BioNeuronCore/build/libbiocore_gpu_backend.so";
    void* h = dlopen(so, RTLD_NOW);
    if (!h) { printf("[TEST] dlopen FAIL: %s\n", dlerror()); return 1; }
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto destroy = (void(*)(void*))dlsym(h, "gpu_backend_destroy");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto run_tick = (void(*)(void*,float))dlsym(h, "gpu_backend_run_tick");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    printf("[TEST] load rc=%d\n", rc); fflush(stdout);
    BionData* d = (BionData*)bion_data(sim);
    printf("[TEST] seg=%u syn=%u conn=%u\n", d->num_segments, d->num_synapses, d->num_connections); fflush(stdout);
    for (int t = 0; t < 50; t++) {
        printf("[TEST] tick %d...\n", t); fflush(stdout);
        run_tick(sim, 0.1f);
        printf("[TEST] tick %d done\n", t); fflush(stdout);
    }
    destroy(sim);
    printf("[TEST] ALL DONE\n");
    return 0;
}
