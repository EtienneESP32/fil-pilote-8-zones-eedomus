#!/bin/bash
# Demarre l'ESP32 simule (QEMU). Page web : http://127.0.0.1:8080/ (ce PC uniquement). Ctrl+C pour arreter.
# Option "neuf" : repart d'une flash vierge.
# QEMU plante au redemarrage logiciel (defaut du simulateur, verifie sur un programme temoin) :
# on le relance donc a chaque redemarrage, avec la meme flash. Cela equivaut a une coupure de courant.
B="$HOME/esphome/data/build/fil-pilote-simu/build"
F="$HOME/esphome/simu-flash.bin"
Q=$(find "$HOME/esphome/qemu-tools" -name qemu-system-xtensa -type f | head -1)
if [ "$1" = neuf ] || [ ! -f "$F" ]; then
  head -c 4194304 /dev/zero | tr '\0' '\377' > "$F"
  dd if="$B/firmware.factory.bin" of="$F" conv=notrunc status=none
fi
trap 'exit 0' INT TERM
while true; do
  "$Q" -nographic -no-reboot -machine esp32 -drive file="$F",if=mtd,format=raw \
    -nic user,model=open_eth,hostfwd=tcp:127.0.0.1:8080-:80 -serial mon:stdio || exit 1
  echo "=== redemarrage simule ==="
  sleep 1
done
