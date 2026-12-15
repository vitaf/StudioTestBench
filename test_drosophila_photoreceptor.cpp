// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Динамическая верификация фоторецептора личинки Drosophila (R1–R6).
// Каскад фототрансдукции: свет → Rh1 → Gq → PLC (NorpA) → DAG → TRP/TRPL → деполяризация.
// Собрать blueprint NeuronLibrary::Drosophila::photoreceptor() → симулировать (Core run_tick)
// → проверить: в темноте покой ~−60 (TRP/TRPL закрыты), на свету деполяризация (открыты).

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

struct PhotoreceptorSim {
    CoreData data = nullptr;
    void* segs = nullptr;
    uint32_t n = 0, nconn = 0, nsyn = 0;
    void* conns = nullptr; void* syns = nullptr;
    uint64_t tick = 0;
    float dt = 0.01f;
    void *stim=nullptr,*stim_cnt=nullptr,*vcl=nullptr,*vcl_cnt=nullptr,
         *rmp=nullptr,*rmp_cnt=nullptr,*ion=nullptr,*ion_cnt=nullptr,
         *lig=nullptr,*lig_cnt=nullptr,*mech=nullptr,*mech_cnt=nullptr;

    bool init(const NeuronBlueprint& bp) {
        NetworkModel model;
        assembleNeuron(model, bp, 0.0f);
        char path[256], safe[256];
        snprintf(safe, sizeof(safe), "%s", bp.name);
        for (char* p = safe; *p; ++p)
            if (*p == '/' || *p == ' ' || *p == '(' || *p == ')') *p = '_';
        snprintf(path, sizeof(path), "/tmp/test_drosophila_ph_%s.bion", safe);
        if (!SaveNetwork(model, path)) return false;
        data = core_load_bion(path);
        if (!data) return false;
        n = core_num_segments(data);
        nconn = core_num_connections(data);
        nsyn = core_num_synapses(data);
        segs = core_segments_ptr(data);
        conns = core_connections_ptr(data);
        syns = core_synapses_ptr(data);
        core_set_bio_mode();
        core_get_stimulus_buffers(&stim,&stim_cnt,&vcl,&vcl_cnt,&rmp,&rmp_cnt,&ion,&ion_cnt,&lig,&lig_cnt,&mech,&mech_cnt);
        tick = 0;
        return true;
    }

    void run(uint32_t ticks) {
        for (uint32_t i = 0; i < ticks; i++)
            core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,
                          stim,stim_cnt,vcl,vcl_cnt,rmp,rmp_cnt,ion,ion_cnt,lig,lig_cnt,mech,mech_cnt);
    }

    int size() { return core_seg_size(); }

    // Сома (SegmentType::SOMA == 1) → V_m.
    float somaVm() {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 1) return core_seg_vm(s);
        }
        return 0.0f;
    }

    // Установить интенсивность света (state[1]) у Rh1 на соме.
    void setLight(float intensity) {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) != 1) continue;
            uint8_t mc = core_seg_modcount(s);
            for (uint8_t j = 0; j < mc; j++) {
                if (core_seg_modtype(s, j) == (uint8_t)ModifierType::MOD_RHODOPSIN) {
                    void* mod = core_seg_modifier(s, j);
                    double* st = core_mod_state(mod);
                    st[1] = intensity;   // state[1] = light intensity (0..1)
                    return;
                }
            }
        }
    }
};

}  // namespace

TEST_CASE("photoreceptor: dark resting potential ~ -60 mV", "[drosophila][photoreceptor][dark]") {
    PhotoreceptorSim sim;
    REQUIRE(sim.init(NeuronLibrary::Drosophila::photoreceptor()));

    sim.setLight(0.0f);   // темнота
    sim.run(2000);        // 20 мс на усадку (быстрый on τ~10мс)

    float vrest = sim.somaVm();
    INFO("dark V_m = " << vrest);
    CHECK_FALSE(std::isnan(vrest));
    REQUIRE(vrest < -40.0f);   // покой деполяризованнее порога
    REQUIRE(vrest > -90.0f);   // но не гиперполяризован абсурдно
}

TEST_CASE("photoreceptor: light depolarizes (TRP/TRPL open)", "[drosophila][photoreceptor][light]") {
    PhotoreceptorSim dark;
    REQUIRE(dark.init(NeuronLibrary::Drosophila::photoreceptor()));
    dark.setLight(0.0f);
    dark.run(2000);
    float v_dark = dark.somaVm();

    PhotoreceptorSim light;
    REQUIRE(light.init(NeuronLibrary::Drosophila::photoreceptor()));
    light.setLight(1.0f);
    light.run(2000);
    float v_light = light.somaVm();

    INFO("dark=" << v_dark << " light=" << v_light);
    CHECK_FALSE(std::isnan(v_light));
    // Свет → DAG → TRP/TRPL открываются (катионный Ca²⁺/Na⁺ вход) → деполяризация.
    REQUIRE(v_light > v_dark);
}
