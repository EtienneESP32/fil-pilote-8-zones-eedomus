#pragma once
#include "esphome/components/i2c/i2c.h"
#include "esphome/core/component.h"
#include "voies.h"

namespace esphome::fil_pilote {

// Pilote les 16 sorties du MCP23017. Etape 3 : essai d'une seule sortie a la fois.
class FilPilote : public Component, public i2c::I2CDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::IO; }

  // Etape 3 : voie 0 a 15 ; toute autre valeur eteint tout.
  void essai_sortie(int voie);

  bool en_defaut() const { return this->defaut_; }
  uint16_t sorties() const { return this->image_; }
  int voie_active() const { return this->voie_; }
  uint32_t nb_corrections() const { return this->nb_corrections_; }

 protected:
  bool ecrire_();             // niveaux d'abord, activation des sorties ensuite
  bool registres_corrects_();  // relit le MCP et compare a ce qui est attendu
  void surveiller_();
  void appliquer_(uint16_t image);
  void signaler_(bool defaut);

  uint16_t image_{0};
  int voie_{-1};
  uint32_t debut_essai_{0};
  uint32_t derniere_surveillance_{0};
  uint32_t nb_corrections_{0};
  bool defaut_{false};
  bool initialise_{false};
};

}  // namespace esphome::fil_pilote
