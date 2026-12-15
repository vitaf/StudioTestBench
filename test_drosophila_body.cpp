// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Фаза 4: тело + мышцы (перистальтика A1–A8) + сенсоры личинки дрозофилы.
// Проверяет: перистальтическая волна сокращения + отклик сенсорных органов.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "drosophila_muscle.h"
#include "drosophila_sensors.h"
#include <cmath>

TEST_CASE("peristalsis: contraction wave travels along A1-A8", "[drosophila][body][peristalsis]") {
    Drosophila::Peristalsis p;
    p.Init(Drosophila::LARVA_N_SEGMENTS);
    REQUIRE(p.size() == 8);

    // При phase=0: максимально сокращён сегмент с cos(0)=1 (индекс 0).
    p.Step(0.0f, 1.0f);
    REQUIRE(p.segments()[0].contraction == Approx(1.0f).epsilon(1e-3));
    REQUIRE(p.segments()[4].contraction == Approx(0.0f).margin(1e-3));  // cos(4·λ)=cos(π)=-1 → 0

    // При phase=π: волна сдвинута на пол-периода — сегмент 4 сокращён.
    p.Step((float)M_PI, 1.0f);
    REQUIRE(p.segments()[4].contraction == Approx(1.0f).epsilon(1e-3));
    REQUIRE(p.segments()[0].contraction == Approx(0.0f).margin(1e-3));
}

TEST_CASE("peristalsis: head advances when crawling", "[drosophila][body][crawl]") {
    Drosophila::Peristalsis p;
    p.Init(8);
    p.Step(0.0f, 5.0f);       // скорость 5 мкм/с
    p.advance(2.0f);          // 2 с
    REQUIRE(p.head_displacement() == Approx(10.0f).epsilon(1e-3));
}

TEST_CASE("sensors: olfactory/mechano/gustatory response", "[drosophila][sensors]") {
    Drosophila::LarvaSensors s;
    s.Init();
    REQUIRE(s.count() == 11);  // 3 + 8 хордотональных

    // Обоняние: 1 орган → отклик = intensity.
    REQUIRE(s.response(Drosophila::LarvaSensorType::Olfactory, 0.5f) == Approx(0.5f));
    // Механо: 8 хордотональных → отклик = 8×intensity.
    REQUIRE(s.response(Drosophila::LarvaSensorType::Mechano, 0.25f) == Approx(2.0f));
    // Вкус: 1 орган.
    REQUIRE(s.response(Drosophila::LarvaSensorType::Gustatory, 1.0f) == Approx(1.0f));
}
