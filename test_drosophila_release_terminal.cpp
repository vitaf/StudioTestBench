// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Мост DN-VNC→МН (фаза #148, шаг 1): сенсорные нейроны получают release-терминаль
// (Cav2.1 бутон) — иначе не выбрасывают NT в коннектом. Проверяет состав blueprints.

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "neuron_library.h"
#include "data_model.h"

namespace {

void checkReleaseTerminal(const NeuronBlueprint& b, const char* name) {
    INFO(name);
    REQUIRE(b.axon.count > 0);                        // есть аксон
    REQUIRE(b.axon.terminal_modifier_count > 0);      // есть терминаль
    REQUIRE(b.axon.terminal_modifiers[0].type == ModifierType::MOD_CAV21);  // Cav2.1 (выброс)
    REQUIRE(b.nt_released == NT_ACETYLCHOLINE);       // холинергический
}

}  // namespace

TEST_CASE("sensory neurons have Cav2.1 release terminal", "[drosophila][release][bridge]") {
    checkReleaseTerminal(NeuronLibrary::Drosophila::olfactoryReceptorNeuron(), "ORN");
    checkReleaseTerminal(NeuronLibrary::Drosophila::mechanosensoryNeuron(), "mechano");
    checkReleaseTerminal(NeuronLibrary::Drosophila::gustatoryNeuron(), "gustatory");
}

TEST_CASE("motor neuron (aCC_MN) already has release terminal", "[drosophila][release][bridge]") {
    auto mn = NeuronLibrary::Drosophila::aCC_MN();
    REQUIRE(mn.axon.terminal_modifier_count > 0);
    REQUIRE(mn.axon.terminal_modifiers[0].type == ModifierType::MOD_CAV21);
    REQUIRE(mn.nt_released == NT_GLUTAMATE);  // NMJ глутаматергический
}
