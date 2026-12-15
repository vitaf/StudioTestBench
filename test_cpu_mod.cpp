// CPU: сохранить плотности модов (density + state[0]) всех сегментов для сравнения с GPU.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "bion_loader.h"
#include "modifier_helpers.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    BionData d; memset(&d, 0, sizeof(d));
    int rc = bion_load_host(path, &d);
    printf("[CPU-MOD] rc=%d seg=%u\n", rc, d.num_segments); fflush(stdout);
    FILE* f = fopen("/tmp/cpu_mod.bin", "wb");
    fwrite(&d.num_segments, sizeof(uint32_t), 1, f);
    double sum_density = 0.0; uint64_t total_mods = 0;
    for (uint32_t i = 0; i < d.num_segments; i++) {
        uint8_t mc = d.segments[i].modifier_count;
        fwrite(&mc, sizeof(uint8_t), 1, f);
        for (uint8_t j = 0; j < mc; j++) {
            const Modifier* m = &seg_modifier(&d.segments[i], j);
            uint8_t t = m->type; float den = (float)m->density; float st = m->state[0];
            fwrite(&t, 1, 1, f); fwrite(&den, 4, 1, f); fwrite(&st, 4, 1, f);
            sum_density += m->density; total_mods++;
        }
    }
    fclose(f);
    printf("[CPU-MOD] total_mods=%llu sum_density=%.6f saved\n", (unsigned long long)total_mods, sum_density); fflush(stdout);
    bion_unload_host(&d);
    return 0;
}
