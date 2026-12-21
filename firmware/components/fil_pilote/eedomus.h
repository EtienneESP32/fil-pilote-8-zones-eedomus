#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "voies.h"

namespace esphome::fil_pilote {

// Envoie l'ordre de chaque zone a la box eedomus (API locale, periph.value).
// Une seule case par zone : on envoie toujours l'ordre du moment, jamais une file d'anciens ordres.
// L'attente du reseau se fait dans une tache a part : la boucle principale n'est jamais bloquee.
class LienEedomus {
 public:
  void configurer(const char *ip, uint16_t port, const char *utilisateur, const char *secret) {
    this->ip_ = ip;
    this->port_ = port;
    this->utilisateur_ = utilisateur;
    this->secret_ = secret;
  }
  void set_periph(uint8_t zone, uint32_t id) { this->zones_[zone].periph = id; }

  bool actif() const;
  void demarrer();
  void demander(uint8_t zone);

  // "ordres" : ordre actuel des 8 zones. "permis" : faux pres d'une impulsion ou sans reseau.
  void loop(uint32_t maintenant, const uint8_t *ordres, bool permis);

  uint32_t nb_envois() const { return this->nb_envois_; }
  uint32_t nb_echecs() const { return this->nb_echecs_; }
  // Texte court sans donnee privee : pour la page, /etat et le journal.
  void etat(char *texte, size_t taille) const;

 protected:
  struct Zone {
    uint32_t periph{0};          // 0 = zone non reliee a eedomus
    bool a_envoyer{false};
    uint32_t pas_avant{0};       // date du prochain essai
    uint8_t echecs{0};
    std::atomic<uint8_t> refus{0};  // dernier code d'erreur rendu par la box, 0 = aucun
  };
  enum : uint8_t { LIBRE, EN_COURS, FINI };

  static void tache_(void *moi);
  void terminer_(uint32_t maintenant);

  const char *ip_{nullptr};
  const char *utilisateur_{nullptr};
  const char *secret_{nullptr};
  uint16_t port_{80};
  Zone zones_[filpilote::NB_ZONES];

  TaskHandle_t poignee_{nullptr};
  std::atomic<uint8_t> etape_{LIBRE};
  uint8_t zone_{0};      // envoi en cours
  uint8_t valeur_{0};
  int resultat_{0};      // 0 accepte, 1 a 100 refus, -1 injoignable
  uint8_t suivante_{0};  // tour de role
  uint32_t pas_avant_{0};
  uint32_t dernier_rappel_{0};
  uint8_t echecs_reseau_{0};
  std::atomic<bool> injoignable_{false};
  std::atomic<bool> en_attente_{false};
  uint32_t nb_envois_{0};
  uint32_t nb_echecs_{0};
};

}  // namespace esphome::fil_pilote
