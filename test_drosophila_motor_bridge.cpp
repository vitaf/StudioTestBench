// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Мост DN-VNC→МН (фаза #148, шаги 2-3): пул моторных нейронов aCC/MN + проводка
// нисходящих DN-VNC → МН (nAChR). Проверяет структуру + roundtrip.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "connectome_import.h"
#include "drosophila_motor_bridge.h"
#include "serialization.h"
#include <cstdio>

static const char* data_dir() {
    const char* env = getenv("DROSOPHILA_CONNECTOME_DIR");
    return env ? env : "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/Supplementary-Data-S1";
}
static const char* neuropeptide_csv_path() {
    const char* env = getenv("DROSOPHILA_NEUROPEPTIDE_TSV");
    return env ? env : "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/neuropeptide_map.tsv";
}

static const char* nt_csv_path() {
    const char* env = getenv("DROSOPHILA_NT_CSV");
    return env ? env : "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/skeleton_nt.csv";
}
static SegmentSnapshot* seg_by_id(NetworkModel& m, uint32_t id) {
    for (auto& s : m.segments) if (s.id == id) return &s;
    return nullptr;
}

TEST_CASE("motor bridge: pool + DN-VNC→MN wiring + roundtrip", "[drosophila][bridge][connectome]") {
    char matrix[1024], annot[1024];
    snprintf(matrix, sizeof(matrix), "%s/all-all_connectivity_matrix.csv", data_dir());
    snprintf(annot, sizeof(annot), "%s/annotations.csv", data_dir());
    FILE* f = fopen(matrix, "rb");
    if (!f) { WARN("данные Winding не найдены — пропускаем"); return; }
    fclose(f);

    NetworkModel model;
    uint32_t n_syn = ConnectomeImport::import_larva(model, matrix, annot, nt_csv_path(), neuropeptide_csv_path());
    REQUIRE(model.neurons.size() > 2000);
    REQUIRE(n_syn > 100000);

    // ── Пул МН: 8 сегментов × 2 (лево/право) = 16 ──
    auto mn_ids = DrosophilaMotorBridge::build_motor_pool(model, 8, true);
    REQUIRE(mn_ids.size() == 16);

    // ── Мост DN-VNC → МН ──
    uint32_t bridge = DrosophilaMotorBridge::bridge_dnvnc_to_mn(model, mn_ids);
    INFO("DN-VNC→MN синапсов: " << bridge);
    REQUIRE(bridge > 0);   // есть нисходящие нейроны и мост построен

    // ── Проверка: каждый мост-синапс nAChR ──
    size_t total_syn = model.synapses.size();
    for (size_t i = total_syn - bridge; i < total_syn; i++) {
        REQUIRE((ModifierType)model.synapses[i].post_receptors[0].type == ModifierType::MOD_NT_RECEPTOR_NICOTINIC);
    }

    // ── Roundtrip: SaveNetwork → LoadNetwork ──
    const char* path = "/tmp/test_drosophila_motor_bridge.bion";
    REQUIRE(SaveNetwork(model, path));
    NetworkModel loaded;
    REQUIRE(LoadNetwork(loaded, path));
    REQUIRE(loaded.neurons.size() == model.neurons.size());
    REQUIRE(loaded.synapses.size() == model.synapses.size());
    std::remove(path);

    printf("[MOTOR-BRIDGE] %zu neurons + %u MN, %u DN-VNC→MN bridge, %u total synapses roundtrip OK\n",
           model.neurons.size(), (unsigned)mn_ids.size(), bridge, (unsigned)model.synapses.size());
}

TEST_CASE("import_larva: full morphology (segments > neurons)", "[drosophila][bridge][connectome]") {
    char matrix[1024], annot[1024];
    snprintf(matrix, sizeof(matrix), "%s/all-all_connectivity_matrix.csv", data_dir());
    snprintf(annot, sizeof(annot), "%s/annotations.csv", data_dir());
    FILE* f = fopen(matrix, "rb");
    if (!f) { WARN("данные Winding не найдены — пропускаем"); return; }
    fclose(f);

    NetworkModel model;
    uint32_t n_syn = ConnectomeImport::import_larva(model, matrix, annot, nt_csv_path(), neuropeptide_csv_path());
    REQUIRE(model.neurons.size() > 2000);
    REQUIRE(n_syn > 100000);
    REQUIRE(model.segments.size() > model.neurons.size() * 2);   // полная морфология (сома+дендрит+аксон)
}

TEST_CASE("import_larva: synapses localized (pre=terminal, post=dendrite)", "[drosophila][bridge][connectome]") {
    char matrix[1024], annot[1024];
    snprintf(matrix, sizeof(matrix), "%s/all-all_connectivity_matrix.csv", data_dir());
    snprintf(annot, sizeof(annot), "%s/annotations.csv", data_dir());
    FILE* f = fopen(matrix, "rb");
    if (!f) { WARN("данные Winding не найдены — пропускаем"); return; }
    fclose(f);

    NetworkModel model;
    ConnectomeImport::import_larva(model, matrix, annot, nt_csv_path(), neuropeptide_csv_path());
    size_t checked = 0;
    for (auto& sy : model.synapses) {
        if (checked++ > 2000) break;
        SegmentSnapshot* pre = seg_by_id(model, sy.pre_id);
        SegmentSnapshot* post = seg_by_id(model, sy.post_id);
        REQUIRE(pre != nullptr); REQUIRE(post != nullptr);
        bool preCav = false;
        for (auto& md : pre->modifiers) if (md.type == (uint8_t)ModifierType::MOD_CAV21) preCav = true;
        // pre = аксон-терминаль с Cav2.1; сома-only нейроны (нет аксона) → fallback на сому
        REQUIRE((preCav || pre->type == SegmentType::SOMA));
        bool postOk = (post->type == SegmentType::DENDRITE || post->type == SegmentType::SOMA);
        REQUIRE(postOk);   // post = дендрит (или сома fallback)
    }
}

TEST_CASE("bridge: DN-VNC→MN maps to MN dendrite", "[drosophila][bridge][connectome]") {
    char matrix[1024], annot[1024];
    snprintf(matrix, sizeof(matrix), "%s/all-all_connectivity_matrix.csv", data_dir());
    snprintf(annot, sizeof(annot), "%s/annotations.csv", data_dir());
    FILE* f = fopen(matrix, "rb");
    if (!f) { WARN("данные Winding не найдены — пропускаем"); return; }
    fclose(f);

    NetworkModel model;
    ConnectomeImport::import_larva(model, matrix, annot, nt_csv_path(), neuropeptide_csv_path());
    auto mn = DrosophilaMotorBridge::build_motor_pool(model, 8, true);
    uint32_t bridge = DrosophilaMotorBridge::bridge_dnvnc_to_mn(model, mn);
    REQUIRE(bridge > 0);
    size_t total = model.synapses.size();
    for (size_t i = total - bridge; i < total; i++) {
        SegmentSnapshot* post = seg_by_id(model, model.synapses[i].post_id);
        REQUIRE(post != nullptr);
        // post = дендрит МН (сома-only → fallback на сому)
        REQUIRE((post->type == SegmentType::DENDRITE || post->type == SegmentType::SOMA));
    }
}

TEST_CASE("import_larva: convergence (density scales by contact count)", "[drosophila][bridge][connectome]") {
    char matrix[1024], annot[1024];
    snprintf(matrix, sizeof(matrix), "%s/all-all_connectivity_matrix.csv", data_dir());
    snprintf(annot, sizeof(annot), "%s/annotations.csv", data_dir());
    FILE* f = fopen(matrix, "rb");
    if (!f) { WARN("данные Winding не найдены — пропускаем"); return; }
    fclose(f);

    NetworkModel model;
    ConnectomeImport::import_larva(model, matrix, annot, nt_csv_path(), neuropeptide_csv_path());
    size_t checked = 0;
    for (auto& sy : model.synapses) {
        if (checked++ > 500) break;
        if (sy.post_receptor_count == 0) continue;   // нейропептидный синапс — без быстрого NT
        // плотность рецептора = ~100 каналов/контакт × w контактов (конвергенция)
        REQUIRE(sy.post_receptors[0].density == Approx(1000.0f * sy.weight).margin(1.0f));
    }
}
