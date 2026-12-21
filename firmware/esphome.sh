#!/bin/bash
# Lance ESPHome dans Ubuntu (WSL). Les fichiers de travail restent dans Ubuntu, hors du depot.
# Ne contient aucun secret : les valeurs privees sont dans secrets.yaml.
export ESPHOME_DATA_DIR="$HOME/esphome/data"
export ESPHOME_ESP_IDF_PREFIX="$HOME/esphome/idf"
export PLATFORMIO_CORE_DIR="$HOME/esphome/platformio"
cd "$(dirname "$(readlink -f "$0")")" || exit 1
exec "$HOME/esphome/venv/bin/esphome" "$@"
