// CPU: загрузить .bion, гонять тики, сохранить V_m снапшоты на тиках 1/2/5/10.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "bion_loader.h"

extern "C" {
    void core_run_tick(Segment* segs, uint32_t N, IntraConnection* conns, uint32_t M,
                       Synapse* syns, uint32_t K, int mode, uint64_t* tick, float dt,
                       void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,
                       MechanoStimulus* mechano, uint32_t* mechano_count);
}

static void save(const char* fn, Segment* segs, uint32_t n) {
    FILE* f = fopen(fn, "wb");
    fwrite(&n, sizeof(uint32_t), 1, f);
    for (uint32_t i = 0; i < n; i++) { float vm = segs[i].V_m; fwrite(&vm, 4, 1, f); }
    fclose(f);
}

int main() {
    const char* path = getenv("CONNECTOME_BION");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    BionData cpu; memset(&cpu, 0, sizeof(cpu));
    int rc = bion_load_host(path, &cpu);
    printf("[CPU] rc=%d seg=%u\n", rc, cpu.num_segments); fflush(stdout);
    uint64_t tc = 0;
    int snaps[] = {1, 2, 5, 10};
    int si = 0;
    for (int t = 1; t <= 10; t++) {
        core_run_tick(cpu.segments, cpu.num_segments, cpu.connections, cpu.num_connections,
                      cpu.synapses, cpu.num_synapses, 0, &tc, 0.1f,
                      nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
                      nullptr, nullptr);
        if (si < 4 && t == snaps[si]) {
            char fn[64]; snprintf(fn, sizeof(fn), "/tmp/cpu_snap_%d.bin", t);
            save(fn, cpu.segments, cpu.num_segments);
            printf("[CPU] saved snap t=%d\n", t); fflush(stdout);
            si++;
        }
    }
    bion_unload_host(&cpu);
    return 0;
}
