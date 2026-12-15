// CPU: 1 тик, сохранить V_m + reserved1[0] + segment_type + neuron_id для сравнения.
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
    printf("[CPU-VM1] rc=%d seg=%u\n", rc, d.num_segments); fflush(stdout);
    uint64_t tc = 0;
    core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                  d.synapses, d.num_synapses, 0, &tc, 0.1f,
                  nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
                  nullptr, nullptr);
    FILE* f = fopen("/tmp/cpu_vm1.bin", "wb");
    fwrite(&d.num_segments, sizeof(uint32_t), 1, f);
    uint32_t n_tomb = 0;
    for (uint32_t i = 0; i < d.num_segments; i++) {
        float vm = d.segments[i].V_m;
        int32_t r1 = d.segments[i].reserved1[0];
        uint8_t st = d.segments[i].segment_type;
        uint32_t nid = d.segments[i].neuron_id;
        if (r1 != 0) n_tomb++;
        fwrite(&vm, 4, 1, f); fwrite(&r1, 4, 1, f); fwrite(&st, 1, 1, f); fwrite(&nid, 4, 1, f);
    }
    fclose(f);
    printf("[CPU-VM1] tombstones=%u saved\n", n_tomb); fflush(stdout);
    bion_unload_host(&d);
    return 0;
}
