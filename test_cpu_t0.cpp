// CPU: загрузить .bion, сохранить V_m на тике 0 (до симуляции) для диагностики порядка/загрузки.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "bion_loader.h"
int main() {
    const char* path = getenv("CONNECTOME_BION");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    BionData cpu; memset(&cpu, 0, sizeof(cpu));
    int rc = bion_load_host(path, &cpu);
    printf("[CPU-T0] rc=%d seg=%u\n", rc, cpu.num_segments); fflush(stdout);
    FILE* f = fopen("/tmp/cpu_vm_t0.bin", "wb");
    fwrite(&cpu.num_segments, sizeof(uint32_t), 1, f);
    for (uint32_t i = 0; i < cpu.num_segments; i++) { float vm = cpu.segments[i].V_m; fwrite(&vm, 4, 1, f); }
    fclose(f);
    printf("[CPU-T0] saved\n");
    bion_unload_host(&cpu);
    return 0;
}
