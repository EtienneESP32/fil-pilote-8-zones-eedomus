// Verifie les ordres et les cycles contre le brief. g++ -std=c++17 tests/test_ordres.cpp
#include "../components/fil_pilote/ordres.h"
#include <cstdio>
#include <cstring>
#include <vector>
using namespace filpilote;
static int erreurs = 0;
#define VERIF(c) do { if (!(c)) { erreurs++; printf("ECHEC ligne %d : %s\n", __LINE__, #c); } } while (0)

int main() {
  // Recopie du brief : {positive, negative} par code, numeros de broches par zone, noms par code.
  const int etats[6][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 0}, {0, 0}};
  const int broches[8][2] = {{7, 6}, {5, 4}, {3, 2}, {1, 0}, {8, 9}, {10, 11}, {12, 13}, {14, 15}};
  const char *noms[6] = {"confort", "arret", "hors_gel", "eco", "confort_moins_1", "confort_moins_2"};
  for (int o = 0; o < 6; o++) VERIF(strcmp(noms[o], NOMS[o]) == 0);
  for (int z = 0; z < 8; z++)
    for (int o = 0; o < 6; o++) {
      Sequenceur s;
      VERIF(s.image() == 0);
      VERIF(s.regler(z, o));
      VERIF(s.image() == ((etats[o][0] << broches[z][0]) | (etats[o][1] << broches[z][1])));
    }
  Sequenceur r;  // commandes refusees
  r.regler(2, ECO);
  VERIF(!r.regler(8, ECO) && !r.regler(2, 6) && !r.regler(2, 255));
  VERIF(r.ordre(2) == ECO && r.image() == 0x000C);

  // Les 8 zones en cycle pendant 1 h, pas de 16 ms comme la boucle ESPHome.
  for (int o : {4, 5}) {
    const uint32_t duree = o == 4 ? 3000 : 7000;
    Sequenceur s;
    for (int z = 0; z < 8; z++) s.regler(z, o);
    std::vector<uint64_t> debuts[8];
    uint64_t debut[8] = {};
    uint8_t avant = 0;
    for (uint64_t t = 0; t < 3600000; t += 16) {
      s.avancer(t);
      const uint8_t m = s.impulsions();
      VERIF((m & (m - 1)) == 0);  // jamais deux zones ensemble
      uint16_t attendue = 0;
      for (int z = 0; z < 8; z++) {
        const bool a = avant >> z & 1, b = m >> z & 1;
        if (b) attendue |= (1u << broches[z][0]) | (1u << broches[z][1]);
        if (!a && b) { debut[z] = t; debuts[z].push_back(t); }
        if (a && !b) VERIF(t - debut[z] >= duree && t - debut[z] <= duree + 16);
      }
      VERIF(s.image() == attendue);
      avant = m;
    }
    for (int z = 0; z < 8; z++) {
      VERIF(debuts[z].size() == 12);
      VERIF(debuts[z][0] >= 15000);
      for (size_t i = 1; i < debuts[z].size(); i++) {
        const int64_t e = int64_t(debuts[z][i] - debuts[z][i - 1]) - 300000;
        VERIF(e >= -16 && e <= 16);
      }
    }
  }
  // Pendant une impulsion : meme ordre = rien ne change ; autre ordre = effet immediat.
  Sequenceur s;
  s.regler(0, CONFORT_MOINS_2);
  s.avancer(15000); VERIF(s.image() == 0x00C0);
  s.regler(0, CONFORT_MOINS_2); s.avancer(21900); VERIF(s.image() == 0x00C0);
  s.avancer(22000); VERIF(s.image() == 0);
  s.avancer(315000); VERIF(s.image() == 0x00C0);
  s.regler(0, ARRET); VERIF(s.image() == 0x0080);
  s.avancer(320000); VERIF(s.image() == 0x0080);
  // Ordre recu au milieu de la fenetre : pas d'impulsion tronquee, on attend le cycle suivant.
  Sequenceur q;
  q.avancer(16000); q.regler(0, CONFORT_MOINS_1); q.avancer(16100); VERIF(q.image() == 0);
  q.avancer(315000); VERIF(q.image() == 0x00C0);
  // Fenetre calme : 5 s avant l'impulsion et pendant elle, pas d'envoi.
  Sequenceur c;
  c.avancer(9000); VERIF(c.calme(14000, 5000));  // aucune zone en cycle
  c.regler(0, CONFORT_MOINS_1);
  VERIF(c.calme(9900, 5000) && !c.calme(10000, 5000) && !c.calme(14999, 5000));
  c.avancer(15000); VERIF(!c.calme(15000, 5000));
  c.avancer(17900); VERIF(!c.calme(17900, 5000));
  c.avancer(18000); VERIF(c.calme(18000, 5000) && c.calme(309900, 5000) && !c.calme(310000, 5000));
  // Apres le passage de 2^32 ms (49,7 jours) les cycles continuent.
  Sequenceur l;
  l.regler(0, CONFORT_MOINS_1);
  const uint64_t loin = (uint64_t(1) << 32) / 300000 * 300000 + 300000 + 15000;
  l.avancer(loin - 1000); l.avancer(loin + 5000); l.avancer(loin + 300000); VERIF(l.image() == 0x00C0);
  l.avancer(loin + 303000); VERIF(l.image() == 0);
  printf("%s (%d erreur)\n", erreurs ? "ECHEC" : "OK", erreurs);
  return erreurs != 0;
}
