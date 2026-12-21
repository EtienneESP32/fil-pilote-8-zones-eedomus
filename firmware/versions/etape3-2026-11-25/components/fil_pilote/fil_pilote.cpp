#include "fil_pilote.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::fil_pilote {

static const char *const TAG = "fil_pilote";

// Registres du MCP23017, IOCON.BANK = 0 (valeur a la mise sous tension).
static constexpr uint8_t REG_IODIRA = 0x00;
static constexpr uint8_t REG_OLATA = 0x14;

static constexpr uint32_t PERIODE_SURVEILLANCE_MS = 1000;
static constexpr uint32_t DUREE_MAX_ESSAI_MS = 5 * 60 * 1000;  // extinction automatique

void FilPilote::setup() {
  // Un echec ici n'est pas definitif : la surveillance reessaie chaque seconde.
  this->initialise_ = this->ecrire_();
  this->signaler_(!this->initialise_);
}

bool FilPilote::ecrire_() {
  const uint8_t niveaux[2] = {static_cast<uint8_t>(this->image_ & 0xFF), static_cast<uint8_t>(this->image_ >> 8)};
  const uint8_t directions[2] = {0x00, 0x00};  // 16 sorties
  // L'ordre compte : les niveaux sont bons avant que les broches deviennent des sorties.
  return this->write_register(REG_OLATA, niveaux, 2) == i2c::ERROR_OK &&
         this->write_register(REG_IODIRA, directions, 2) == i2c::ERROR_OK;
}

bool FilPilote::registres_corrects_() {
  uint8_t niveaux[2], directions[2];
  if (this->read_register(REG_OLATA, niveaux, 2) != i2c::ERROR_OK ||
      this->read_register(REG_IODIRA, directions, 2) != i2c::ERROR_OK)
    return false;
  return (niveaux[0] | (niveaux[1] << 8)) == this->image_ && directions[0] == 0 && directions[1] == 0;
}

void FilPilote::surveiller_() {
  if (this->initialise_ && this->registres_corrects_()) {
    this->signaler_(false);
    return;
  }
  const bool ok = this->ecrire_() && this->registres_corrects_();
  if (ok) {
    this->nb_corrections_++;
    ESP_LOGW(TAG, "MCP23017 remis dans le bon etat (0x%04X)", this->image_);
  }
  this->initialise_ = ok;
  this->signaler_(!ok);
}

void FilPilote::signaler_(bool defaut) {
  if (defaut == this->defaut_)
    return;
  this->defaut_ = defaut;
  if (defaut) {
    ESP_LOGE(TAG, "MCP23017 injoignable");
    this->status_set_error();
  } else {
    ESP_LOGI(TAG, "MCP23017 de nouveau correct");
    this->status_clear_error();
  }
}

void FilPilote::appliquer_(uint16_t image) {
  this->image_ = image;
  if (!this->ecrire_()) {
    this->initialise_ = false;  // la surveillance reprendra la main
    this->signaler_(true);
  }
}

void FilPilote::essai_sortie(int voie) {
  if (voie < 0 || voie >= filpilote::NB_VOIES)
    voie = -1;
  this->voie_ = voie;
  this->debut_essai_ = millis();
  this->appliquer_(voie < 0 ? 0 : filpilote::masque_voie(voie));
  ESP_LOGI(TAG, "Essai voie %d, sorties 0x%04X", voie, this->image_);
}

void FilPilote::loop() {
  const uint32_t maintenant = millis();
  if (this->voie_ >= 0 && maintenant - this->debut_essai_ >= DUREE_MAX_ESSAI_MS) {
    ESP_LOGW(TAG, "Fin automatique de l'essai");
    this->essai_sortie(-1);
  }
  if (maintenant - this->derniere_surveillance_ >= PERIODE_SURVEILLANCE_MS) {
    this->derniere_surveillance_ = maintenant;
    this->surveiller_();
  }
}

void FilPilote::dump_config() {
  ESP_LOGCONFIG(TAG, "Fil pilote : 8 zones, 16 sorties sur MCP23017");
  LOG_I2C_DEVICE(this);
}

}  // namespace esphome::fil_pilote
