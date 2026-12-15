// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Динамическая верификация aCC_MN (MN1-Ib) — моторный нейрон личинки Drosophila.
// Собрать blueprint NeuronLibrary::Drosophila::aCC_MN() → симулировать (Core run_tick)
// → измерить V_rest сомы и форму спайка (пик / rise rate / ширина) при I_clamp.
//
// Источник модели: Günay, Sieling, Dharmar, Lin, Wolfram, Marley, Baines, Prinz 2015
//   (PLoS Comput Biol 11(5):e1004189; ModelDB 152028).
//   Сома пассивная (неселективная утечка «pas» = K2P 0.02 + NALCN 0.0021 + Na/K-насос),
//   активные каналы — на аксоне (SIZ): I_NaT (para) 133.3 кан/µm², I_NaP (DmNav10) 0.061, I_Ks (Shab) 772.7.
//   Номинал покоя blueprint −60 мВ; ПД инициируется в аксоне.
//
// Правило: feedback_neuron_verification.md (юстировка ТОЛЬКО в литературных рамках;
//   никаких правок Core/других blueprints ради прохождения теста).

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

// ── Мини-обвязка: blueprint → NetworkModel → .bion → Core → run_tick ─────────
// Зеркало NeuronSim из BioNeuronStudio/tests/test_neuron_dynamics.cpp.
struct NeuronSim {
    CoreData data = nullptr;
    void* segs = nullptr;
    uint32_t n = 0;
    uint32_t nconn = 0;
    uint32_t nsyn = 0;
    void* conns = nullptr;
    void* syns = nullptr;
    uint64_t tick = 0;
    float dt = 0.01f;  // мс на тик (pA/pF·dt[мс] = мВ)
    void *stim=nullptr, *stim_cnt=nullptr, *vcl=nullptr, *vcl_cnt=nullptr,
         *rmp=nullptr, *rmp_cnt=nullptr, *ion=nullptr, *ion_cnt=nullptr,
         *lig=nullptr, *lig_cnt=nullptr, *mech=nullptr, *mech_cnt=nullptr;

    bool init(const NeuronBlueprint& bp) {
        NetworkModel model;
        assembleNeuron(model, bp, 0.0f);
        char path[256], safe[256];
        snprintf(safe, sizeof(safe), "%s", bp.name);
        for (char* p = safe; *p; ++p)
            if (*p == '/' || *p == ' ' || *p == '(' || *p == ')') *p = '_';
        snprintf(path, sizeof(path), "/tmp/test_drosophila_mn_%s.bion", safe);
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
        core_get_stimulus_buffers(&stim, &stim_cnt, &vcl, &vcl_cnt, &rmp, &rmp_cnt,
                                  &ion, &ion_cnt, &lig, &lig_cnt, &mech, &mech_cnt);
        tick = 0;
        return true;
    }

    void run(uint32_t ticks) {
        for (uint32_t i = 0; i < ticks; i++)
            core_run_tick(segs, n, conns, nconn, syns, nsyn, 0 /*MODE_BIOLOGICAL*/, &tick, dt,
                          stim, stim_cnt, vcl, vcl_cnt, rmp, rmp_cnt, ion, ion_cnt,
                          lig, lig_cnt, mech, mech_cnt);
    }

    int size() { return core_seg_size(); }

    // V_m сомы (SegmentType::SOMA == 1).
    float somaVm() {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 1) return core_seg_vm(s);
        }
        return 0.0f;
    }

    // Первый сегмент заданного типа (SOMA=1, AXON=2...). 0 = не найден.
    uint32_t firstSegOfType(uint8_t type) {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == type) return core_seg_id(s);
        }
        return 0;
    }

    // Средний аксонный сегмент (представитель SIZ): активные NaT/NaP/Ks.
    uint32_t midAxonId() {
        int sz = size();
        uint32_t ids[64]; int cnt = 0;
        for (uint32_t i = 0; i < n && cnt < 64; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            if (core_seg_segtype(s) == 2) ids[cnt++] = core_seg_id(s);
        }
        if (cnt == 0) return 0;
        return ids[cnt / 2];
    }

    void dumpSegments() {
        int sz = size();
        for (uint32_t i = 0; i < n; i++) {
            char* s = (char*)segs + (size_t)i * sz;
            printf("[SEG] id=%u type=%u Vm=%.2f\n",
                   core_seg_id(s), core_seg_segtype(s), core_seg_vm(s));
        }
    }
};

// ── Метрики спайка, снятые с трассы (max V_m по всем сегментам за тик) ────────
struct SpikeMetrics {
    float   peak = -1000.0f;        // глобальный пик V_m (по всем сегментам)
    uint32_t peak_seg_id = 0;
    uint8_t  peak_seg_type = 0;
    float   soma_peak = -1000.0f;   // пик V_m сомы
    float   rise_rate = 0.0f;       // max dV/dt ПОСЛЕ стимула, мВ/мс (NaT-фронт ПД)
    int     crossings = 0;          // число пересечений порога −20 мВ (глобальный max)
    float   width_above0_ms = 0;    // суммарная длительность V_m > 0 мВ, мс
};

// Прогон ticks, снимающий метрики спайка. stim уже добавлен вызывающим.
// rise_skip_ticks — тики, в течение которых не считаем rise rate (окно I_clamp:
//   искусственный ступенчатый фронт деполяризации маскировал бы NaT-фронт ПД).
SpikeMetrics runTrackSpike(NeuronSim& sim, uint32_t ticks, uint32_t rise_skip_ticks,
                           float thresh = -20.0f) {
    SpikeMetrics m;
    int sz = sim.size();
    float prev_global = sim.somaVm();
    bool above = false;
    for (uint32_t t = 0; t < ticks; t++) {
        sim.run(1);
        float gmax = -1000.0f;
        uint32_t gid = 0; uint8_t gtype = 0;
        float soma = 0.0f;
        for (uint32_t i = 0; i < sim.n; i++) {
            char* s = (char*)sim.segs + (size_t)i * sz;
            float vm = core_seg_vm(s);
            if (core_seg_segtype(s) == 1) soma = vm;
            if (vm > gmax) { gmax = vm; gid = core_seg_id(s); gtype = core_seg_segtype(s); }
        }
        if (gmax > m.peak) { m.peak = gmax; m.peak_seg_id = gid; m.peak_seg_type = gtype; }
        if (soma > m.soma_peak) m.soma_peak = soma;
        // Rise rate вне окна стимула — это фронт ПД (NaT), а не ступенька I_clamp.
        if (t >= rise_skip_ticks) {
            float dr = (gmax - prev_global) / sim.dt;
            if (dr > m.rise_rate) m.rise_rate = dr;
        }
        prev_global = gmax;
        // Пороговые пересечения (счёт спайков).
        if (!above && gmax >= thresh) { above = true; m.crossings++; }
        if (above && gmax < thresh) above = false;
        // Ширина: время, пока V_m > 0 мВ.
        if (gmax > 0.0f) m.width_above0_ms += sim.dt;
    }
    return m;
}

// Свежий прогон: settle → I_clamp в целевой сегмент → сбор метрик спайка.
SpikeMetrics measureSpike(uint32_t target_seg_id, float amp_pA, float dur_ms) {
    NeuronSim sim;
    SpikeMetrics m;
    if (!sim.init(NeuronLibrary::Drosophila::aCC_MN())) { m.peak = -2000.0f; return m; }
    sim.run(2000);  // settle (как в test_neuron_dynamics)
    core_clear_stimuli();
    core_add_current_stimulus(target_seg_id, amp_pA, dur_ms, sim.tick);
    uint32_t dur_ticks = (uint32_t)(dur_ms / sim.dt);
    m = runTrackSpike(sim, dur_ticks + (uint32_t)(25.0f / sim.dt), dur_ticks);  // стимул + 25 мс хвоста
    return m;
}

}  // namespace

// ── RMP: сома aCC_MN в биологическом диапазоне вокруг −60 мВ ─────────────────
TEST_CASE("aCC_MN resting membrane potential ~ -60 mV", "[drosophila][acc_mn][rmp]") {
    NeuronSim sim;
    REQUIRE(sim.init(NeuronLibrary::Drosophila::aCC_MN()));

    // Прогрев (settle) 2000 тиков (20 мс) — как в эталонном харнессе test_neuron_dynamics.
    sim.run(2000);
    float vrest = sim.somaVm();
    printf("[TEST] aCC_MN soma V_rest (t=20ms) = %.2f mV\n", vrest);
    sim.dumpSegments();

    // Биологический диапазон покоя (не runaway, не NaN).
    REQUIRE(vrest < -40.0f);
    REQUIRE(vrest > -80.0f);
    // Номинал Günay 2015 ~ -60 мВ; допуск ±15 мВ (юстировочный старт, пассивная сома).
    CHECK(vrest == Approx(-60.0f).margin(15.0f));

    // ── Стабильность покоя: долговременный дрейф сомы ──
    // Неселективная утечка Günay «pas» (E_pas≈−60) смоделирована как K⁺-утечка (K2P 0.02)
    // + Na⁺-утечка (NALCN 0.0021). NALCN-вход балансирует K2P + электрогенный насос (1500),
    // поэтому V_m удерживается у −60 мВ, а НЕ дрейфует к нижнему пределу (−120 мВ).
    sim.run(18000);  // до 200 мс
    float vlong = sim.somaVm();
    printf("[RMP] aCC_MN soma V_m(t=200ms) = %.2f mV — стабильный покой ≈−60 "
           "(K2P 0.02 + NALCN 0.0021 + pump 1500)\n", vlong);
    // Стабильный покой: не убегает к −120 и не деполяризуется; −60 ± 10 мВ.
    REQUIRE(vlong > -75.0f);
    REQUIRE(vlong < -45.0f);
    CHECK(vlong == Approx(-60.0f).margin(10.0f));
}

// ── Спайк: I_clamp на аксоне (SIZ) → ПД (глобальный пик V_m) ─────────────────
TEST_CASE("aCC_MN spikes on current injection", "[drosophila][acc_mn][spike]") {
    // Активные каналы (NaT/NaP/Ks) — только на аксоне (приближение равномерного SIZ).
    // Сома пассивная, поэтому ПД инициируем прямо в аксоне (current clamp на SIZ),
    // а пик меряем по максимуму V_m среди ВСЕХ сегментов (спайк = где угодно в клетке).
    NeuronSim probe;
    REQUIRE(probe.init(NeuronLibrary::Drosophila::aCC_MN()));
    uint32_t axon_id = probe.midAxonId();
    REQUIRE(probe.firstSegOfType(1 /*SOMA*/) != 0);
    REQUIRE(axon_id != 0);

    // КОРОТКИЙ импульс (300 пА × 1 мс) в средний аксонный сегмент (SIZ) → ОДИН ПД.
    // Внимание: длинный I_clamp (например 50 мс) загоняет аксон в деполяризационный
    // блок — V_m залипает на верхнем пределе +150 мВ (это НЕ ПД, а артефакт I_clamp).
    // Короткий импульс вызывает транзиентный ПД: пик достигается ПОСЛЕ конца импульса
    // (самоподдерживающийся NaT-спайк), затем медленная реполяризация через Ks.
    SpikeMetrics m = measureSpike(axon_id, 300.0f, 1.0f);

    printf("[TEST] aCC_MN I_clamp(300pA/1ms)@axon(id=%u): peak=%.2f mV (seg id=%u type=%u), "
           "soma_peak=%.2f mV, rise(post-stim)=%.1f mV/ms, crossings(-20mV)=%d, width(>0mV)=%.2f ms\n",
           axon_id, m.peak, m.peak_seg_id, m.peak_seg_type, m.soma_peak,
           m.rise_rate, m.crossings, m.width_above0_ms);

    // Биологическая проверка здравого смысла: клетка РЕАЛЬНО спайкает (пик > −20 мВ).
    REQUIRE(m.peak > -20.0f);
    // Полноценный ПД пересекает нуль (NaT 133 кан/µm², E_Na ≫ 0).
    CHECK(m.peak > 0.0f);
    // Пик НЕ у верхнего предела +150 мВ → это ПД, а не деполяризационный блок I_clamp.
    CHECK(m.peak < 140.0f);
    // Однократный надпороговый импульс → как минимум один спайк.
    CHECK(m.crossings >= 1);
    // TODO(phase2): заменить пороги на точные значения Günay 2015 Table 1 (peak /
    //   rise rate / width) после калибровки полной SIZ-морфологии (дистальный
    //   axon_ext[1] ~70 µm) и добавления недостающих быстрых Kf/KA/Ca-KCa
    //   проводимостей (в модели Günay 2015 они не вставлены — см. отчёт фазы 1).
}
