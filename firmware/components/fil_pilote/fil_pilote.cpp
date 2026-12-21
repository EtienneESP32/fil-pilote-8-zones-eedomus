#include "fil_pilote.h"
#include <cinttypes>
#include <cstring>
#include "esphome/components/network/util.h"
#include "esphome/core/defines.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::fil_pilote {

static const char *const TAG = "fil_pilote";

// Registres du MCP23017, IOCON.BANK = 0 (valeur a la mise sous tension).
static constexpr uint8_t REG_IODIRA = 0x00;
static constexpr uint8_t REG_OLATA = 0x14;

static constexpr uint32_t PERIODE_SURVEILLANCE_MS = 1000;
static constexpr uint32_t DUREE_MAX_ESSAI_MS = 5 * 60 * 1000;  // extinction automatique
static constexpr uint32_t DELAI_ENREGISTREMENT_MS = 10 * 1000;  // groupe les changements rapproches
static constexpr uint32_t MARGE_IMPULSION_MS = 5 * 1000;        // pas d'envoi eedomus juste avant
static constexpr uint32_t CLE_CONSIGNES = 0x46503031;           // "FP01"

void SelectZone::control(size_t index) {
  // Une option est deja validee par ESPHome ; le 255 evite toute troncature d'un index inattendu.
  this->carte_->regler(this->zone_, index < filpilote::NB_ORDRES ? static_cast<uint8_t>(index) : 255);
}

void FilPilote::setup() {
  // Avant toute ecriture vers le MCP : il recoit directement les niveaux de la derniere consigne.
  this->relire_();
  this->image_ = this->image_voulue_();
  // Un echec ici n'est pas definitif : la surveillance reessaie chaque seconde.
  this->initialise_ = this->ecrire_();
  this->signaler_(!this->initialise_);

  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    if (this->selects_[z] != nullptr)
      this->selects_[z]->publish_state(static_cast<size_t>(this->seq_.ordre(z)));
  // Enregistre avant web_server (priorite plus basse) : "/" arrive ici en premier.
  this->base_->add_handler(this);
  this->eedomus_.demarrer();
}

void FilPilote::relire_() {
  this->pref_ = global_preferences->make_preference<Consignes>(CLE_CONSIGNES, true);
  Consignes c;
  if (!this->pref_.load(&c)) {
    ESP_LOGI(TAG, "Aucune consigne enregistree : Confort partout");
    return;
  }
  this->enregistrees_ = c;
  this->enregistrement_valide_ = true;
  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    if (!this->seq_.regler(z, c.ordres[z]))
      ESP_LOGW(TAG, "Zone %u : consigne enregistree illisible, Confort", z + 1);
}

bool FilPilote::enregistrer_() {
  Consignes c;
  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    c.ordres[z] = this->seq_.ordre(z);
  if (this->enregistrement_valide_ && memcmp(&c, &this->enregistrees_, sizeof(c)) == 0)
    return true;  // revenu a la valeur deja en flash
  if (!this->pref_.save(&c) || !global_preferences->sync()) {
    ESP_LOGE(TAG, "Enregistrement des consignes impossible");
    return false;
  }
  this->enregistrees_ = c;
  this->enregistrement_valide_ = true;
  this->nb_ecritures_++;
  ESP_LOGI(TAG, "Consignes enregistrees");
  return true;
}

void FilPilote::on_shutdown() {
  // Fin de l'impulsion en cours : le MCP garde ses sorties pendant le redemarrage.
  if (this->seq_.impulsions() != 0) {
    for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
      if (this->seq_.impulsions() & (1u << z))
        this->seq_.couper_impulsion(z);
    this->appliquer_(this->image_voulue_());
  }
  if (this->a_enregistrer_)
    this->enregistrer_();
}

bool FilPilote::regler(uint8_t zone, uint8_t ordre) {
  const uint8_t avant = this->seq_.ordre(zone);
  if (!this->seq_.regler(zone, ordre)) {
    ESP_LOGW(TAG, "Commande refusee : zone %u, ordre %u", zone + 1, ordre);
    return false;
  }
  if (this->voie_ >= 0) {
    ESP_LOGW(TAG, "Ordre recu : fin de l'essai de sortie");
    this->voie_ = -1;
  }
  if (avant != ordre) {
    ESP_LOGI(TAG, "Zone %u : %s", zone + 1, filpilote::NOMS[ordre]);
    this->eedomus_.demander(zone);
    if (!this->a_enregistrer_) {
      this->a_enregistrer_ = true;
      this->debut_attente_ = millis();
    }
  }
  if (this->selects_[zone] != nullptr)
    this->selects_[zone]->publish_state(static_cast<size_t>(ordre));
  return true;
}

uint16_t FilPilote::image_voulue_() const {
  return this->voie_ >= 0 ? filpilote::masque_voie(this->voie_) : this->seq_.image();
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
  ESP_LOGI(TAG, "Essai voie %d", voie);
}

void FilPilote::loop() {
  const uint32_t maintenant = millis();
  if (this->voie_ >= 0 && maintenant - this->debut_essai_ >= DUREE_MAX_ESSAI_MS) {
    ESP_LOGW(TAG, "Fin automatique de l'essai");
    this->essai_sortie(-1);
  }
  this->seq_.avancer(millis_64());
  const uint16_t voulue = this->image_voulue_();
  if (voulue != this->image_)
    this->appliquer_(voulue);
  if (maintenant - this->derniere_surveillance_ >= PERIODE_SURVEILLANCE_MS) {
    this->derniere_surveillance_ = maintenant;
    this->surveiller_();
  }
  // Jamais pendant une impulsion : l'ecriture en flash pourrait en fausser la duree.
  if (this->a_enregistrer_ && maintenant - this->debut_attente_ >= DELAI_ENREGISTREMENT_MS &&
      this->seq_.impulsions() == 0) {
    this->a_enregistrer_ = !this->enregistrer_();
    this->debut_attente_ = maintenant;
  }
  uint8_t ordres[filpilote::NB_ZONES];
  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    ordres[z] = this->seq_.ordre(z);
  this->eedomus_.loop(maintenant, ordres,
                      this->seq_.calme(millis_64(), MARGE_IMPULSION_MS) && network::is_connected());
}

bool FilPilote::canHandle(AsyncWebServerRequest *request) const {
  if (request->method() != HTTP_GET)
    return false;
  char tampon[AsyncWebServerRequest::URL_BUF_SIZE];
  const StringRef url = request->url_to(tampon);
  if (url == "/etat")
    return true;
  if (url != "/")
    return false;
  // "/" : page de commande. "/?technique=1" : notre bandeau, qui affiche en dessous
  // "/?technique=esphome", laisse a la page d'origine d'ESPHome.
  auto *p = request->getParam("technique");
  return p == nullptr || (this->page_tech_ != nullptr && p->value() != "esphome");
}

// Execute dans la tache du serveur web : lecture seule, aucune commande ici.
void FilPilote::handleRequest(AsyncWebServerRequest *request) {
  char tampon[AsyncWebServerRequest::URL_BUF_SIZE];
  if (request->url_to(tampon) == "/") {
    const bool tech = request->hasParam("technique");
    auto *r = request->beginResponse(200, "text/html; charset=utf-8", tech ? this->page_tech_ : this->page_,
                                     tech ? this->taille_tech_ : this->taille_page_);
    r->addHeader("Content-Encoding", "gzip");
    r->addHeader("Cache-Control", "no-cache");
    request->send(r);
    return;
  }
  char eedomus[40];
  this->eedomus_.etat(eedomus, sizeof(eedomus));
  char json[288];
  int n = snprintf(json, sizeof(json), "{\"zones\":[");
  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    n += snprintf(json + n, sizeof(json) - n, z == 0 ? "%u" : ",%u", this->seq_.ordre(z));
  snprintf(json + n, sizeof(json) - n,
           "],\"impulsions\":%u,\"defaut\":%s,\"essai\":%d,\"duree\":%" PRIu32 ",\"version\":\"%s\",\"eedomus\":\"%s\"}",
           this->seq_.impulsions(), this->defaut_ ? "true" : "false", this->voie_,
           static_cast<uint32_t>(millis_64() / 1000), ESPHOME_PROJECT_VERSION, eedomus);
  auto *r = request->beginResponse(200, "application/json", std::string(json));
  r->addHeader("Cache-Control", "no-store");
  request->send(r);
}

void FilPilote::dump_config() {
  ESP_LOGCONFIG(TAG, "Fil pilote : 8 zones, 16 sorties sur MCP23017");
  LOG_I2C_DEVICE(this);
}

}  // namespace esphome::fil_pilote
