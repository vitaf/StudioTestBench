// GPU: загрузить .bion, гонять тики, на тиках 1/2/5/10 сравнить V_m с CPU-снапшотами.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <dlfcn.h>
#include "bion_loader.h"

int main() {
    const char* path = getenv("CONNECTOME_BION");
    const char* so = getenv("BIOCORE_GPU_BACKEND_SO");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    if (!so) so = "/home/mindcopy/workarea/develop/MindCopy/BioNeuronCore/build/libbiocore_gpu_backend.so";
    void* h = dlopen(so, RTLD_NOW);
    if (!h) { printf("[GPU] dlopen FAIL: %s\n", dlerror()); return 1; }
    auto create = (void*(*)())dlsym(h, "gpu_backend_create");
    auto load_bion = (int(*)(void*,const char*))dlsym(h, "gpu_backend_load_bion");
    auto run_tick = (void(*)(void*,float))dlsym(h, "gpu_backend_run_tick");
    auto bion_data = (void*(*)(void*))dlsym(h, "gpu_backend_bion_data");
    void* sim = create();
    int rc = load_bion(sim, path);
    BionData* gpu = (BionData*)bion_data(sim);
    printf("[GPU] rc=%d seg=%u\n", rc, gpu->num_segments); fflush(stdout);

    int snaps[] = {1, 2, 5, 10};
    int si = 0;
    for (int t = 1; t <= 10; t++) {
        run_tick(sim, 0.1f);
        if (si < 4 && t == snaps[si]) {
            char fn[64]; snprintf(fn, sizeof(fn), "/tmp/cpu_snap_%d.bin", t);
            FILE* f = fopen(fn, "rb");
            uint32_t n = 0; fread(&n, sizeof(uint32_t), 1, f);
            float max_delta = 0.0f;
            for (uint32_t i = 0; i < n && i < gpu->num_segments; i++) {
                float cv; fread(&cv, 4, 1, f);
                float d = fabsf(cv - gpu->segments[i].V_m);
                if (d > max_delta) max_delta = d;
            }
            fclose(f);
            printf("[GPU] t=%d max_delta=%.6f mV\n", t, max_delta); fflush(stdout);
            si++;
        }
    }
    return 0;
}
