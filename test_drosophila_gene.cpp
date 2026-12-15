// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Фаза 5: ген-ортологи (drosophila_gene_map) — человеческие гены → дрозофильные ортологи.
// Проверяет полноту таблицы ортологов + маппинг на существующие модификаторы.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "drosophila_gene_map.h"
#include <cstring>

TEST_CASE("gene map: table has key orthologs", "[drosophila][gene]") {
    int n = 0;
    const Drosophila::OrthologEntry* t = Drosophila::ortholog_table(&n);
    REQUIRE(n >= 11);

    // Ключевые ортологи (из PLAN_drosophila.md).
    const Drosophila::OrthologEntry* para = Drosophila::find_ortholog(26);  // SCN1A
    REQUIRE(para != nullptr);
    REQUIRE(strcmp(para->drosophila_gene, "para") == 0);

    // SCN1A → para (модификатор создан, MOD_PARA_NA=217).
    REQUIRE(para->mod_type == 217);

    // Таблица содержит Shab (KCNB) → созданный модификатор MOD_SHAB=218.
    bool has_shab = false;
    for (int i = 0; i < n; i++)
        if (strcmp(t[i].drosophila_gene, "Shab") == 0 && t[i].mod_type == 218) has_shab = true;
    REQUIRE(has_shab);
}

TEST_CASE("gene map: orthologs with created modifiers", "[drosophila][gene]") {
    int created = 0;
    int n = 0;
    const Drosophila::OrthologEntry* t = Drosophila::ortholog_table(&n);
    for (int i = 0; i < n; i++) if (t[i].mod_type != 0) created++;
    // para, Shab, eag, slo(BK) — 4 ортолога с созданными модификаторами.
    REQUIRE(created >= 4);
}

TEST_CASE("gene map: find_ortholog returns null for unknown gene", "[drosophila][gene]") {
    REQUIRE(Drosophila::find_ortholog(999) == nullptr);
}
