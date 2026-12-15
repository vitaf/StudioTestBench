// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Моторный выход личинки (фаза 6.3): МН → глутамат → GluRIIA (NMJ) → мышцы A1–A8.
// Проверяет честный интерфейс GluRIIA (Hill EC50=0.5) + сокращение мышцы от глутамата МН.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "drosophila_motor.h"
#include <cmath>

TEST_CASE("GluRIIA: Hill activation (EC50=0.5, n=2)", "[drosophila][motor][gluriia]") {
    using namespace Drosophila;
    REQUIRE(MuscleFiber::gluRIIA_open(0.0f) == Approx(0.0f).margin(1e-6));
    REQUIRE(MuscleFiber::gluRIIA_open(0.5f) == Approx(0.5f).margin(1e-3));   // EC50
    REQUIRE(MuscleFiber::gluRIIA_open(1.0f) == Approx(0.8f).margin(1e-3));   // x=2 → 4/5
    REQUIRE(MuscleFiber::gluRIIA_open(100.0f) == Approx(1.0f).margin(1e-3)); // насыщение
}

TEST_CASE("muscle contracts with MN glutamate, relaxes without", "[drosophila][motor][muscle]") {
    using namespace Drosophila;
    MuscleFiber f;
    for (int i = 0; i < 1000; i++) f.step(0.0f, 0.1f);           // без глутамата
    REQUIRE(f.contraction == Approx(0.0f).margin(1e-3));

    for (int i = 0; i < 5000; i++) f.step(1.0f, 0.1f);           // 500 мс (τ=100 мс) → open=0.8
    REQUIRE(f.contraction == Approx(0.8f).margin(0.02f));

    for (int i = 0; i < 5000; i++) f.step(0.0f, 0.1f);           // снять глутамат → расслабление
    REQUIRE(f.contraction < 0.05f);
}

TEST_CASE("motor peristalsis: MN glutamate drives A1-A8 segments", "[drosophila][motor][peristalsis]") {
    using namespace Drosophila;
    MotorPeristalsis m;
    m.Init(8);
    REQUIRE(m.size() == 8);

    float glu[8] = {0, 0, 1.0f, 0, 0, 0, 0, 0};                 // сокращается только A3
    for (int t = 0; t < 5000; t++) m.Step(glu, 0.1f);
    REQUIRE(m.contraction(2) == Approx(0.8f).margin(0.02f));
    REQUIRE(m.contraction(0) == Approx(0.0f).margin(1e-3));
    REQUIRE(m.contraction(7) == Approx(0.0f).margin(1e-3));
}
