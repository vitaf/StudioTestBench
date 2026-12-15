// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Импорт коннектома личинки Drosophila (Winding 2023) → .bion → roundtrip.
// Источник: all-all_connectivity_matrix.csv (2952×2952, pre→post syn_count) +
// annotations.csv (celltype). Фаза 6.1: био-аннотация — тип→blueprint (soma-моды) +
// NT→рецептор (skeleton_nt.csv, Eckstein GT). Проверяет: число нейронов/синапсов +
// рецепторы по NT (nAChR/GABA_A/GluCl) + roundtrip через Save/Load.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "connectome_import.h"
#include "serialization.h"
#include <cstdio>
#include <cstring>

static const char* data_dir() {
    const char* env = getenv("DROSOPHILA_CONNECTOME_DIR");
    return env ? env : "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/Supplementary-Data-S1";
}

static const char* nt_csv_path() {
    const char* env = getenv("DROSOPHILA_NT_CSV");
    return env ? env : "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/skeleton_nt.csv";
}

static const char* neuropeptide_csv_path() {
    const char* env = getenv("DROSOPHILA_NEUROPEPTIDE_TSV");
    return env ? env : "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/neuropeptide_map.tsv";
}

TEST_CASE("connectome import: larva → NetworkModel → .bion roundtrip", "[drosophila][connectome]") {
    char matrix[1024], annot[1024];
    snprintf(matrix, sizeof(matrix), "%s/all-all_connectivity_matrix.csv", data_dir());
    snprintf(annot, sizeof(annot), "%s/annotations.csv", data_dir());

    FILE* f = fopen(matrix, "rb");
    if (!f) { WARN("данные Winding 2023 не найдены — пропускаем (путь: " << matrix << ")"); return; }
    fclose(f);

    NetworkModel model;
    uint32_t n_syn = ConnectomeImport::import_larva(model, matrix, annot, nt_csv_path(), neuropeptide_csv_path());

    INFO("neurons=" << model.neurons.size() << " synapses=" << n_syn);
    REQUIRE(model.neurons.size() > 2000);       // ~2952 нейрона
    REQUIRE(n_syn > 100000);                    // ~352k синапсов

    // ── Био-аннотация: каждый нейрон получил soma-моды blueprint ──
    int neurons_with_mods = 0;
    for (auto& seg : model.segments) if (!seg.modifiers.empty()) neurons_with_mods++;
    REQUIRE(neurons_with_mods == (int)model.segments.size());

    // ── Био-аннотация: рецепторы по NT (НЕ все AMPA — дрозофила Glu→GluCl, ACh→nAChR) ──
    int n_ach = 0, n_gaba = 0, n_glucl = 0, n_amap = 0, n_other = 0;
    for (auto& sy : model.synapses) {
        auto t = (ModifierType)sy.post_receptors[0].type;
        if      (t == ModifierType::MOD_NT_RECEPTOR_NICOTINIC) n_ach++;
        else if (t == ModifierType::MOD_NT_RECEPTOR_GABAA)     n_gaba++;
        else if (t == ModifierType::MOD_GLUCL)                 n_glucl++;
        else if (t == ModifierType::MOD_NT_RECEPTOR_AMPA)      n_amap++;
        else                                                    n_other++;
    }
    INFO("receptors: nAChR=" << n_ach << " GABA_A=" << n_gaba << " GluCl=" << n_glucl
         << " AMPA=" << n_amap << " other=" << n_other);
    REQUIRE(n_ach > 0);     // ACh → nAChR (возбуждающий)
    REQUIRE(n_gaba > 0);    // GABA → GABA_A (тормозный)
    REQUIRE(n_glucl > 0);   // Glu → GluCl (тормозный)
    REQUIRE(n_amap == 0);   // дрозофила НЕ использует AMPA

    // Roundtrip: SaveNetwork → LoadNetwork
    const char* path = "/tmp/test_connectome_import_larva.bion";
    REQUIRE(SaveNetwork(model, path));

    NetworkModel loaded;
    REQUIRE(LoadNetwork(loaded, path));
    REQUIRE(loaded.neurons.size() == model.neurons.size());
    REQUIRE(loaded.segments.size() == model.segments.size());
    REQUIRE(loaded.synapses.size() == model.synapses.size());
    std::remove(path);

    printf("[CONNECTOME-IMPORT] %zu neurons, %u synapses roundtrip OK (nAChR=%d GABA_A=%d GluCl=%d)\n",
           model.neurons.size(), n_syn, n_ach, n_gaba, n_glucl);
}

TEST_CASE("peptide_to_receptor: нейропептид → GPCR-рецептор (#153)", "[drosophila][connectome]") {
    REQUIRE(ConnectomeImport::peptide_to_receptor("NPF (neuropeptide F)") == ModifierType::MOD_NPFR);
    REQUIRE(ConnectomeImport::peptide_to_receptor("Dms (myosuppressin)") == ModifierType::MOD_DMSR1);
    REQUIRE(ConnectomeImport::peptide_to_receptor("Hugin-PK (pyrokinin-2)") == ModifierType::MOD_PK2R1);
    REQUIRE(ConnectomeImport::peptide_to_receptor("CRZ (corazonin)") == ModifierType::MOD_CRZR);
    REQUIRE(ConnectomeImport::peptide_to_receptor("CAPA-1/CAPA-2 (pyrokinin-1)") == ModifierType::MOD_CAPAR);
    REQUIRE(ConnectomeImport::peptide_to_receptor("DH44 (diuretic hormone 44)") == ModifierType::MOD_DH44R1);
    REQUIRE(ConnectomeImport::peptide_to_receptor("DH31 (diuretic hormone 31)") == ModifierType::MOD_DH31R);
    // RTK/GC-пептиды (DILP/PTTH/EH/ITP — Фазы 2/3) и unknown → sentinel (без рецептора)
    REQUIRE(ConnectomeImport::peptide_to_receptor("DILP2/3/5 (insulin-like peptide)") == (ModifierType)-1);
    REQUIRE(ConnectomeImport::peptide_to_receptor("unknown") == (ModifierType)-1);
    REQUIRE(ConnectomeImport::peptide_to_receptor(nullptr) == (ModifierType)-1);
}
