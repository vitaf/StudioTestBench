// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Сенсорный вход личинки (фаза 6.2): стимул → сенсор-гейт канал → деполяризация.
// Проверяет драйвер Drosophila::apply_sensory_stimulus: маппинг стимул→канал и
// таргетинг (запах бьёт только ORN, свет — только фоторецептор), + деполяризацию.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "neuron_library.h"
#include "data_model.h"
#include "blueprint_assembly.h"
#include "serialization.h"
#include "simulation_core_api.h"
#include "drosophila_sensory_input.h"
#include <cstdio>

namespace {

struct SensoryNet {
    CoreData data = nullptr; void* segs = nullptr;
    uint32_t n = 0, nconn = 0, nsyn = 0;
    void* conns = nullptr; void* syns = nullptr;
    uint64_t tick = 0; float dt = 0.01f;
    void *stim=nullptr,*stim_cnt=nullptr,*vcl=nullptr,*vcl_cnt=nullptr,
         *rmp=nullptr,*rmp_cnt=nullptr,*ion=nullptr,*ion_cnt=nullptr,
         *lig=nullptr,*lig_cnt=nullptr,*mech=nullptr,*mech_cnt=nullptr;

    bool init() {
        NetworkModel model;
        assembleNeuron(model, NeuronLibrary::Drosophila::olfactoryReceptorNeuron(), 0.0f);
        assembleNeuron(model, NeuronLibrary::Drosophila::mechanosensoryNeuron(), 100.0f);
        assembleNeuron(model, NeuronLibrary::Drosophila::gustatoryNeuron(), 200.0f);
        assembleNeuron(model, NeuronLibrary::Drosophila::photoreceptor(), 300.0f);
        if (!SaveNetwork(model, "/tmp/test_drosophila_sensory.bion")) return false;
        data = core_load_bion("/tmp/test_drosophila_sensory.bion");
        if (!data) return false;
        n = core_num_segments(data); nconn = core_num_connections(data); nsyn = core_num_synapses(data);
        segs = core_segments_ptr(data); conns = core_connections_ptr(data); syns = core_synapses_ptr(data);
        core_set_bio_mode();
        core_get_stimulus_buffers(&stim,&stim_cnt,&vcl,&vcl_cnt,&rmp,&rmp_cnt,&ion,&ion_cnt,&lig,&lig_cnt,&mech,&mech_cnt);
        return true;
    }
    void run(uint32_t ticks) { for (uint32_t i=0;i<ticks;i++) core_run_tick(segs,n,conns,nconn,syns,nsyn,0,&tick,dt,stim,stim_cnt,vcl,vcl_cnt,rmp,rmp_cnt,ion,ion_cnt,lig,lig_cnt,mech,mech_cnt); }
    int size() { return core_seg_size(); }
    // V_m сегмента, несущего заданный сенсор-канал (дендрит-трансдьюсер, не сома).
    float vmOfChannel(uint8_t ch) {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            for (uint8_t j = 0; j < core_seg_modcount(s); j++)
                if (core_seg_modtype(s, j) == ch) return core_seg_vm(s);
        }
        return 0.0f;
    }
};

}  // namespace

using namespace Drosophila;

TEST_CASE("sensory_channel_for: стимул → канал", "[drosophila][sensory]") {
    REQUIRE(sensory_channel_for(LarvaSensorType::Olfactory) == ModifierType::MOD_ORCO);
    REQUIRE(sensory_channel_for(LarvaSensorType::Mechano) == ModifierType::MOD_NOMPC);
    REQUIRE(sensory_channel_for(LarvaSensorType::Gustatory) == ModifierType::MOD_GR);
    REQUIRE(sensory_channel_for(LarvaSensorType::Photoreceptive) == ModifierType::MOD_RHODOPSIN);
}

TEST_CASE("apply_sensory_stimulus: бьёт только нужный нейрон", "[drosophila][sensory]") {
    SensoryNet net; REQUIRE(net.init());
    REQUIRE(apply_sensory_stimulus(net.segs, net.n, net.size(), LarvaSensorType::Olfactory, 1.0f) == 1);
    REQUIRE(apply_sensory_stimulus(net.segs, net.n, net.size(), LarvaSensorType::Mechano, 1.0f) == 1);
    REQUIRE(apply_sensory_stimulus(net.segs, net.n, net.size(), LarvaSensorType::Gustatory, 1.0f) == 1);
    REQUIRE(apply_sensory_stimulus(net.segs, net.n, net.size(), LarvaSensorType::Photoreceptive, 1.0f) == 1);
}

TEST_CASE("odor depolarizes ORN in the network", "[drosophila][sensory]") {
    SensoryNet rest; REQUIRE(rest.init());
    rest.run(2000);
    float v0 = rest.vmOfChannel((uint8_t)ModifierType::MOD_ORCO);

    SensoryNet odor; REQUIRE(odor.init());
    apply_sensory_stimulus(odor.segs, odor.n, odor.size(), LarvaSensorType::Olfactory, 1.0f);
    odor.run(2000);
    float v1 = odor.vmOfChannel((uint8_t)ModifierType::MOD_ORCO);

    INFO("no odor=" << v0 << " odor=" << v1);
    REQUIRE(v1 > v0);
}

TEST_CASE("light depolarizes photoreceptor in the network", "[drosophila][sensory]") {
    SensoryNet dark; REQUIRE(dark.init());
    dark.run(2000);
    float v0 = dark.vmOfChannel((uint8_t)ModifierType::MOD_RHODOPSIN);

    SensoryNet light; REQUIRE(light.init());
    apply_sensory_stimulus(light.segs, light.n, light.size(), LarvaSensorType::Photoreceptive, 1.0f);
    light.run(2000);
    float v1 = light.vmOfChannel((uint8_t)ModifierType::MOD_RHODOPSIN);

    INFO("dark=" << v0 << " light=" << v1);
    REQUIRE(v1 > v0);
}
