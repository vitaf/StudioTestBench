// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Консолидация дрозофилы (фаза #143): NMJ homeostasis + cAMP/PKA гомеостаз +
// mushroom body обучение через генную сеть (register_gene_rule/register_gene_mod_map).

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "gene_interface.h"
#include "drosophila_consolidation.h"

using namespace DrosophilaConsolidation;

TEST_CASE("drosophila consolidation: registers 6 genes in pool", "[drosophila][consolidation][gene]") {
    gene_builtin_register();
    drosophila_gene_register();
    Nucleus nc{};
    gene_pool_init(&nc);
    REQUIRE(nc.gene_count == 74);   // 68 builtin + 6 drosophila
    REQUIRE(gene_activity_slot(&nc, DGENE_DKCNQ) != nullptr);
    REQUIRE(gene_activity_slot(&nc, DGENE_GLURIIA) != nullptr);
    REQUIRE(gene_activity_slot(&nc, DGENE_WIT) != nullptr);
}

TEST_CASE("drosophila consolidation: gene rules registered", "[drosophila][consolidation][gene]") {
    gene_builtin_register();
    drosophila_gene_register();
    REQUIRE(gene_rule_table[DGENE_PKA].rate == 0.005f);
    REQUIRE(gene_rule_table[DGENE_DKCNQ].n_inputs == 2);
    REQUIRE(gene_rule_table[DGENE_DUNCE].n_inputs == 0);       // конститутивный (PDE)
    REQUIRE(gene_rule_table[DGENE_WIT].inputs[0].src_id == DGENE_GLURIIA);  // BMP ← GluRIIA
}

TEST_CASE("drosophila consolidation: gene_to_mod maps GluRIIA + para", "[drosophila][consolidation][gene]") {
    gene_builtin_register();
    drosophila_gene_register();
    REQUIRE(gene_mod_map[DGENE_GLURIIA].mod_type == MOD_GLURIIA);
    REQUIRE(gene_mod_map[DGENE_PKA].mod_type == MOD_PARA_NA);   // интринсивный гомеостаз → NaT
}

TEST_CASE("drosophila consolidation: phase1 drives PKA from cAMP", "[drosophila][consolidation][gene]") {
    gene_builtin_register();
    drosophila_gene_register();
    Nucleus nc{};
    gene_pool_init(&nc);
    nc.pcreb_level = 0.8f;   // активность → rutabaga (AC) → cAMP → PKA
    run_gene_phase1(&nc, 0.0f, 1.0f);
    // PKA растёт от rutabaga (а dunce деградирует cAMP → ингибирует)
    REQUIRE(GENE_ACT(&nc, DGENE_PKA) > 0.0f);
    REQUIRE(GENE_ACT(&nc, DGENE_DUNCE) >= 0.0f);   // clamp [0,1]
    REQUIRE(GENE_ACT(&nc, DGENE_DUNCE) <= 1.0f);
}
