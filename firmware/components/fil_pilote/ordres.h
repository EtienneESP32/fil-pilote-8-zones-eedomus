#pragma once
// Les six ordres et leur deroulement dans le temps. Sans dependance ESPHome : testable sur PC.
#include "voies.h"

namespace filpilote {

// Codes utilises partout : liste ESPHome, page web, flash, eedomus.
enum Ordre : uint8_t { CONFORT = 0, ARRET, HORS_GEL, ECO, CONFORT_MOINS_1, CONFORT_MOINS_2, NB_ORDRES };

constexpr const char *NOMS[NB_ORDRES] = {"confort", "arret", "hors_gel", "eco", "confort_moins_1", "confort_moins_2"};

constexpr uint32_t PERIODE_MS = 5 * 60 * 1000;
constexpr uint32_t DECALAGE_DEPART_MS = 15 * 1000;  // pas d'impulsion juste apres un demarrage
constexpr uint32_t DECALAGE_ZONE_MS = 37 * 1000;    // une zone a la fois : 15 + 7 x 37 + 7 < 300 s

constexpr uint32_t duree_impulsion(uint8_t ordre) {
  return ordre == CONFORT_MOINS_1 ? 3000 : ordre == CONFORT_MOINS_2 ? 7000 : 0;
}

class Sequenceur {
 public:
  // Rend faux si la commande est refusee (zone ou ordre inconnu) : rien ne change alors.
  bool regler(uint8_t zone, uint8_t ordre) {
    if (zone >= NB_ZONES || ordre >= NB_ORDRES)
      return false;
    if (this->ordres_[zone] != ordre) {
      this->ordres_[zone] = ordre;
      this->impulsion_[zone] = false;  // un autre ordre met fin a l'impulsion en cours
    }
    return true;
  }

  uint8_t ordre(uint8_t zone) const { return zone < NB_ZONES ? this->ordres_[zone] : static_cast<uint8_t>(CONFORT); }

  // A appeler en continu, avec un temps qui ne revient jamais a zero.
  void avancer(uint64_t ms) {
    for (uint8_t z = 0; z < NB_ZONES; z++) {
      const uint64_t cycle = (ms + PERIODE_MS - DECALAGE_DEPART_MS - z * DECALAGE_ZONE_MS) / PERIODE_MS;
      if (cycle != this->cycle_[z]) {
        this->cycle_[z] = cycle;
        const uint32_t duree = duree_impulsion(this->ordres_[z]);
        if (duree != 0) {
          this->impulsion_[z] = true;
          this->fin_[z] = ms + duree;
        }
      }
      if (this->impulsion_[z] && ms >= this->fin_[z])
        this->impulsion_[z] = false;
    }
  }

  uint16_t image() const {
    uint16_t image = 0;
    for (uint8_t z = 0; z < NB_ZONES; z++) {
      const uint8_t o = this->ordres_[z];
      const uint8_t voie = z * 2;
      if (o == ARRET || o == ECO || this->impulsion_[z])
        image |= masque_voie(voie);
      if (o == HORS_GEL || o == ECO || this->impulsion_[z])
        image |= masque_voie(voie + 1);
    }
    return image;
  }

  // Vrai si aucune impulsion n'est en cours ni prevue dans les "marge" ms qui viennent.
  bool calme(uint64_t ms, uint32_t marge) const {
    for (uint8_t z = 0; z < NB_ZONES; z++) {
      if (this->impulsion_[z])
        return false;
      const uint64_t passe = (ms + PERIODE_MS - DECALAGE_DEPART_MS - z * DECALAGE_ZONE_MS) % PERIODE_MS;
      if (duree_impulsion(this->ordres_[z]) != 0 && PERIODE_MS - passe <= marge)
        return false;
    }
    return true;
  }

  void couper_impulsion(uint8_t zone) { this->impulsion_[zone] = false; }

  // Bit z = impulsion en cours sur la zone z.
  uint8_t impulsions() const {
    uint8_t m = 0;
    for (uint8_t z = 0; z < NB_ZONES; z++)
      m |= this->impulsion_[z] ? (1u << z) : 0;
    return m;
  }

 protected:
  uint8_t ordres_[NB_ZONES]{};
  bool impulsion_[NB_ZONES]{};
  uint64_t fin_[NB_ZONES]{};
  uint64_t cycle_[NB_ZONES]{};
};

}  // namespace filpilote
