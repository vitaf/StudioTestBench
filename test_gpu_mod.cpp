// GPU: сохранить плотности модов (density + state[0]) всех сегментов для сравнения с CPU.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include "bion_loader.h"
#include "modifier_helpers.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    const char* so = getenv("BIOCORE_GPU_BACKEND_SO");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    if (!so) so = "/home/mindcopy/workarea/develop/MindCopy/BioNeuronCore/build/libbiocore_gpu_backend.so";
    void* h = dlopen(so, RTLD_NOW);
    if (!h) { printf("[GPU-MOD] dlopen FAIL\n"); return 1; }
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    BionData* d = (BionData*)bion_data(sim);
    printf("[GPU-MOD] rc=%d seg=%u\n", rc, d->num_segments); fflush(stdout);
    FILE* f = fopen("/tmp/gpu_mod.bin", "wb");
    fwrite(&d->num_segments, sizeof(uint32_t), 1, f);
    double sum_density = 0.0; uint64_t total_mods = 0;
    for (uint32_t i = 0; i < d->num_segments; i++) {
        uint8_t mc = d->segments[i].modifier_count;
        fwrite(&mc, sizeof(uint8_t), 1, f);
        for (uint8_t j = 0; j < mc; j++) {
            const Modifier* m = &seg_modifier(&d->segments[i], j);
            uint8_t t = m->type; float den = (float)m->density; float st = m->state[0];
            fwrite(&t, 1, 1, f); fwrite(&den, 4, 1, f); fwrite(&st, 4, 1, f);
            sum_density += m->density; total_mods++;
        }
    }
    fclose(f);
    printf("[GPU-MOD] total_mods=%llu sum_density=%.6f saved\n", (unsigned long long)total_mods, sum_density); fflush(stdout);
    return 0;
}
