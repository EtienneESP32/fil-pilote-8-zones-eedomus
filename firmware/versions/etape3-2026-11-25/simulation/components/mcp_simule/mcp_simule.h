#pragma once
#include "esphome/components/i2c/i2c_bus.h"
#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include <cstdio>
#include <cstring>
#include <string>

namespace esphome::mcp_simule {

// MCP23017 virtuel a l'adresse 0x20 : registres, broches, pannes. Simulation uniquement.
class McpSimule : public i2c::I2CBus, public Component {
 public:
  McpSimule() { this->remise_a_zero(); }
  float get_setup_priority() const override { return setup_priority::BUS; }

  i2c::ErrorCode write_readv(uint8_t address, const uint8_t *w, size_t nw, uint8_t *r, size_t nr) override {
    if (this->panne_ || address != 0x20)
      return i2c::ERROR_NOT_ACKNOWLEDGED;
    size_t i = 0;
    if (nw > 0)
      this->ptr_ = w[i++];
    for (; i < nw; i++)
      this->reg_[this->ptr_++ % NB_REG] = w[i];
    for (size_t j = 0; j < nr; j++)
      r[j] = this->reg_[this->ptr_++ % NB_REG];
    if (nw > 1)
      this->tracer_();
    return i2c::ERROR_OK;
  }

  void panne(bool p) { this->panne_ = p; }

  // Etat a la mise sous tension : tout en entree, niveaux a 0.
  void remise_a_zero() {
    memset(this->reg_, 0, sizeof(this->reg_));
    this->reg_[0x00] = this->reg_[0x01] = 0xFF;
    this->tracer_();
  }

  // Niveau des 16 broches : une broche restee en entree ne commande rien.
  uint16_t niveaux() const {
    const uint16_t olat = this->reg_[0x14] | (this->reg_[0x15] << 8);
    const uint16_t iodir = this->reg_[0x00] | (this->reg_[0x01] << 8);
    return olat & ~iodir;
  }

  std::string broches() const {
    char t[40];
    snprintf(t, sizeof(t), "0x%04X (direction 0x%02X%02X)", this->niveaux(), this->reg_[1], this->reg_[0]);
    return t;
  }

 protected:
  static constexpr size_t NB_REG = 0x16;

  void tracer_() {
    const uint16_t n = this->niveaux();
    if (n != this->dernier_) {
      ESP_LOGW("mcp_simule", "BROCHES 0x%04X -> 0x%04X", this->dernier_, n);
      this->dernier_ = n;
    }
  }

  uint8_t reg_[NB_REG]{};
  uint8_t ptr_{0};
  uint16_t dernier_{0};
  bool panne_{false};
};

}  // namespace esphome::mcp_simule
