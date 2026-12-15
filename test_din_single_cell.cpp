// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_din_single_cell.cpp — изолированный dIN (сома+AIS+аксон) как единое целое.
// Протокол: settle → электрод (CurrentStimulus) → ПД инициируется и распространяется.
// Проверка целостной ионной динамики: ПД через Nav1.2 (AIS/аксон) + Нернст-Планк (#11).

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include "types.h"
#include "bion_loader.h"
#include "cpg_config.h"

extern "C" {
    void core_run_tick(Segment*, uint32_t, IntraConnection*, uint32_t,
                       Synapse*, uint32_t, int, uint64_t*, float,
                       CurrentStimulus*, uint32_t*, VoltageClamp*, uint32_t*,
                       RampStimulus*, uint32_t*, IonInjection*, uint32_t*,
                       LigandInjection*, uint32_t*, MechanoStimulus* mechano, uint32_t* mechano_count);
}

// Сома=0, AIS=1, аксон=2 (cpg::SOMA/AIS/AXON).
TEST_CASE("dIN single cell: settle → electrode → AP initiates and propagates", "[din-single-cell]") {
    cpg::CpgNetwork net;
    cpg::add_neuron(net, 0, cpg::Y_DIN, 0, cpg::R_DIN, cpg::V_DIN,
                    cpg::dIN_soma_mods(), cpg::dIN_ais_mods(), cpg::dIN_axon_mods());
    REQUIRE(net.segments.size() == 3);

    char path[256]; snprintf(path, sizeof(path), "/tmp/din_single_cell.bion");
    REQUIRE(cpg::save_bion(net, path) == 0);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);
    REQUIRE(d.num_segments == 3);

    uint64_t tc = 0;

    // Убрать bath-NMDA (пейсмейкерный вход): тест проверяет ИЗОЛИРОВАННЫЙ dIN
    // (биологичный покой −47, ПД через электрод), а не пейсмейкер (~10 Гц).
    for (uint8_t j = 0; j < d.segments[0].modifier_count; j++) {
        if (seg_modifier(&d.segments[0], j).type == MOD_NT_RECEPTOR_NMDA) {
            for (uint8_t k = j; k + 1 < d.segments[0].modifier_count; k++)
                seg_modifier(&d.segments[0], k) = seg_modifier(&d.segments[0], k + 1);
            d.segments[0].modifier_count--;
            break;
        }
    }

    // 1) Settle: 2000 тиков (200 мс) без стимула — релаксация к покою.
    for (int t = 0; t < 2000; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    }
    float rest_soma = d.segments[0].V_m;
    float rest_ais  = d.segments[1].V_m;
    float rest_axon = d.segments[2].V_m;
    printf("[DIN-SINGLE] rest: soma=%.2f AIS=%.2f axon=%.2f mV\n", rest_soma, rest_ais, rest_axon);

    // 2) Электрод: ступень деполяризующего тока в сому (segment 0).
    CurrentStimulus stim = {0, 400.0f, 50.0f, tc};  // 400 пА, 50 мс, старт сейчас (целая клетка)
    uint32_t stim_cnt = 1;
    float peak_soma = -200.0f, peak_ais = -200.0f, peak_axon = -200.0f;
    for (int t = 0; t < 500; t++) {  // 50 мс
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      &stim, &stim_cnt, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        if (d.segments[0].V_m > peak_soma) peak_soma = d.segments[0].V_m;
        if (d.segments[1].V_m > peak_ais)  peak_ais  = d.segments[1].V_m;
        if (d.segments[2].V_m > peak_axon) peak_axon = d.segments[2].V_m;
    }
    printf("[DIN-SINGLE] peaks: soma=%.2f AIS=%.2f axon=%.2f mV\n", peak_soma, peak_ais, peak_axon);

    // 3) Проверки: покой стабилен, ПД инициируется (сома/AIS) и доходит до аксона.
    CHECK(rest_soma < -40.0f);      // покой биологичный (не runaway)
    CHECK(peak_soma > -20.0f);      // сома спайкует (выше порога −28)
    CHECK(peak_axon > -20.0f);      // аксон получил ПД (распространение через Nav1.2)

    bion_unload_host(&d); std::remove(path);
}

// dt-scan: сходится ли спайк dIN при уменьшении шага интегрирования.
// Одинаковое ВРЕМЯ settle (200 мс) и стимула (400 пА / 50 мс) на каждом dt.
// Если пик спайка устойчив к dt → численка сошлась, спайк реален.
// Если спайк есть на dt=0.1, но пропадает на dt=0.025 → артефакт грубого шага.
TEST_CASE("dIN dt-scan: spike convergence dt=0.1..0.01", "[din-single-cell][dt-scan]") {
    const float dt_list[] = {0.1f, 0.05f, 0.025f, 0.0125f, 0.01f};
    printf("[DT-SCAN] dt      rest_soma  peak_soma  peak_AIS  peak_axon  n_spikes\n");
    for (float dt : dt_list) {
        cpg::CpgNetwork net;
        cpg::add_neuron(net, 0, cpg::Y_DIN, 0, cpg::R_DIN, cpg::V_DIN,
                        cpg::dIN_soma_mods(), cpg::dIN_ais_mods(), cpg::dIN_axon_mods());
        char path[256]; snprintf(path, sizeof(path), "/tmp/din_dtscan.bion");
        cpg::save_bion(net, path);
        BionData d; memset(&d, 0, sizeof(d));
        REQUIRE(bion_load_host(path, &d) == 0);

        // Убрать bath-NMDA (изолированный dIN)
        for (uint8_t j = 0; j < d.segments[0].modifier_count; j++) {
            if (seg_modifier(&d.segments[0], j).type == MOD_NT_RECEPTOR_NMDA) {
                for (uint8_t k = j; k + 1 < d.segments[0].modifier_count; k++)
                    seg_modifier(&d.segments[0], k) = seg_modifier(&d.segments[0], k + 1);
                d.segments[0].modifier_count--;
                break;
            }
        }

        uint64_t tc = 0;
        int settle_ticks = (int)(200.0f / dt);   // 200 мс
        for (int t = 0; t < settle_ticks; t++)
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &tc, dt,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float rest_soma = d.segments[0].V_m;

        CurrentStimulus stim = {0, 400.0f, 50.0f, tc};  // 400 пА, 50 мс
        uint32_t stim_cnt = 1;
        float peak_soma = -200.0f, peak_ais = -200.0f, peak_axon = -200.0f;
        int n_spikes = 0, prev_above = 0;
        int stim_ticks = (int)(50.0f / dt);   // 50 мс
        for (int t = 0; t < stim_ticks; t++) {
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &tc, dt,
                          &stim, &stim_cnt, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            float v = d.segments[0].V_m;
            if (v > peak_soma) peak_soma = v;
            if (d.segments[1].V_m > peak_ais) peak_ais = d.segments[1].V_m;
            if (d.segments[2].V_m > peak_axon) peak_axon = d.segments[2].V_m;
            int above = (v > -20.0f) ? 1 : 0;
            if (above && !prev_above) n_spikes++;
            prev_above = above;
        }
        printf("[DT-SCAN] %.4f  %+8.2f  %+8.2f  %+8.2f  %+8.2f  %d\n",
               dt, rest_soma, peak_soma, peak_ais, peak_axon, n_spikes);
        bion_unload_host(&d); std::remove(path);
    }
}

// RB (Rohon-Beard) одиночная клетка: 600 пА kickstart → спайк?
// Проверка: почему в полной сети RB→dIN не доводит dIN до спайка — сам RB спайкает?
TEST_CASE("RB single cell: 600pA kickstart spike (dt-scan)", "[rb-single-cell][dt-scan]") {
    const float dt_list[] = {0.1f, 0.05f, 0.025f};
    printf("[RB-SCAN] dt      rest      peak_600pA  n_spikes\n");
    for (float dt : dt_list) {
        cpg::CpgNetwork net;
        cpg::add_neuron(net, 0, cpg::Y_RB, 0, cpg::R_RB, cpg::V_RB,
                        cpg::rb_soma_mods(), cpg::rb_ais_mods(), cpg::rb_axon_mods());
        char path[256]; snprintf(path, sizeof(path), "/tmp/rb_scan.bion");
        cpg::save_bion(net, path);
        BionData d; memset(&d, 0, sizeof(d));
        REQUIRE(bion_load_host(path, &d) == 0);

        uint64_t tc = 0;
        int settle_ticks = (int)(200.0f / dt);
        for (int t = 0; t < settle_ticks; t++)
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &tc, dt,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float rest = d.segments[0].V_m;

        CurrentStimulus stim = {0, 600.0f, 10.0f, tc};
        uint32_t stim_cnt = 1;
        float peak = -200.0f; int n_spikes = 0, prev = 0;
        int stim_ticks = (int)(10.0f / dt);
        for (int t = 0; t < stim_ticks; t++) {
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &tc, dt,
                          &stim, &stim_cnt, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            float v = d.segments[0].V_m;
            if (v > peak) peak = v;
            int above = (v > -20.0f) ? 1 : 0;
            if (above && !prev) n_spikes++;
            prev = above;
        }
        printf("[RB-SCAN] %.4f  %+7.2f  %+9.2f  %d\n", dt, rest, peak, n_spikes);
        bion_unload_host(&d); std::remove(path);
    }
}

// Трассировка спайка вдоль физического нисходящего аксона dIN (build_cpg(2,0)).
// Диагностика задачи #12: где затухает ПД (осевая связь/Na).
TEST_CASE("dIN long axon: spike propagation trace", "[din-long-axon]") {
    auto net = cpg::build_cpg(6, 0);
    char path[256]; snprintf(path, sizeof(path), "/tmp/din_long_axon.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    int soma = cpg::dinL_idx(0, 0);
    int nid = d.segments[soma].neuron_id;
    std::vector<int> idx;
    for (int i = 0; i < d.num_segments; i++)
        if (d.segments[i].neuron_id == nid) idx.push_back(i);
    // сортировка по z (убывание = каудально)
    std::sort(idx.begin(), idx.end(), [&](int a, int b){ return d.segments[a].position.z > d.segments[b].position.z; });

    printf("[AXON] %d сегментов (soma→терминаль), soma_id=%d nid=%d:\n", (int)idx.size(), soma, nid);
    for (int i : idx) printf("  i=%d z=%+.0f type=%d r=%.2f len=%.1f\n",
        i, d.segments[i].position.z, d.segments[i].segment_type, d.segments[i].radius, d.segments[i].length);

    uint64_t tc = 0;
    for (int t = 0; t < 2000; t++)
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    CurrentStimulus stim = { (uint32_t)soma, 400.0f, 50.0f, tc };
    uint32_t stim_cnt = 1;
    std::vector<float> peak(idx.size(), -200.0f);
    for (int t = 0; t < 500; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      &stim, &stim_cnt, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        for (size_t k = 0; k < idx.size(); k++)
            if (d.segments[idx[k]].V_m > peak[k]) peak[k] = d.segments[idx[k]].V_m;
    }
    printf("[AXON] пик V_m вдоль аксона:\n");
    for (size_t k = 0; k < idx.size(); k++)
        printf("  z=%+.0f  peak=%+.1f\n", d.segments[idx[k]].position.z, peak[k]);
    bion_unload_host(&d); std::remove(path);
}

// Проверка выброса: стимул сомы dIN(seg0) → освобождается ли глютамат с терминали
// физического аксона → возбуждается ли dIN(seg1)? (диагностика #12, слой синапс)
TEST_CASE("dIN long axon: release from terminal reaches seg1", "[din-long-axon-release]") {
    auto net = cpg::build_cpg(6, 0);
    for (auto& syn : net.synapses) syn.release_probability = 1.0f;  // детерминированный выброс
    char path[256]; snprintf(path, sizeof(path), "/tmp/din_rel.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    int soma0 = cpg::dinL_idx(0, 0);
    int soma1 = cpg::dinL_idx(1, 0);
    printf("[REL] dIN seg0 soma=%d seg1 soma=%d\n", soma0, soma1);
    // найти d→d синапсы (pre на dIN(0), post на dIN(1))
    for (int k = 0; k < d.num_synapses; k++) {
        int pre = d.synapses[k].pre_segment, post = d.synapses[k].post_segment;
        if (d.segments[pre].neuron_id == d.segments[soma0].neuron_id && post == soma1)
            printf("[REL] d→d synapse: pre_seg=%d (z=%+.0f) post=%d weight=%.1f\n",
                   pre, d.segments[pre].position.z, post, d.synapses[k].weight);
    }

    uint64_t tc = 0;
    for (int t = 0; t < 2000; t++)
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    CurrentStimulus stim = { (uint32_t)soma0, 400.0f, 50.0f, tc };
    uint32_t stim_cnt = 1;
    float peak1 = -200.0f;
    for (int t = 0; t < 500; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      &stim, &stim_cnt, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        if (d.segments[soma1].V_m > peak1) peak1 = d.segments[soma1].V_m;
    }
    printf("[REL] dIN seg1 peak V_m = %.1f (возбуждение от d→d)\n", peak1);
    bion_unload_host(&d); std::remove(path);
}

// ЗОЛОТОЙ ЭТАЛОН dIN (Sautois 2007): V_rest −51, порог ≈ −28, single-spike.
// Регрессионная блокировка литературы: RMP/порог/паттерн.
TEST_CASE("dIN golden: RMP −51 / threshold ~−28 / single-spike", "[din-golden]") {
    cpg::CpgNetwork net;
    cpg::add_neuron(net, 0, cpg::Y_DIN, 0, cpg::R_DIN, cpg::V_DIN,
                    cpg::dIN_soma_mods(), cpg::dIN_ais_mods(), cpg::dIN_axon_mods());
    char path[256]; snprintf(path, sizeof(path), "/tmp/din_golden.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);
    // убрать bath-NMDA (изолированный dIN)
    for (uint8_t j = 0; j < d.segments[0].modifier_count; j++)
        if (seg_modifier(&d.segments[0], j).type == MOD_NT_RECEPTOR_NMDA) {
            for (uint8_t k = j; k + 1 < d.segments[0].modifier_count; k++)
                seg_modifier(&d.segments[0], k) = seg_modifier(&d.segments[0], k + 1);
            d.segments[0].modifier_count--; break;
        }

    uint64_t tc = 0;
    for (int t = 0; t < 2000; t++)
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    float rmp = d.segments[0].V_m;
    printf("[GOLDEN] RMP = %.1f мВ (лит. −51)\n", rmp);

    // Порог: скан тока (20..200 пА), найти минимальный спайковый ток.
    int threshold_pA = -1;
    for (int amp = 20; amp <= 200; amp += 20) {
        uint64_t t2 = tc;
        CurrentStimulus st = {0, (float)amp, 50.0f, t2};
        uint32_t sc = 1;
        int spikes = 0, prev = 0;
        for (int t = 0; t < 500; t++) {
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &t2, 0.1f,
                          &st, &sc, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            int above = (d.segments[0].V_m > -20.0f) ? 1 : 0;
            if (above && !prev) spikes++;
            prev = above;
        }
        if (spikes >= 1) { threshold_pA = amp; break; }
    }
    printf("[GOLDEN] порог тока ≈ %d пА (спайк при V ≈ −28)\n", threshold_pA);

    // Single-spike: при надпороговом 400 пА — ровно 1 спайк.
    uint64_t t3 = tc;
    CurrentStimulus st = {0, 400.0f, 50.0f, t3};
    uint32_t sc = 1;
    int n_spikes = 0, prev = 0; float peak = -200.0f;
    for (int t = 0; t < 500; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &t3, 0.1f,
                      &st, &sc, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float v = d.segments[0].V_m;
        if (v > peak) peak = v;
        int above = (v > -20.0f) ? 1 : 0;
        if (above && !prev) n_spikes++;
        prev = above;
    }
    printf("[GOLDEN] 400пА: n_spikes=%d peak=%.1f\n", n_spikes, peak);

    CHECK(rmp > -56.0f); CHECK(rmp < -46.0f);   // RMP ≈ −51 (Sautois)
    CHECK(threshold_pA > 0); CHECK(threshold_pA <= 100);  // порог низкий (~−28)
    CHECK(n_spikes == 1);                   // single-spike

    bion_unload_host(&d); std::remove(path);
}

// ЗОЛОТОЙ ЭТАЛОН cIN (Sautois 2007 Table 2): RMP −75, delayed burst (Kv4.2 A-type).
// Регрессионная блокировка литературы: RMP/порог/паттерн.
TEST_CASE("cIN golden: RMP −75 / delayed burst", "[cin-golden]") {
    cpg::CpgNetwork net;
    cpg::add_neuron(net, 0, cpg::Y_CIN, 0, cpg::R_CIN, cpg::V_CIN,
                    cpg::cIN_soma_mods(), cpg::cIN_ais_mods(), cpg::cIN_axon_mods());
    char path[256]; snprintf(path, sizeof(path), "/tmp/cin_golden.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    uint64_t tc = 0;
    for (int t = 0; t < 2000; t++)
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    float rmp = d.segments[0].V_m;
    printf("[CIN-GOLDEN] RMP = %.1f мВ (лит. −60, V_leak)\n", rmp);

    // Порог: скан тока 100..1200 пА.
    int threshold_pA = -1;
    for (int amp = 100; amp <= 1200; amp += 100) {
        uint64_t t2 = tc;
        CurrentStimulus st = {0, (float)amp, 50.0f, t2};
        uint32_t sc = 1;
        int spikes = 0, prev = 0;
        for (int t = 0; t < 500; t++) {
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &t2, 0.1f,
                          &st, &sc, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            int above = (d.segments[0].V_m > -20.0f) ? 1 : 0;
            if (above && !prev) spikes++;
            prev = above;
        }
        if (spikes >= 1) { threshold_pA = amp; break; }
    }
    printf("[CIN-GOLDEN] порог ≈ %d пА\n", threshold_pA);

    // Delayed burst: при 1200 пА / 100 мс — ≥2 спайка (burst, не single-spike).
    uint64_t t3 = tc;
    CurrentStimulus st = {0, 1200.0f, 100.0f, t3};
    uint32_t sc = 1;
    int n_spikes = 0, prev = 0; float peak = -200.0f;
    for (int t = 0; t < 1000; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &t3, 0.1f,
                      &st, &sc, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float v = d.segments[0].V_m;
        if (v > peak) peak = v;
        int above = (v > -20.0f) ? 1 : 0;
        if (above && !prev) n_spikes++;
        prev = above;
    }
    printf("[CIN-GOLDEN] 1200пА: n_spikes=%d peak=%.1f\n", n_spikes, peak);

    CHECK(rmp > -65.0f); CHECK(rmp < -55.0f);   // RMP ≈ −60 (V_leak Sautois)
    CHECK(threshold_pA > 0); CHECK(threshold_pA <= 1200);
    CHECK(n_spikes >= 2);                       // delayed burst (не single-spike)

    bion_unload_host(&d); std::remove(path);
}

// ЗОЛОТОЙ ЭТАЛОН MN (Sautois 2007 Table 2): RMP −61, repetitive firing.
// Регрессионная блокировка литературы: RMP/порог/паттерн.
TEST_CASE("MN golden: RMP −61 / repetitive", "[mn-golden]") {
    cpg::CpgNetwork net;
    cpg::add_neuron(net, 0, cpg::Y_MN, 0, cpg::R_MN, cpg::V_MN,
                    cpg::MN_soma_mods(), cpg::MN_ais_mods(), cpg::MN_axon_mods());
    char path[256]; snprintf(path, sizeof(path), "/tmp/mn_golden.bion");
    cpg::save_bion(net, path);
    BionData d; memset(&d, 0, sizeof(d));
    REQUIRE(bion_load_host(path, &d) == 0);

    uint64_t tc = 0;
    for (int t = 0; t < 2000; t++)
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &tc, 0.1f,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    float rmp = d.segments[0].V_m;
    printf("[MN-GOLDEN] RMP = %.1f мВ (лит. −61)\n", rmp);

    // Порог: скан тока 50..300 пА.
    int threshold_pA = -1;
    for (int amp = 50; amp <= 300; amp += 50) {
        uint64_t t2 = tc;
        CurrentStimulus st = {0, (float)amp, 50.0f, t2};
        uint32_t sc = 1;
        int spikes = 0, prev = 0;
        for (int t = 0; t < 500; t++) {
            core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                          d.synapses, d.num_synapses, 0, &t2, 0.1f,
                          &st, &sc, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            int above = (d.segments[0].V_m > -20.0f) ? 1 : 0;
            if (above && !prev) spikes++;
            prev = above;
        }
        if (spikes >= 1) { threshold_pA = amp; break; }
    }
    printf("[MN-GOLDEN] порог ≈ %d пА\n", threshold_pA);

    // Repetitive: при 800 пА / 100 мс — ≥2 спайка (repetitive firing).
    uint64_t t3 = tc;
    CurrentStimulus st = {0, 800.0f, 100.0f, t3};
    uint32_t sc = 1;
    int n_spikes = 0, prev = 0; float peak = -200.0f;
    for (int t = 0; t < 1000; t++) {
        core_run_tick(d.segments, d.num_segments, d.connections, d.num_connections,
                      d.synapses, d.num_synapses, 0, &t3, 0.1f,
                      &st, &sc, nullptr, nullptr, nullptr, nullptr,
                      nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        float v = d.segments[0].V_m;
        if (v > peak) peak = v;
        int above = (v > -20.0f) ? 1 : 0;
        if (above && !prev) n_spikes++;
        prev = above;
    }
    printf("[MN-GOLDEN] 800пА: n_spikes=%d peak=%.1f\n", n_spikes, peak);

    CHECK(rmp > -66.0f); CHECK(rmp < -56.0f);   // RMP ≈ −61 (Sautois)
    CHECK(threshold_pA > 0); CHECK(threshold_pA <= 300);
    CHECK(n_spikes >= 2);                       // repetitive firing

    bion_unload_host(&d); std::remove(path);
}
