// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// gen_connectome.cpp — генерация .bion полного коннектома личинки (import_larva + пул МН + мост).
// Использование: gen_connectome <matrix.csv> <annotations.csv> <skeleton_nt.csv> <out.bion>

#include "connectome_import.h"
#include "drosophila_motor_bridge.h"
#include "serialization.h"
#include <cstdio>

int main(int argc, char** argv) {
    if (argc < 5) { fprintf(stderr, "usage: %s matrix.csv annotations.csv skeleton_nt.csv out.bion\n", argv[0]); return 1; }
    NetworkModel model;
    uint32_t ns = ConnectomeImport::import_larva(model, argv[1], argv[2], argv[3],
                                                 "/home/vitaf/workarea/develop/MindCopy/analiz/winding2023/neuropeptide_map.tsv");
    if (ns == 0) { fprintf(stderr, "import failed\n"); return 2; }
    auto mn = DrosophilaMotorBridge::build_motor_pool(model, 8, true);
    uint32_t br = DrosophilaMotorBridge::bridge_dnvnc_to_mn(model, mn);
    if (!SaveNetwork(model, argv[4])) { fprintf(stderr, "save failed\n"); return 3; }
    printf("[GEN-CONNECTOME] neurons=%zu segments=%zu synapses=%zu MN=%zu bridge=%u -> %s\n",
           model.neurons.size(), model.segments.size(), model.synapses.size(), mn.size(), br, argv[4]);
    return 0;
}
