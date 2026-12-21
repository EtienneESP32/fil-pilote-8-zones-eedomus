#pragma once
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/select/select.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "eedomus.h"
#include "ordres.h"

namespace esphome::fil_pilote {

class FilPilote;

// Liste zoneN_mode : l'index de l'option est le code de l'ordre.
class SelectZone : public select::Select {
 public:
  SelectZone(FilPilote *carte, uint8_t zone) : carte_(carte), zone_(zone) {}

 protected:
  void control(size_t index) override;
  FilPilote *carte_;
  uint8_t zone_;
};

// Pilote les 16 sorties du MCP23017 d'apres les consignes des 8 zones.
// Sert aussi la page de commande ("/") et son etat ("/etat"). La page ESPHome est sur "/?technique=1".
class FilPilote : public Component, public i2c::I2CDevice, public AsyncWebHandler {
 public:
  FilPilote(web_server_base::WebServerBase *base, const uint8_t *page, size_t taille_page)
      : base_(base), page_(page), taille_page_(taille_page) {}
  // Page technique : bandeau (retour, liens eedomus) au-dessus de la page ESPHome.
  void set_page_technique(const uint8_t *page, size_t taille) {
    this->page_tech_ = page;
    this->taille_tech_ = taille;
  }

  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::IO; }

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;

  void set_select(uint8_t zone, SelectZone *s) { this->selects_[zone] = s; }

  LienEedomus &eedomus() { return this->eedomus_; }

  // Refuse une zone ou un ordre inconnu. Met fin a un essai de sortie en cours.
  bool regler(uint8_t zone, uint8_t ordre);
  uint8_t ordre(uint8_t zone) const { return this->seq_.ordre(zone); }

  // Essai du cablage, une sortie a la fois : voie 0 a 15 ; toute autre valeur arrete l'essai.
  void essai_sortie(int voie);

  bool en_defaut() const { return this->defaut_; }
  uint16_t sorties() const { return this->image_; }
  int voie_active() const { return this->voie_; }
  uint32_t nb_corrections() const { return this->nb_corrections_; }
  uint32_t nb_ecritures() const { return this->nb_ecritures_; }

 protected:
  // Contenu enregistre en flash. Ne pas le changer sans changer aussi CLE_CONSIGNES.
  struct Consignes {
    uint8_t ordres[filpilote::NB_ZONES];
  };

  uint16_t image_voulue_() const;
  bool ecrire_();              // niveaux d'abord, activation des sorties ensuite
  bool registres_corrects_();  // relit le MCP et compare a ce qui est attendu
  void surveiller_();
  void appliquer_(uint16_t image);
  void signaler_(bool defaut);
  void relire_();
  bool enregistrer_();

  web_server_base::WebServerBase *base_;
  const uint8_t *page_;
  size_t taille_page_;
  const uint8_t *page_tech_{nullptr};
  size_t taille_tech_{0};
  SelectZone *selects_[filpilote::NB_ZONES]{};

  filpilote::Sequenceur seq_;
  LienEedomus eedomus_;
  ESPPreferenceObject pref_;
  Consignes enregistrees_{};
  bool enregistrement_valide_{false};
  bool a_enregistrer_{false};
  uint32_t debut_attente_{0};
  uint32_t nb_ecritures_{0};

  uint16_t image_{0};
  int voie_{-1};
  uint32_t debut_essai_{0};
  uint32_t derniere_surveillance_{0};
  uint32_t nb_corrections_{0};
  bool defaut_{false};
  bool initialise_{false};
};

}  // namespace esphome::fil_pilote
