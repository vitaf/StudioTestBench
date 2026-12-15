// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
//
// Морфология блюпринтов дрозофилы: сборка в заданную позицию + 3-компартментная
// схема (пассивная сома + дендрит + аксон с Cav2.1-терминалью).

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "neuron_library.h"
#include "data_model.h"
#include "blueprint_assembly.h"
#include <cstdio>

TEST_CASE("assembleNeuronAt: position respected", "[drosophila][connectome]") {
    NetworkModel m; size_t before = m.segments.size();
    assembleNeuronAt(m, NeuronLibrary::Drosophila::localInterneuron(), Vec3{33.0f, 5.0f, -7.0f});
    REQUIRE(m.segments[before].position.x == Approx(33.0f));
    REQUIRE(m.segments[before].position.z == Approx(-7.0f));
}

TEST_CASE("interneuron/mn morphology: passive soma + dendrite + spiking axon", "[drosophila][morphology]") {
    using namespace NeuronLibrary::Drosophila;
    NeuronBlueprint bps[3] = { localInterneuron(), kenyonCell(), aCC_MN() };
    for (int n = 0; n < 3; n++) {
        NetworkModel m; size_t b = m.segments.size(); assembleNeuron(m, bps[n], 0.0f);
        bool soma=0, dend=0, axon=0, term=0, somaNa=0;
        for (size_t i=b;i<m.segments.size();i++){ auto& s=m.segments[i];
            if(s.type==SegmentType::SOMA){ soma=1; for(auto&md:s.modifiers) if(md.type==(uint8_t)ModifierType::MOD_PARA_NA) somaNa=1; }
            if(s.type==SegmentType::DENDRITE) dend=1;
            if(s.type==SegmentType::AXON){ axon=1; for(auto&md:s.modifiers) if(md.type==(uint8_t)ModifierType::MOD_CAV21) term=1; }
        }
        INFO(bps[n].name);
        REQUIRE(soma); REQUIRE(dend); REQUIRE(axon); REQUIRE(term); REQUIRE_FALSE(somaNa);
    }
}

TEST_CASE("photoreceptor: graded release terminal (Cav2.1, no para Na)", "[drosophila][morphology]") {
    NetworkModel m; size_t b = m.segments.size();
    assembleNeuron(m, NeuronLibrary::Drosophila::photoreceptor(), 0.0f);
    bool term=0, paraNa=0;
    for (size_t i=b;i<m.segments.size();i++){ auto& s=m.segments[i];
        for(auto&md:s.modifiers){ if(md.type==(uint8_t)ModifierType::MOD_CAV21) term=1; if(md.type==(uint8_t)ModifierType::MOD_PARA_NA) paraNa=1; }
    }
    REQUIRE(term);
    REQUIRE_FALSE(paraNa);
}
