// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_tadpole_golden.cpp — ЗОЛОТОЙ СТАТУС головастика (единый регрессионный эталон).
// Проверяет: (1) alternation L/R ≥ 5 switches (полная сеть n_seg=6, физический аксон dIN),
// (2) золотые RMP одиночных клеток dIN/cIN/MN (Sautois 2007 Table 2).

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include <cstdio>
#include <cstring>
#include "types.h"
#include "bion_loader.h"
#include "cpg_config.h"

extern "C" {
    void core_run_tick(Segment*, uint32_t, IntraConnection*, uint32_t,
                       Synapse*, uint32_t, int, uint64_t*, float,
                       CurrentStimulus*, uint32_t*, VoltageClamp*, uint32_t*,
                       RampStimulus*, uint32_t*, IonInjection*, uint32_t*,
                       LigandInjection*, uint32_t*, MechanoStimulus*, uint32_t*);
}

// settle одиночной клетки → вернуть RMP сомы.
static float settle_rmp(cpg::CpgNetwork& net, const char* tag) {
    char path[256]; snprintf(path, sizeof(path), "/tmp/tg_%s.bion", tag);
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    if (bion_load_host(path, &d) != 0) { std::remove(path); return 999.0f; }
    uint64_t tc = 0;
    for (int t = 0; t < 2000; t++)
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    float rmp = d.segments[0].V_m;
    bion_unload_host(&d); std::remove(path);
    return rmp;
}

TEST_CASE("tadpole-golden: alternation L/R ≥ 5 switches", "[tadpole-golden]") {
    auto net = cpg::build_cpg(6, 0);
    for (auto& syn : net.synapses) syn.release_probability = 1.0f;
    char path[256]; snprintf(path, sizeof(path), "/tmp/tadpole_golden.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    uint64_t tc = 0;
    CurrentStimulus stim_rb[10];
    for (int i = 0; i < cpg::RB_PER_SIDE; i++)
        stim_rb[i] = { (uint32_t)cpg::rbL_idx(0, i), 600.0f, 10.0f, 50 };
    uint32_t stim_cnt = (uint32_t)cpg::RB_PER_SIDE;

    int switches = 0, last_active = -1;
    float l_peak = -200.0f, r_peak = -200.0f;
    for (int tick = 0; tick <= 10000; tick++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      stim_rb, &stim_cnt, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float l_now = -200.0f, r_now = -200.0f;
        for (int s = 0; s < cpg::N_SEGMENTS; s++) {
            l_now = fmaxf(l_now, d.segments[cpg::dinL_idx(s)].V_m);
            r_now = fmaxf(r_now, d.segments[cpg::dinR_idx(s)].V_m);
        }
        if (l_now > l_peak) l_peak = l_now;
        if (r_now > r_peak) r_peak = r_now;
        if (tick % 50 == 0 && tick > 0) {
            int cur = (l_peak > -20.0f && l_peak > r_peak + 10.0f) ? 0 :
                      (r_peak > -20.0f && r_peak > l_peak + 10.0f) ? 1 : -1;
            if (cur != last_active && cur >= 0 && last_active >= 0) switches++;
            if (cur >= 0) last_active = cur;
            l_peak = -200.0f; r_peak = -200.0f;
        }
    }
    printf("[TADPOLE-GOLDEN] alternation: %d switches (нужно >= 5)\n", switches);
    CHECK(switches >= 5);
    bion_unload_host(&d); std::remove(path);
}

TEST_CASE("tadpole-golden: RMP dIN/cIN/MN (Sautois 2007)", "[tadpole-golden]") {
    cpg::CpgNetwork din; cpg::add_neuron(din, 0, cpg::Y_DIN, 0, cpg::R_DIN, cpg::V_DIN,
        cpg::dIN_soma_mods(), cpg::dIN_ais_mods(), cpg::dIN_axon_mods());
    float rmp_din = settle_rmp(din, "din");
    printf("[TADPOLE-GOLDEN] dIN RMP = %.1f (лит. −51)\n", rmp_din);

    cpg::CpgNetwork cin; cpg::add_neuron(cin, 0, cpg::Y_CIN, 0, cpg::R_CIN, cpg::V_CIN,
        cpg::cIN_soma_mods(), cpg::cIN_ais_mods(), cpg::cIN_axon_mods());
    float rmp_cin = settle_rmp(cin, "cin");
    printf("[TADPOLE-GOLDEN] cIN RMP = %.1f (лит. −60)\n", rmp_cin);

    cpg::CpgNetwork mn; cpg::add_neuron(mn, 0, cpg::Y_MN, 0, cpg::R_MN, cpg::V_MN,
        cpg::MN_soma_mods(), cpg::MN_ais_mods(), cpg::MN_axon_mods());
    float rmp_mn = settle_rmp(mn, "mn");
    printf("[TADPOLE-GOLDEN] MN RMP = %.1f (лит. −61)\n", rmp_mn);

    CHECK(rmp_din > -56.0f); CHECK(rmp_din < -46.0f);   // dIN ≈ −51
    CHECK(rmp_cin > -65.0f); CHECK(rmp_cin < -55.0f);   // cIN ≈ −60
    CHECK(rmp_mn  > -66.0f); CHECK(rmp_mn  < -56.0f);   // MN  ≈ −61
}
