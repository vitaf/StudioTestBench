// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Поведение личинки (фаза 6.4): моторный выход → смещение/поворот/C-bend.
// Проверяет: симметричное сокращение → продвижение вперёд без поворота;
// асимметрия лево/право → поворот (C-bend) в нужную сторону.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "drosophila_behavior.h"
#include <cmath>

TEST_CASE("peristalsis: symmetric contraction → forward, no turn", "[drosophila][behavior][crawl]") {
    using namespace Drosophila;
    LarvaBehavior b;
    b.Init();

    float glu[8] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    for (int t = 0; t < 1000; t++) b.Step(glu, glu, 1.0f, 0.001f);   // 1 с

    REQUIRE(b.head_displacement() > 0.0f);                      // продвинулась вперёд
    REQUIRE(b.heading() == Approx(0.0f).margin(1e-3));          // симметрия → нет поворота
}

TEST_CASE("C-bend: asymmetric contraction → turn", "[drosophila][behavior][cbend]") {
    using namespace Drosophila;
    LarvaBehavior b;
    b.Init();

    float left_on[8]  = {1, 1, 1, 1, 1, 1, 1, 1};
    float right_off[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (int t = 0; t < 1000; t++) b.Step(left_on, right_off, 1.0f, 0.001f);

    REQUIRE(b.heading() > 0.0f);   // левая сторона сокращена → поворот (C-bend)
}

TEST_CASE("C-bend: opposite side → opposite turn", "[drosophila][behavior][cbend]") {
    using namespace Drosophila;
    LarvaBehavior left_bend, right_bend;
    left_bend.Init(); right_bend.Init();

    float on[8]  = {1, 1, 1, 1, 1, 1, 1, 1};
    float off[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (int t = 0; t < 1000; t++) left_bend.Step(on, off, 1.0f, 0.001f);
    for (int t = 0; t < 1000; t++) right_bend.Step(off, on, 1.0f, 0.001f);

    REQUIRE(left_bend.heading() > 0.0f);    // лево → поворот влево
    REQUIRE(right_bend.heading() < 0.0f);   // право → поворот вправо
}
