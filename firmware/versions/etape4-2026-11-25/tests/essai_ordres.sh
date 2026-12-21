#!/bin/bash
# Essais de l'etape 4 sur l'ESP32 simule, parti d'une flash vierge (simulation/simuler.sh neuf).
U=http://127.0.0.1:8080
ECHECS=0
etat() { curl -s -m 5 "$U/$1" | sed -E 's/.*"state":"([^"]*)".*/\1/'; }
post() { curl -s -m 5 -o /dev/null -w '%{http_code}' -X POST -d '' "$U/$1"; }
broches() { etat text_sensor/simu_broches | cut -d' ' -f1; }
zones() { curl -s -m 5 $U/etat | sed -E 's/.*"zones":\[([^]]*)\].*/\1/'; }
champ() { curl -s -m 5 $U/etat | sed -E "s/.*\"$1\":([^,}]*).*/\1/"; }
verif() { # nom, obtenu, attendu
  if [ "$2" = "$3" ]; then echo "OK     $1 : $2"; else echo "ECHEC  $1 : obtenu '$2', attendu '$3'"; ECHECS=$((ECHECS + 1)); fi
}
revenir() { # attend le retour de la page apres un redemarrage
  for i in $(seq 1 60); do sleep 1; d=$(champ duree); [ -n "$d" ] && [ "$d" -lt 12 ] 2>/dev/null && break; done; sleep 2
}
NOMS=(confort arret hors_gel eco confort_moins_1 confort_moins_2)
ETATS=("0 0" "1 0" "0 1" "1 1" "0 0" "0 0")
BRIEF=(7 6 5 4 3 2 1 0 8 9 10 11 12 13 14 15)

verif "flash vierge : Confort partout" "$(zones)" 0,0,0,0,0,0,0,0
verif "flash vierge : tout eteint" "$(broches)" 0x0000

echo "--- 8 zones x 4 ordres fixes"
for z in 1 2 3 4 5 6 7 8; do
  for o in 1 2 3 0; do
    c=$(post "select/zone${z}_mode/set?option=${NOMS[o]}"); sleep 2
    read -r p n <<< "${ETATS[o]}"
    verif "zone$z ${NOMS[o]} (code $c)" "$(broches) $(etat select/zone${z}_mode)" \
      "$(printf '0x%04X' $(((p << BRIEF[(z - 1) * 2]) | (n << BRIEF[(z - 1) * 2 + 1])))) ${NOMS[o]}"
  done
done

echo "--- commandes refusees"
post "select/zone2_mode/set?option=eco" >/dev/null; sleep 2
for u in "zone2_mode/set?option=boost" "zone2_mode/set?option=6" "zone2_mode/set" "zone2_mode/set?option=" "zone2_mode/set?option=ECO%20"; do
  c=$(post "select/$u"); sleep 2
  verif "$u (code $c)" "$(zones) $(broches)" "0,3,0,0,0,0,0,0 0x0030"
done
verif "zone9 : code" "$(post 'select/zone9_mode/set?option=eco')" 404
curl -s -m 5 -o /dev/null "$U/select/zone2_mode/set?option=confort"; sleep 2
verif "GET ne commande pas" "$(zones)" 0,3,0,0,0,0,0,0
post etat >/dev/null; sleep 1
verif "POST sur /etat : rien ne change" "$(zones)" 0,3,0,0,0,0,0,0
verif "autre site web (Origin etranger) : code" \
  "$(curl -s -m 5 -o /dev/null -w '%{http_code}' -X POST -d '' -H 'Origin: http://exemple.invalid' "$U/select/zone2_mode/set?option=confort")" 403

echo "--- pages"
verif "page de commande" "$(curl -s -m 5 --compressed $U/ | grep -c 'Fil pilote 8 zones')" 2
verif "page technique" "$(curl -s -m 5 --compressed "$U/?technique=1" | grep -c 'Fil pilote 8 zones')" 0

echo "--- essai de sortie et ordres"
post "select/essai_sortie/set?option=zone8_negative" >/dev/null; sleep 2
verif "essai : une seule sortie" "$(broches) $(champ essai)" "0x8000 15"
post "select/zone1_mode/set?option=arret" >/dev/null; sleep 2.5
verif "un ordre arrete l'essai" "$(broches) $(champ essai) $(etat select/essai_sortie)" "0x00B0 -1 aucune"

echo "--- ecriture en flash"
sleep 15; e1=$(etat sensor/ecritures_flash)
for i in 1 2 3 4 5; do post "select/zone3_mode/set?option=eco" >/dev/null; post "select/zone3_mode/set?option=hors_gel" >/dev/null; done
sleep 20; e2=$(etat sensor/ecritures_flash)
verif "10 changements rapproches : ecritures en plus" "$((e2 - e1))" 1
for i in 1 2 3 4 5; do post "select/zone3_mode/set?option=hors_gel" >/dev/null; sleep 0.3; done
post "select/zone3_mode/set?option=eco" >/dev/null; sleep 1; post "select/zone3_mode/set?option=hors_gel" >/dev/null
sleep 20
verif "meme ordre repete, ou retour a l'ordre enregistre : ecritures en plus" "$(($(etat sensor/ecritures_flash) - e2))" 0

echo "--- redemarrages"
post button/redemarrer/press >/dev/null; revenir
verif "reprise des consignes" "$(zones) $(broches)" "1,3,2,0,0,0,0,0 0x00B4"
post "select/zone4_mode/set?option=eco" >/dev/null; sleep 1
post button/redemarrer/press >/dev/null; revenir
verif "redemarrage demande juste apres un ordre : ordre garde" "$(zones) $(broches)" "1,3,2,3,0,0,0,0 0x00B7"
post "select/zone5_mode/set?option=eco" >/dev/null; sleep 16
post button/simu_blocage/press >/dev/null; revenir
verif "programme bloque : redemarre et reprend" "$(zones) $(broches)" "1,3,2,3,3,0,0,0 0x03B7"
echo "       cause : $(etat text_sensor/cause_redemarrage)"

echo "--- panne I2C pendant un ordre"
post switch/simu_panne_i2c/turn_on >/dev/null; sleep 3
post "select/zone5_mode/set?option=confort" >/dev/null; sleep 2
verif "panne : defaut signale sur la page" "$(champ defaut)" true
post switch/simu_panne_i2c/turn_off >/dev/null; sleep 4
verif "fin de panne : ordre applique" "$(champ defaut) $(broches)" "false 0x00B7"

echo "RESULTAT : $ECHECS echec(s)"
exit $ECHECS
