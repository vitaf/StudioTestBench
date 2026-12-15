// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_mn_excitability.cpp — ДИАГНОСТИКА #97: MN не спайкает от dIN→MN.
// (1) Интринсивная возбудимость MN: RMP/порог/паттерн/пик.
// (2) dIN→MN EPSP в минимальной сети build_cpg(1).

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include <cstdio>
#include <cstring>
#include "types.h"
#include "modifier_helpers.h"
#include "bion_loader.h"
#include "cpg_config.h"

extern "C" {
    void core_run_tick(Segment*, uint32_t, IntraConnection*, uint32_t,
                       Synapse*, uint32_t, int, uint64_t*, float,
                       CurrentStimulus*, uint32_t*, VoltageClamp*, uint32_t*,
                       RampStimulus*, uint32_t*, IonInjection*, uint32_t*,
                       LigandInjection*, uint32_t*, MechanoStimulus*, uint32_t*);
}

static void run_ticks(BionData* d, uint64_t* tc, int n, CurrentStimulus* stim, uint32_t* sc) {
    for (int t = 0; t < n; t++)
        core_run_tick(d->segments, d->num_segments, d->connections, d->num_connections,
                      d->synapses, d->num_synapses, 0, tc, 0.1f,
                      stim, sc, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
}

TEST_CASE("MN single-cell: RMP / threshold / pattern", "[mn-excit]") {
    cpg::CpgNetwork net;
    cpg::add_neuron(net, 0, cpg::Y_MN, 0, cpg::R_MN, cpg::V_MN,
                    cpg::MN_soma_mods(), cpg::MN_ais_mods(), cpg::MN_axon_mods());
    char path[256]; snprintf(path, sizeof(path), "/tmp/mn_excit.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    uint64_t tc = 0;
    run_ticks(&d, &tc, 2000, nullptr, nullptr);
    float rmp = d.segments[0].V_m;
    printf("[MN-EXCIT] RMP = %.1f (лит −61), num_segments=%u\n", rmp, d.num_segments);
    for (uint32_t i = 0; i < d.num_segments; i++)
        printf("[MN-EXCIT]   seg%u type=%d r=%.2f l=%.2f area=%.1f V=%.1f mods=%u\n",
               i, d.segments[i].segment_type, d.segments[i].radius, d.segments[i].length,
               0.0f, d.segments[i].V_m, d.segments[i].modifier_count);

    // Порог: скан тока (20..500 пА)
    int threshold_pA = -1;
    for (int amp = 20; amp <= 500; amp += 20) {
        uint64_t t2 = tc;
        CurrentStimulus st = {0, (float)amp, 50.0f, t2};
        uint32_t sc = 1;
        int spikes = 0, prev = 0; float peak = -200.0f;
        for (int t = 0; t < 500; t++) {
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &t2, 0.1f,
                          &st, &sc, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            float v = d.segments[0].V_m;
            if (v > peak) peak = v;
            int above = (v > -20.0f) ? 1 : 0;
            if (above && !prev) spikes++;
            prev = above;
        }
        printf("[MN-EXCIT]   amp=%3d пА → spikes=%d peak=%+.1f\n", amp, spikes, peak);
        if (spikes >= 1 && threshold_pA < 0) threshold_pA = amp;
    }
    printf("[MN-EXCIT] порог тока ≈ %d пА (лит ~150)\n", threshold_pA);

    // Надпороговый 400 пА — паттерн (repetitive у MN) + пики по компартментам
    uint64_t t3 = tc;
    CurrentStimulus st = {0, 400.0f, 50.0f, t3};
    uint32_t sc = 1;
    int n_spikes = 0, prev = 0; float peak = -200.0f, peak_ais = -200.0f, peak_axon = -200.0f;
    for (int t = 0; t < 1000; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &t3, 0.1f,
                      &st, &sc, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float v = d.segments[0].V_m, va = d.segments[1].V_m, vx = d.segments[2].V_m;
        if (v > peak) peak = v;
        if (va > peak_ais) peak_ais = va;
        if (vx > peak_axon) peak_axon = vx;
        int above = (v > -20.0f) ? 1 : 0;
        if (above && !prev) n_spikes++;
        prev = above;
    }
    printf("[MN-EXCIT] 400 пА/50мс → n_spikes=%d peak_soma=%+.1f peak_AIS=%+.1f peak_axon=%+.1f (лит repetitive)\n",
           n_spikes, peak, peak_ais, peak_axon);

    // Сильный ток (эквивалент AMPA-входа 2000) — проверка, даёт ли MN полный спайк
    uint64_t t4 = tc;
    CurrentStimulus st2 = {0, 2000.0f, 50.0f, t4};
    uint32_t sc2 = 1;
    int n2 = 0, prev2 = 0; float pk2 = -200.0f, pk2a = -200.0f;
    for (int t = 0; t < 1000; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &t4, 0.1f,
                      &st2, &sc2, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float v = d.segments[0].V_m, va = d.segments[1].V_m;
        if (v > pk2) pk2 = v; if (va > pk2a) pk2a = va;
        int above = (v > -20.0f) ? 1 : 0;
        if (above && !prev2) n2++;
        prev2 = above;
    }
    printf("[MN-EXCIT] 2000 пА/50мс → n_spikes=%d peak_soma=%+.1f peak_AIS=%+.1f\n", n2, pk2, pk2a);
    bion_unload_host(&d); std::remove(path);
}

TEST_CASE("dIN→MN EPSP in build_cpg(1)", "[mn-excit]") {
    auto net = cpg::build_cpg(2, 0);
    char path[256]; snprintf(path, sizeof(path), "/tmp/mn_d2m.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    // найти сомы dIN (y≈70) и MN (y≈20), левая сторона (x<0)
    int din_soma = -1, mn_soma = -1;
    for (uint32_t i = 0; i < d.num_segments; i++) {
        if (d.segments[i].position.x < -1.0f) {
            if (d.segments[i].position.y > 65.0f && d.segments[i].position.y < 76.0f && din_soma < 0) din_soma = i;
            if (d.segments[i].position.y > 15.0f && d.segments[i].position.y < 25.0f && mn_soma < 0) mn_soma = i;
        }
    }
    printf("[MN-D2M] din_soma=%d mn_soma=%d num_segments=%u\n", din_soma, mn_soma, d.num_segments);
    REQUIRE(din_soma >= 0); REQUIRE(mn_soma >= 0);

    uint64_t tc = 0;
    run_ticks(&d, &tc, 2000, nullptr, nullptr);
    printf("[MN-D2M] settle: dIN V=%.1f  MN V=%.1f\n", d.segments[din_soma].V_m, d.segments[mn_soma].V_m);

    // AIS = soma+1, аксон = soma+2 (SEGS_PER_NEURON=3, AXON=2); дендрит добавляется отдельно
    int mn_ais = mn_soma + 1, mn_axon = mn_soma + 2;
    int mn_dend = -1;
    uint32_t mn_neuron = d.segments[mn_soma].neuron_id;
    for (uint32_t i = 0; i < d.num_segments; i++)
        if (d.segments[i].neuron_id == mn_neuron && (int)i != mn_soma && (int)i != mn_ais && (int)i != mn_axon)
            mn_dend = i;
    printf("[MN-D2M] mn segments: soma=%d ais=%d axon=%d dend=%d\n", mn_soma, mn_ais, mn_axon, mn_dend);

    // Кик dIN (как RB-кик: 600 пА/10 мс), смотрим спайк dIN и EPSP MN + аксон + выброс
    CurrentStimulus st = {(uint32_t)din_soma, 600.0f, 10.0f, tc};
    uint32_t sc = 1;
    int din_spikes = 0, mn_spikes = 0, prev_din = 0, prev_mn = 0;
    float mn_peak = -200.0f, din_peak = -200.0f, ais_peak = -200.0f, axon_peak = -200.0f;
    float bouton_peak = 0.0f, cleft_peak = 0.0f;
    for (int t = 0; t < 2000; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      &st, &sc, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float vd = d.segments[din_soma].V_m, vm = d.segments[mn_soma].V_m;
        if (vd > din_peak) din_peak = vd;
        if (vm > mn_peak) mn_peak = vm;
        if (mn_ais >= 0 && d.segments[mn_ais].V_m > ais_peak) ais_peak = d.segments[mn_ais].V_m;
        if (mn_axon >= 0 && d.segments[mn_axon].V_m > axon_peak) axon_peak = d.segments[mn_axon].V_m;
        // Выброс из MN (bouton_Ca + cleft ACh) — пресинаптические MN-синапсы
        for (uint32_t k = 0; k < d.num_synapses; k++) {
            if ((int)d.synapses[k].pre_segment == mn_axon || (int)d.synapses[k].pre_segment == mn_soma) {
                if (d.synapses[k].bouton_Ca > bouton_peak) bouton_peak = d.synapses[k].bouton_Ca;
                if (syn_cleft_nt(&d.synapses[k], NT_ACETYLCHOLINE) > cleft_peak) cleft_peak = syn_cleft_nt(&d.synapses[k], NT_ACETYLCHOLINE);
            }
        }
        int ad = (vd > -20.0f) ? 1 : 0, am = (vm > -20.0f) ? 1 : 0;
        if (ad && !prev_din) din_spikes++;
        if (am && !prev_mn) mn_spikes++;
        prev_din = ad; prev_mn = am;
    }
    printf("[MN-D2M] dIN: spikes=%d peak=%+.1f | MN: spikes=%d peak_soma=%+.1f peak_ais=%+.1f peak_axon=%+.1f\n",
           din_spikes, din_peak, mn_spikes, mn_peak, ais_peak, axon_peak);
    printf("[MN-D2M] выброс MN: bouton_Ca=%.2f cleft_ACh=%.3f\n", bouton_peak, cleft_peak);
    bion_unload_host(&d); std::remove(path);
}
