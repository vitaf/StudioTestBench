// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. All rights reserved.
//
// Густаторный нейрон (Gr) + интернейрон + Kenyon cell личинки дрозофилы.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "neuron_library.h"
#include "data_model.h"
#include "blueprint_assembly.h"
#include "serialization.h"
#include "simulation_core_api.h"
#include <cstdio>

namespace {
struct Sim {
    CoreData data=nullptr; void* segs=nullptr; uint32_t n=0,nconn=0,nsyn=0;
    void* conns=nullptr; void* syns=nullptr; uint64_t tick=0; float dt=0.01f;
    void *a=nullptr,*b=nullptr,*c=nullptr,*d=nullptr,*e=nullptr,*f=nullptr,*g=nullptr,*h=nullptr,*i=nullptr,*j=nullptr,*k=nullptr,*l=nullptr;
    bool init(const NeuronBlueprint& bp, const char* path){
        NetworkModel m; assembleNeuron(m,bp,0.0f);
        if(!SaveNetwork(m,path)) return false;
        data=core_load_bion(path); if(!data) return false;
        n=core_num_segments(data); nconn=core_num_connections(data); nsyn=core_num_synapses(data);
        segs=core_segments_ptr(data); conns=core_connections_ptr(data); syns=core_synapses_ptr(data);
        core_set_bio_mode(); core_get_stimulus_buffers(&a,&b,&c,&d,&e,&f,&g,&h,&i,&j,&k,&l);
        return true;
    }
    void run(uint32_t t){ for(uint32_t x=0;x<t;x++) core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,a,b,c,d,e,f,g,h,i,j,k,l); }
    int size(){ return core_seg_size(); }
    float somaVm(){ int sz=size(); for(uint32_t x=0;x<n;x++){char* s=(char*)segs+(size_t)x*sz; if(core_seg_segtype(s)==1) return core_seg_vm(s);} return 0.0f; }
    void setTastant(float v){ int sz=size(); for(uint32_t x=0;x<n;x++){char* s=(char*)segs+(size_t)x*sz; for(uint8_t q=0;q<core_seg_modcount(s);q++) if(core_seg_modtype(s,q)==(uint8_t)ModifierType::MOD_GR){ core_mod_state(core_seg_modifier(s,q))[1]=v; return; }} }
    // Пик V_m по сегментам заданного типа (2=AXON) за t тиков.
    float peakByType(uint8_t st, uint32_t t){ int sz=size(); float peak=-1e9f; for(uint32_t x=0;x<t;x++){ core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,a,b,c,d,e,f,g,h,i,j,k,l); for(uint32_t y=0;y<n;y++){char* s=(char*)segs+(size_t)y*sz; if(core_seg_segtype(s)==st){float v=core_seg_vm(s); if(v>peak) peak=v;}} } return peak; }
};
}

TEST_CASE("gustatory: resting + tastant depolarizes", "[drosophila][gustatory]") {
    Sim s; REQUIRE(s.init(NeuronLibrary::Drosophila::gustatoryNeuron(), "/tmp/t_gust.bion"));
    s.setTastant(0.0f); s.run(2000); float v0 = s.somaVm();
    REQUIRE(v0 < -40.0f); REQUIRE(v0 > -80.0f);

    Sim s2; REQUIRE(s2.init(NeuronLibrary::Drosophila::gustatoryNeuron(), "/tmp/t_gust2.bion"));
    s2.setTastant(1.0f); s2.run(2000); float v1 = s2.somaVm();
    INFO("no taste="<<v0<<" taste="<<v1);
    REQUIRE(v1 > v0);
}

TEST_CASE("gustatory: tastant spikes (axon overshoot > 0)", "[drosophila][gustatory]") {
    Sim s; REQUIRE(s.init(NeuronLibrary::Drosophila::gustatoryNeuron(), "/tmp/t_gust_spike.bion"));
    s.setTastant(1.0f);
    float axon_peak = s.peakByType(2, 2000);
    INFO("gust axon peak = " << axon_peak);
    REQUIRE(axon_peak > 0.0f);   // overshoot — настоящий ПД
}

TEST_CASE("interneuron + Kenyon cell: rest ~ -55 mV", "[drosophila][interneuron]") {
    Sim i; REQUIRE(i.init(NeuronLibrary::Drosophila::localInterneuron(), "/tmp/t_in.bion"));
    i.run(2000); float vi = i.somaVm();
    INFO("interneuron rest="<<vi);
    REQUIRE(vi < -40.0f); REQUIRE(vi > -80.0f);

    Sim k; REQUIRE(k.init(NeuronLibrary::Drosophila::kenyonCell(), "/tmp/t_kc.bion"));
    k.run(2000); float vk = k.somaVm();
    INFO("Kenyon rest="<<vk);
    REQUIRE(vk < -40.0f); REQUIRE(vk > -80.0f);
}
