// CPU: 1 тик, сохранить I_buffer (double) для сравнения с GPU.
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
int main() {
    const char* path = getenv("CONNECTOME_BION");
    if (!path) path = "/mnt/backup/workarea/develop/MindCopy/analiz/larva_full.bion";
    BionData d; memset(&d, 0, sizeof(d));
    int rc = bion_load_host(path, &d);
    printf("[CPU-IBUF] rc=%d seg=%u\n", rc, d.num_segments); fflush(stdout);
    uint64_t tc = 0;
    core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                  d.synapses, d.num_synapses, 0, &tc, 0.1f,
                  nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
                  nullptr, nullptr);
    FILE* f = fopen("/tmp/cpu_ibuf.bin", "wb");
    fwrite(&d.num_segments, sizeof(uint32_t), 1, f);
    for (uint32_t i = 0; i < d.num_segments; i++) { double ib = d.segments[i].I_buffer; fwrite(&ib, 8, 1, f); }
    fclose(f);
    printf("[CPU-IBUF] saved\n");
    bion_unload_host(&d);
    return 0;
}
