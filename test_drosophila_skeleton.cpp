// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include <string>
#include "neuron_library.h"
#include "drosophila_types.h"
#include "drosophila_config.h"

static_assert(static_cast<int>(DrosophilaStage::IMAGO) == 1, "DrosophilaStage::IMAGO must be 1");

TEST_CASE("Drosophila blueprints registered", "[drosophila]") {
    auto imago = NeuronLibrary::blueprints_by_category("Drosophila imago");
    auto larva = NeuronLibrary::blueprints_by_category("Drosophila larva");
    REQUIRE_FALSE(imago.empty());
    REQUIRE_FALSE(larva.empty());

    auto has_named = [](const std::vector<const NeuronBlueprint*>& v, const char* substr) {
        for (const NeuronBlueprint* bp : v)
            if (std::string(bp->name).find(substr) != std::string::npos) return true;
        return false;
    };
    REQUIRE(has_named(imago, "Kenyon"));
    REQUIRE(has_named(larva, "aCC"));
}
