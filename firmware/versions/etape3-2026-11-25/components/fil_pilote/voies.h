#pragma once
// Table des voies de la carte v4 (docs/16_Brief-firmware.md). Sans dependance ESPHome : testable sur PC.
// Image 16 bits : bits 0-7 = GPA0-GPA7, bits 8-15 = GPB0-GPB7. Bit a 1 = alternance passante.
#include <cstdint>

namespace filpilote {

constexpr uint8_t NB_ZONES = 8;
constexpr uint8_t NB_VOIES = 16;

struct Voies {
  uint8_t positive;
  uint8_t negative;
};

constexpr Voies VOIES[NB_ZONES] = {
    {7, 6}, {5, 4}, {3, 2}, {1, 0}, {8, 9}, {10, 11}, {12, 13}, {14, 15},
};

// Voie 0 = zone 1 positive, 1 = zone 1 negative, 2 = zone 2 positive, etc.
constexpr uint16_t masque_voie(uint8_t voie) {
  return voie >= NB_VOIES
             ? 0
             : static_cast<uint16_t>(1u << ((voie % 2) == 0 ? VOIES[voie / 2].positive : VOIES[voie / 2].negative));
}

}  // namespace filpilote
