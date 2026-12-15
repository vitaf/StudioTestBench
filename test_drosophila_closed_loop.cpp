// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Замыкание петли (фаза #148, шаг 4): касание → механосенсор → интернейрон →
// моторный нейрон → мышца. Редуцированная цепочка (3 нейрона).
//
// СТАТУС: петля ЗАМКНУТА — касание → механосенсор спайкает (+51.5) → ACh →
// интернейрон спайкает (+38.2) → ACh → МН спайкает (+30.9) → глутамат → мышца.
// Разблокировано фиксом сенсорного спайка (#149) + калибровкой localInterneuron
// (para Na 30→133.3 / Shab 50→772.7, SIZ-плотности).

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

struct LoopSim {
    CoreData data = nullptr; void* segs = nullptr;
    uint32_t n = 0, nconn = 0, nsyn = 0;
    void* conns = nullptr; void* syns = nullptr;
    uint64_t tick = 0; float dt = 0.01f;
    void *stim=nullptr,*stim_cnt=nullptr,*vcl=nullptr,*vcl_cnt=nullptr,
         *rmp=nullptr,*rmp_cnt=nullptr,*ion=nullptr,*ion_cnt=nullptr,
         *lig=nullptr,*lig_cnt=nullptr,*mech=nullptr,*mech_cnt=nullptr;

    bool init() {
        NetworkModel model;
        assembleNeuron(model, NeuronLibrary::Drosophila::mechanosensoryNeuron(), 0.0f);
        assembleNeuron(model, NeuronLibrary::Drosophila::localInterneuron(), 100.0f);
        assembleNeuron(model, NeuronLibrary::Drosophila::aCC_MN(), 200.0f);

        uint32_t int_soma = 0, int_dendrite = 0, int_terminal = 0, mech_term = 0, mech_soma = 0, mn_soma = 0, mn_dendrite = 0;
        for (auto& seg : model.segments) {
            if (seg.type == SegmentType::SOMA && seg.neuron_id == 2) int_soma = seg.id;
            if (seg.neuron_id == 2 && seg.type == SegmentType::DENDRITE && !int_dendrite) int_dendrite = seg.id;
            if (seg.neuron_id == 2 && seg.type == SegmentType::AXON) int_terminal = seg.id;   // последний аксон = терминаль
            if (seg.neuron_id == 1 && seg.type == SegmentType::AXON) mech_term = seg.id;
            if (seg.type == SegmentType::SOMA && seg.neuron_id == 1) mech_soma = seg.id;
            if (seg.type == SegmentType::SOMA && seg.neuron_id == 3) mn_soma = seg.id;
            if (seg.neuron_id == 3 && seg.type == SegmentType::DENDRITE && !mn_dendrite) mn_dendrite = seg.id;
        }
        REQUIRE(int_soma != 0); REQUIRE(int_dendrite != 0); REQUIRE(int_terminal != 0);
        REQUIRE(mech_term != 0); REQUIRE(mech_soma != 0); REQUIRE(mn_soma != 0); REQUIRE(mn_dendrite != 0);

        SynapseSnapshot s1;
        s1.pre_id = mech_term; s1.post_id = int_dendrite; s1.type = SynapseType::CHEMICAL;
        s1.release_amount = 200.0f;   // квант ACh ~1 мМ в щели (Kuffler & Yoshikami 1975)
        s1.post_receptor_count = 1;
        s1.post_receptors[0].type = (uint8_t)ModifierType::MOD_NT_RECEPTOR_NICOTINIC;
        s1.post_receptors[0].density = 1000.0f;   // ~100 каналов на синапс (Albert & Lingle 1993)
        model.synapses.push_back(s1);

        SynapseSnapshot s2;
        s2.pre_id = int_terminal; s2.post_id = mn_dendrite; s2.type = SynapseType::CHEMICAL;
        s2.release_amount = 200.0f;
        s2.post_receptor_count = 1;
        s2.post_receptors[0].type = (uint8_t)ModifierType::MOD_NT_RECEPTOR_NICOTINIC;
        s2.post_receptors[0].density = 1000.0f;
        model.synapses.push_back(s2);

        // Структурная проверка проводки.
        REQUIRE(model.synapses.size() == 2);
        REQUIRE((ModifierType)model.synapses[0].post_receptors[0].type == ModifierType::MOD_NT_RECEPTOR_NICOTINIC);
        REQUIRE((ModifierType)model.synapses[1].post_receptors[0].type == ModifierType::MOD_NT_RECEPTOR_NICOTINIC);

        if (!SaveNetwork(model, "/tmp/test_drosophila_closed_loop.bion")) return false;
        data = core_load_bion("/tmp/test_drosophila_closed_loop.bion");
        if (!data) return false;
        n = core_num_segments(data); nconn = core_num_connections(data); nsyn = core_num_synapses(data);
        segs = core_segments_ptr(data); conns = core_connections_ptr(data); syns = core_synapses_ptr(data);
        core_set_bio_mode();
        core_get_stimulus_buffers(&stim,&stim_cnt,&vcl,&vcl_cnt,&rmp,&rmp_cnt,&ion,&ion_cnt,&lig,&lig_cnt,&mech,&mech_cnt);
        mech_soma_id_ = mech_soma; mn_soma_id_ = mn_soma; int_soma_id_ = int_soma; mech_term_id_ = mech_term;
        return true;
    }
    void run(uint32_t ticks) { for (uint32_t i=0;i<ticks;i++) core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,stim,stim_cnt,vcl,vcl_cnt,rmp,rmp_cnt,ion,ion_cnt,lig,lig_cnt,mech,mech_cnt); }
    int size() { return core_seg_size(); }
    float segVm(uint32_t id) {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) { char* s = (char*)segs + (size_t)i * sz; if (core_seg_id(s) == id) return core_seg_vm(s); }
        return 0.0f;
    }
    void setTouch() {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            for (uint8_t j = 0; j < core_seg_modcount(s); j++)
                if (core_seg_modtype(s, j) == (uint8_t)ModifierType::MOD_NOMPC)
                    core_mod_state(core_seg_modifier(s, j))[1] = 1.0f;
        }
    }
    // Пик V_m сегмента с заданным id за ticks тиков.
    float peakVm(uint32_t id, uint32_t ticks) {
        int sz = size(); float peak = -1e9f;
        for (uint32_t i = 0; i < ticks; i++) {
            core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,stim,stim_cnt,vcl,vcl_cnt,rmp,rmp_cnt,ion,ion_cnt,lig,lig_cnt,mech,mech_cnt);
            for (uint32_t j = 0; j < n; j++) { char* s = (char*)segs + (size_t)j * sz; if (core_seg_id(s) == id) { float v = core_seg_vm(s); if (v > peak) peak = v; } }
        }
        return peak;
    }
    uint32_t mech_soma_id_ = 0, mn_soma_id_ = 0, int_soma_id_ = 0, mech_term_id_ = 0;
};

}  // namespace

TEST_CASE("closed loop: touch depolarizes mechanosensory (wiring intact)", "[drosophila][closed_loop]") {
    LoopSim rest; REQUIRE(rest.init());
    rest.run(2000);
    float mech_rest = rest.segVm(rest.mech_soma_id_);

    LoopSim touch; REQUIRE(touch.init());
    int sz = touch.size();
    for (uint32_t i = 0; i < touch.n; i++) {
        char* s = (char*)touch.segs + (size_t)i * sz;
        for (uint8_t j = 0; j < core_seg_modcount(s); j++)
            if (core_seg_modtype(s, j) == (uint8_t)ModifierType::MOD_NOMPC)
                core_mod_state(core_seg_modifier(s, j))[1] = 1.0f;
    }
    touch.run(2000);
    float mech_touch = touch.segVm(touch.mech_soma_id_);

    INFO("mech rest=" << mech_rest << " touch=" << mech_touch);
    REQUIRE(mech_touch > mech_rest);   // касание деполяризует сенсор (первый узел петли)
}

TEST_CASE("closed loop: touch propagates to MN (full chain)", "[drosophila][closed_loop]") {
    LoopSim s; REQUIRE(s.init());
    s.setTouch();
    float mech_peak = s.peakVm(s.mech_soma_id_, 3000);
    float int_peak  = s.peakVm(s.int_soma_id_, 3000);
    float mn_peak   = s.peakVm(s.mn_soma_id_, 3000);
    INFO("mech peak=" << mech_peak << " int peak=" << int_peak << " mn peak=" << mn_peak);
    REQUIRE(mech_peak > 0.0f);        // механосенсор спайкает (ПД)
    REQUIRE(int_peak > -40.0f);       // интернейрон отвечает (выше порога)
    REQUIRE(mn_peak > -40.0f);        // моторный нейрон отвечает (выше порога)
}
