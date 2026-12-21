#!/bin/bash
# Essais de l'etape 3 sur l'ESP32 simule (simulation/simuler.sh doit tourner).
U=http://127.0.0.1:8080
ECHECS=0
etat() { curl -s -m 5 "$U/$1" | sed -E 's/.*"state":"([^"]*)".*/\1/'; }
post() { curl -s -m 5 -o /dev/null -w '%{http_code}' -X POST -d '' "$U/$1"; }
broches() { etat text_sensor/simu_broches | cut -d' ' -f1; }
verif() { # nom, obtenu, attendu
  if [ "$2" = "$3" ]; then echo "OK     $1 : $2"; else echo "ECHEC  $1 : obtenu '$2', attendu '$3'"; ECHECS=$((ECHECS + 1)); fi
}
# Tableau du document 16 : numero de broche, positive puis negative, zones 1 a 8.
BRIEF=(7 6 5 4 3 2 1 0 8 9 10 11 12 13 14 15)

post "select/essai_sortie/set?option=aucune" >/dev/null; sleep 2.5
verif "depart : tout eteint" "$(broches)" 0x0000
for z in 1 2 3 4 5 6 7 8; do
  for a in 0 1; do
    n=$([ $a = 0 ] && echo positive || echo negative)
    c=$(post "select/essai_sortie/set?option=zone${z}_$n"); sleep 2.5
    verif "zone$z $n (code $c)" "$(broches)" "$(printf '0x%04X' $((1 << BRIEF[(z - 1) * 2 + a])))"
  done
done
post "select/essai_sortie/set?option=zone3_positive" >/dev/null; sleep 2.5

c=$(post "select/essai_sortie/set?option=nimporte_quoi"); sleep 2.5
verif "valeur inconnue (code $c) : rien ne change" "$(broches)" 0x0008
c=$(post "select/inconnu/set?option=aucune")
verif "nom inconnu : code" "$c" 404
c=$(curl -s -m 5 -o /dev/null -w '%{http_code}' "$U/select/essai_sortie/set?option=aucune"); sleep 2.5
verif "GET (code $c) : rien ne change" "$(broches)" 0x0008
c=$(curl -s -m 5 -o /dev/null -w '%{http_code}' -X POST "$U/select/essai_sortie/set?option=aucune")
verif "POST sans Content-Length : code" "$c" 411

avant=$(etat sensor/corrections_mcp23017)
post button/simu_reset_mcp/press >/dev/null; sleep 8
verif "MCP remis a zero seul : sortie retablie" "$(broches)" 0x0008
echo "       corrections : $avant -> $(etat sensor/corrections_mcp23017)"

post switch/simu_panne_i2c/turn_on >/dev/null; sleep 3.5
verif "panne I2C : defaut signale" "$(etat binary_sensor/defaut_mcp23017)" ON
verif "panne I2C : page web repond" "$(curl -s -m 5 -o /dev/null -w '%{http_code}' $U/)" 200
post "select/essai_sortie/set?option=zone8_negative" >/dev/null; sleep 2.5
post switch/simu_panne_i2c/turn_off >/dev/null; sleep 4
verif "fin de panne : defaut efface" "$(etat binary_sensor/defaut_mcp23017)" OFF
verif "fin de panne : dernier ordre applique" "$(broches)" 0x8000

if [ "$1" = long ]; then
  post "select/essai_sortie/set?option=zone1_positive" >/dev/null; sleep 280
  verif "4 min 40 : encore allume" "$(broches)" 0x0080
  sleep 28
  verif "plus de 5 min : extinction automatique" "$(broches)" 0x0000
  verif "affichage apres extinction" "$(etat select/essai_sortie)" aucune
fi

post "select/essai_sortie/set?option=zone1_positive" >/dev/null; sleep 2.5
post button/redemarrer/press >/dev/null; sleep 3
for i in $(seq 1 40); do sleep 1; [ "$(curl -s -m 2 -o /dev/null -w '%{http_code}' $U/)" = 200 ] && break; done
sleep 3
verif "apres redemarrage : tout eteint" "$(broches)" 0x0000
echo "       duree de fonctionnement : $(etat sensor/duree_fonctionnement) ; cause : $(etat text_sensor/cause_redemarrage)"
echo "RESULTAT : $ECHECS echec(s)"
exit $ECHECS
