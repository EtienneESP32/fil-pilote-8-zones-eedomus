#include "eedomus.h"
#include <cinttypes>
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "http_simple.h"

namespace esphome::fil_pilote {

// Ne jamais journaliser l'adresse appelee : elle contient le secret.
static const char *const TAG = "eedomus";

static constexpr uint32_t DELAI_REPONSE_MS = 2000;
static constexpr uint32_t DELAI_DEMARRAGE_MS = 30 * 1000;   // laisse le reseau se stabiliser
static constexpr uint32_t DELAI_REGROUPEMENT_MS = 1000;     // plusieurs clics rapides = un envoi
static constexpr uint32_t ECART_ENVOIS_MS = 500;
static constexpr uint32_t RAPPEL_MS = 30 * 60 * 1000;
static constexpr uint32_t ATTENTE_MIN_MS = 15 * 1000;
static constexpr uint32_t ATTENTE_MAX_RESEAU_MS = 60 * 1000;
static constexpr uint32_t ATTENTE_MAX_REFUS_MS = 5 * 60 * 1000;

static bool atteint(uint32_t maintenant, uint32_t date) { return static_cast<int32_t>(maintenant - date) >= 0; }

static uint32_t attente(uint8_t echecs, uint32_t maximum) {
  const uint32_t a = ATTENTE_MIN_MS << (echecs > 5 ? 5 : echecs - 1);
  return a > maximum ? maximum : a;
}

bool LienEedomus::actif() const {
  if (this->ip_ == nullptr)
    return false;
  for (const auto &z : this->zones_)
    if (z.periph != 0)
      return true;
  return false;
}

void LienEedomus::demarrer() {
  if (!this->actif())
    return;
  if (xTaskCreate(LienEedomus::tache_, "eedomus", 4096, this, 1, &this->poignee_) != pdPASS) {
    this->poignee_ = nullptr;
    ESP_LOGE(TAG, "Tache d'envoi impossible a creer");
    return;
  }
  const uint32_t maintenant = millis();
  this->pas_avant_ = maintenant + DELAI_DEMARRAGE_MS;
  this->dernier_rappel_ = maintenant;
  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    this->demander(z);
}

void LienEedomus::demander(uint8_t zone) {
  Zone &z = this->zones_[zone];
  if (z.periph == 0 || this->poignee_ == nullptr)
    return;
  z.a_envoyer = true;
  z.echecs = 0;
  z.pas_avant = millis() + DELAI_REGROUPEMENT_MS;
  this->en_attente_ = true;
}

void LienEedomus::tache_(void *moi) {
  auto *l = static_cast<LienEedomus *>(moi);
  char chemin[320], corps[256];
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    // update_only=1 : met a jour l'affichage eedomus sans renvoyer d'ordre a l'ESP32.
    snprintf(chemin, sizeof(chemin),
             "/api/set?action=periph.value&periph_id=%" PRIu32 "&value=%u&update_only=1&api_user=%s&api_secret=%s",
             l->zones_[l->zone_].periph, l->valeur_, l->utilisateur_, l->secret_);
    const int code = filpilote::http_get(l->ip_, l->port_, chemin, corps, sizeof(corps), DELAI_REPONSE_MS);
    // Une erreur applicative peut arriver avec un autre code HTTP que 200 : le corps fait foi.
    const int lu = filpilote::lire_reponse_eedomus(corps);
    l->resultat_ = code < 0 ? -1 : (lu == 0 && code != 200 ? 100 : lu);
    l->etape_.store(FINI, std::memory_order_release);
  }
}

void LienEedomus::terminer_(uint32_t maintenant) {
  Zone &z = this->zones_[this->zone_];
  this->pas_avant_ = maintenant + ECART_ENVOIS_MS;
  if (this->resultat_ < 0) {
    this->nb_echecs_++;
    z.a_envoyer = true;
    if (this->echecs_reseau_ < 255)
      this->echecs_reseau_++;
    this->pas_avant_ = maintenant + attente(this->echecs_reseau_, ATTENTE_MAX_RESEAU_MS);
    if (!this->injoignable_)
      ESP_LOGW(TAG, "Box injoignable");
    this->injoignable_ = true;
    return;
  }
  if (this->injoignable_)
    ESP_LOGI(TAG, "Box de nouveau joignable");
  this->injoignable_ = false;
  this->echecs_reseau_ = 0;
  if (this->resultat_ == 0) {
    this->nb_envois_++;
    z.echecs = 0;
    z.refus = 0;
    return;
  }
  // Refus de la box (identifiants, numero de peripherique, valeur) : les autres zones continuent.
  this->nb_echecs_++;
  if (z.refus != this->resultat_)
    ESP_LOGW(TAG, "Zone %u refusee par la box, code %d", this->zone_ + 1, this->resultat_);
  z.refus = static_cast<uint8_t>(this->resultat_);
  z.a_envoyer = true;
  if (z.echecs < 255)
    z.echecs++;
  z.pas_avant = maintenant + attente(z.echecs, ATTENTE_MAX_REFUS_MS);
}

void LienEedomus::loop(uint32_t maintenant, const uint8_t *ordres, bool permis) {
  if (this->poignee_ == nullptr)
    return;
  const uint8_t etape = this->etape_.load(std::memory_order_acquire);
  if (etape == EN_COURS)
    return;
  if (etape == FINI) {
    this->terminer_(maintenant);
    this->etape_ = LIBRE;
  }
  if (maintenant - this->dernier_rappel_ >= RAPPEL_MS) {
    this->dernier_rappel_ = maintenant;
    for (auto &z : this->zones_)
      z.a_envoyer = z.a_envoyer || z.periph != 0;
  }
  bool reste = false;
  for (const auto &z : this->zones_)
    reste = reste || z.a_envoyer;
  this->en_attente_ = reste;
  if (!reste || !permis || !atteint(maintenant, this->pas_avant_))
    return;
  for (uint8_t i = 0; i < filpilote::NB_ZONES; i++) {
    const uint8_t n = (this->suivante_ + i) % filpilote::NB_ZONES;
    Zone &z = this->zones_[n];
    if (!z.a_envoyer || !atteint(maintenant, z.pas_avant))
      continue;
    this->suivante_ = (n + 1) % filpilote::NB_ZONES;
    this->zone_ = n;
    this->valeur_ = ordres[n];
    z.a_envoyer = false;  // remis a vrai si l'envoi echoue, ou si l'ordre change entre-temps
    this->etape_.store(EN_COURS, std::memory_order_release);
    xTaskNotifyGive(this->poignee_);
    return;
  }
}

void LienEedomus::etat(char *texte, size_t taille) const {
  if (!this->actif()) {
    snprintf(texte, taille, "non configure");
    return;
  }
  if (this->injoignable_) {
    snprintf(texte, taille, "box injoignable");
    return;
  }
  for (uint8_t z = 0; z < filpilote::NB_ZONES; z++)
    if (this->zones_[z].refus != 0) {
      snprintf(texte, taille, "zone %u refusee (code %u)", z + 1, static_cast<unsigned>(this->zones_[z].refus));
      return;
    }
  snprintf(texte, taille, this->en_attente_ ? "envoi en attente" : "a jour");
}

}  // namespace esphome::fil_pilote
