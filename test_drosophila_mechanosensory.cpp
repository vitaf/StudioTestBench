// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. All rights reserved. All rights reserved.
//
// Механосенсорный нейрон личинки: механостимул → NOMPC (TRPN1) → деполяризация.
// Проверяет покой ~−55 + деполяризация на касание.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "neuron_library.h"
#include "data_model.h"
#include "blueprint_assembly.h"
#include "serialization.h"
#include "simulation_core_api.h"
#include <cstdio>
#include <cstring>

namespace {

struct MechSim {
    CoreData data = nullptr; void* segs = nullptr;
    uint32_t n = 0, nconn = 0, nsyn = 0;
    void* conns = nullptr; void* syns = nullptr;
    uint64_t tick = 0; float dt = 0.01f;
    void *stim=nullptr,*stim_cnt=nullptr,*vcl=nullptr,*vcl_cnt=nullptr,
         *rmp=nullptr,*rmp_cnt=nullptr,*ion=nullptr,*ion_cnt=nullptr,
         *lig=nullptr,*lig_cnt=nullptr,*mech=nullptr,*mech_cnt=nullptr;

    bool init(const NeuronBlueprint& bp) {
        NetworkModel model; assembleNeuron(model, bp, 0.0f);
        if (!SaveNetwork(model, "/tmp/test_drosophila_mech.bion")) return false;
        data = core_load_bion("/tmp/test_drosophila_mech.bion");
        if (!data) return false;
        n = core_num_segments(data); nconn = core_num_connections(data); nsyn = core_num_synapses(data);
        segs = core_segments_ptr(data); conns = core_connections_ptr(data); syns = core_synapses_ptr(data);
        core_set_bio_mode();
        core_get_stimulus_buffers(&stim,&stim_cnt,&vcl,&vcl_cnt,&rmp,&rmp_cnt,&ion,&ion_cnt,&lig,&lig_cnt,&mech,&mech_cnt);
        return true;
    }
    void run(uint32_t t) { for (uint32_t i=0;i<t;i++) core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,stim,stim_cnt,vcl,vcl_cnt,rmp,rmp_cnt,ion,ion_cnt,lig,lig_cnt,mech,mech_cnt); }
    int size() { return core_seg_size(); }
    float somaVm() { int sz=size(); for (uint32_t i=0;i<n;i++){char* s=(char*)segs+(size_t)i*sz; if(core_seg_segtype(s)==1) return core_seg_vm(s);} return 0.0f; }
    void setStim(float c) {
        int sz=size();
        for (uint32_t i=0;i<n;i++){char* s=(char*)segs+(size_t)i*sz;
            for(uint8_t j=0;j<core_seg_modcount(s);j++) if(core_seg_modtype(s,j)==(uint8_t)ModifierType::MOD_NOMPC){ core_mod_state(core_seg_modifier(s,j))[1]=c; return; }}
    }
    // Пик V_m по сегментам заданного типа (1=SOMA, 2=AXON) за t тиков.
    float peakByType(uint8_t st, uint32_t t) {
        int sz=size(); float peak=-1e9f;
        for (uint32_t i=0;i<t;i++) {
            core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,stim,stim_cnt,vcl,vcl_cnt,rmp,rmp_cnt,ion,ion_cnt,lig,lig_cnt,mech,mech_cnt);
            for (uint32_t j=0;j<n;j++){char* s=(char*)segs+(size_t)j*sz; if(core_seg_segtype(s)==st){float v=core_seg_vm(s); if(v>peak) peak=v;}}
        }
        return peak;
    }
};

}  // namespace

TEST_CASE("mechanosensory: resting ~ -55 mV", "[drosophila][mech]") {
    MechSim s; REQUIRE(s.init(NeuronLibrary::Drosophila::mechanosensoryNeuron()));
    s.setStim(0.0f); s.run(2000);
    float v = s.somaVm(); INFO("mech rest = " << v);
    REQUIRE(v < -40.0f); REQUIRE(v > -80.0f);
}

TEST_CASE("mechanosensory: touch depolarizes (NOMPC opens)", "[drosophila][mech]") {
    MechSim rest; REQUIRE(rest.init(NeuronLibrary::Drosophila::mechanosensoryNeuron()));
    rest.setStim(0.0f); rest.run(2000); float v0 = rest.somaVm();

    MechSim touch; REQUIRE(touch.init(NeuronLibrary::Drosophila::mechanosensoryNeuron()));
    touch.setStim(1.0f); touch.run(2000); float v1 = touch.somaVm();

    INFO("no touch=" << v0 << " touch=" << v1);
    REQUIRE(v1 > v0);
}

TEST_CASE("mechanosensory: touch spikes (axon overshoot > 0)", "[drosophila][mech]") {
    MechSim s; REQUIRE(s.init(NeuronLibrary::Drosophila::mechanosensoryNeuron()));
    s.setStim(1.0f);
    float axon_peak = s.peakByType(2, 2000);
    INFO("axon peak = " << axon_peak);
    REQUIRE(axon_peak > 0.0f);   // overshoot — настоящий ПД
}
