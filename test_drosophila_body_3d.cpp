// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// 3D-тело личинки дрозофилы (фаза GUI #142): геометрия сегментов + перистальтическая
// деформация (headless, без GL). Проверяет чистую SegmentTransform + позу тела.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "drosophila_body_3d.h"
#include "drosophila_habitat_3d.h"
#include <glm/glm.hpp>
#include <cmath>

TEST_CASE("body segments positioned along the body axis (-Z)", "[drosophila][body3d]") {
    glm::vec3 pos, scale;
    for (int i = 0; i < 8; i++) {
        DrosophilaBody3D::SegmentTransform(i, 0.0f, 6.0f, 2.0f, 6.0f, pos, scale);
        REQUIRE(pos.x == Approx(0.0f).margin(1e-6));
        REQUIRE(pos.z == Approx(-(float)i * 6.0f).margin(1e-3));  // вдоль −Z
    }
}

TEST_CASE("contraction shortens and thickens a segment", "[drosophila][body3d]") {
    glm::vec3 rest_pos, rest_scale;
    glm::vec3 con_pos, con_scale;
    DrosophilaBody3D::SegmentTransform(0, 0.0f, 6.0f, 2.0f, 6.0f, rest_pos, rest_scale);
    DrosophilaBody3D::SegmentTransform(0, 1.0f, 6.0f, 2.0f, 6.0f, con_pos, con_scale);

    // Сокращение → короче (z) и толще (x/y).
    REQUIRE(con_scale.z < rest_scale.z);
    REQUIRE(con_scale.x > rest_scale.x);
    REQUIRE(con_scale.y > rest_scale.y);
}

TEST_CASE("SetContraction / pose state stored", "[drosophila][body3d]") {
    DrosophilaBody3D b;
    b.segment_count = 8;

    float c[8] = {0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f, 0.5f, 0.1f};
    b.SetContraction(c, 8);
    for (int i = 0; i < 8; i++) REQUIRE(b.contraction(i) == Approx(c[i]).margin(1e-6));

    b.SetPosition(10.0f, 20.0f, 30.0f);
    REQUIRE(b.GetPosition().x == Approx(10.0f).margin(1e-6));
    REQUIRE(b.GetPosition().y == Approx(20.0f).margin(1e-6));
    REQUIRE(b.GetPosition().z == Approx(30.0f).margin(1e-6));

    b.SetHeading(1.5f);
    REQUIRE(b.GetHeading() == Approx(1.5f).margin(1e-6));
}

TEST_CASE("habitat: light intensity falls off with distance", "[drosophila][habitat]") {
    DrosophilaHabitat3D h;
    h.light_pos = {0, 0, 0};
    h.light_intensity = 1.0f;

    float near = h.GetLightIntensity({0, 0, 0});        // у источника
    float far  = h.GetLightIntensity({100, 0, 0});      // далеко
    REQUIRE(near == Approx(1.0f).margin(1e-6));
    REQUIRE(far < near);
    REQUIRE(far > 0.0f);
}

TEST_CASE("habitat: food query within patch radius", "[drosophila][habitat]") {
    DrosophilaHabitat3D h;
    h.AddFood({10.0f, 0.0f, 0.0f}, 5.0f);

    float d;
    REQUIRE(h.QueryFood({11.0f, 0.0f, 0.0f}, d));            // в радиусе
    REQUIRE(d == Approx(1.0f).margin(1e-3));
    REQUIRE_FALSE(h.QueryFood({100.0f, 0.0f, 0.0f}, d));     // вне радиуса
}
