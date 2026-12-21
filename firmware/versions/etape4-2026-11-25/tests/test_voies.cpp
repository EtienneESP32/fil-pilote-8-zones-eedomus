// Verifie la table des voies contre le brief. g++ -std=c++17 -I.. tests/test_voies.cpp
#include "../components/fil_pilote/voies.h"
#include <cstdio>
using namespace filpilote;
int main() {
  // Recopie du tableau du document 16 : {positive, negative} par zone.
  const int brief[8][2] = {{7, 6}, {5, 4}, {3, 2}, {1, 0}, {8, 9}, {10, 11}, {12, 13}, {14, 15}};
  unsigned tous = 0;
  int erreurs = 0;
  for (int z = 0; z < 8; z++)
    for (int a = 0; a < 2; a++) {
      unsigned m = masque_voie(z * 2 + a);
      if (m != (1u << brief[z][a])) erreurs++;
      if (tous & m) erreurs++;
      tous |= m;
    }
  for (int z = 0; z < 8; z++)  // les deux voies d'une zone sont sur le meme port
    if (VOIES[z].positive / 8 != VOIES[z].negative / 8) erreurs++;
  if (tous != 0xFFFF || masque_voie(16) != 0 || masque_voie(255) != 0) erreurs++;
  printf("%s (%d erreur)\n", erreurs ? "ECHEC" : "OK", erreurs);
  return erreurs != 0;
}
