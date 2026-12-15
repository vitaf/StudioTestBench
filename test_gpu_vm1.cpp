// GPU: 1 тик, сохранить V_m + reserved1[0] + segment_type + neuron_id для сравнения.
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
    if (!h) { printf("[GPU-VM1] dlopen FAIL\n"); return 1; }
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto run_tick = (void(*)(void*,float))dlsym(h, "gpu_backend_run_tick");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    BionData* d = (BionData*)bion_data(sim);
    printf("[GPU-VM1] rc=%d seg=%u\n", rc, d->num_segments); fflush(stdout);
    run_tick(sim, 0.1f);
    FILE* f = fopen("/tmp/gpu_vm1.bin", "wb");
    fwrite(&d->num_segments, sizeof(uint32_t), 1, f);
    uint32_t n_tomb = 0;
    for (uint32_t i = 0; i < d->num_segments; i++) {
        float vm = d->segments[i].V_m;
        int32_t r1 = d->segments[i].reserved1[0];
        uint8_t st = d->segments[i].segment_type;
        uint32_t nid = d->segments[i].neuron_id;
        if (r1 != 0) n_tomb++;
        fwrite(&vm, 4, 1, f); fwrite(&r1, 4, 1, f); fwrite(&st, 1, 1, f); fwrite(&nid, 4, 1, f);
    }
    fclose(f);
    printf("[GPU-VM1] tombstones=%u saved\n", n_tomb); fflush(stdout);
    return 0;
}
