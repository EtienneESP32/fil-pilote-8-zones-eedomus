"""Essais de l'etape 5 : ESP32 simule parti d'une flash vierge (simuler.sh neuf) et fausse_eedomus.py."""
import json
import sys
import time
import urllib.error
import urllib.request

ESP, BOX = "http://127.0.0.1:8080", "http://127.0.0.1:8081"
NOMS = ["confort", "arret", "hors_gel", "eco", "confort_moins_1", "confort_moins_2"]
echecs = 0


def get(u, corps=None, t=6):
    r = urllib.request.Request(u, data=corps, method="GET" if corps is None else "POST")
    with urllib.request.urlopen(r, timeout=t) as f:
        return f.read().decode()


def etat():
    return json.loads(get(ESP + "/etat"))


def box():
    return json.loads(get(BOX + "/essai/etat"))


def ordre(z, code):
    get(f"{ESP}/select/zone{z}_mode/set?option={NOMS[code]}", b"")


def verif(nom, ok, detail=""):
    global echecs
    echecs += not ok
    print("OK    " if ok else "ECHEC ", nom, detail, flush=True)


def attendre(cond, duree):
    fin = time.time() + duree
    while time.time() < fin:
        try:
            if cond():
                return True
        except (OSError, ValueError):
            pass
        time.sleep(0.5)
    return False


def a_jour():
    v, z = box()["valeurs"], etat()["zones"]
    return all(v[str(101 + i)] == z[i] for i in range(7))


def bilan():
    n = {}
    for _, p, _, _ in box()["appels"]:
        n[p] = n.get(p, 0) + 1
    return n


print("--- demarrage")
verif("toutes les zones envoyees apres le demarrage", attendre(a_jour, 90), str(box()["valeurs"]))
verif("zone 8 (non reliee) jamais envoyee", set(bilan()) == set(range(101, 108)), str(bilan()))
verif("update_only=1 a chaque envoi", all(a[3] == "1" for a in box()["appels"]))
verif("aucun ordre renvoye a l'ESP32", box()["clics"] == 0)
verif("etat affiche", etat()["eedomus"] == "a jour", etat()["eedomus"])

print("--- ordre donne sur la page : eedomus suit")
for z in range(1, 9):     # pas de zone en cycle : un envoi attend la fin des impulsions
    ordre(z, 0)
attendre(a_jour, 60)
time.sleep(4)
get(BOX + "/essai/vider")
t = time.time()
ordre(3, 3)
verif("zone 3 eco recue", attendre(lambda: box()["valeurs"]["103"] == 3, 10), f"{time.time() - t:.1f} s")
time.sleep(4)
verif("un seul envoi", bilan() == {103: 1}, str(bilan()))
get(BOX + "/essai/vider")
for c in (0, 1, 2, 3, 1):
    ordre(4, c)
verif("5 clics rapides : dernier ordre recu", attendre(lambda: box()["valeurs"]["104"] == 1, 10))
time.sleep(4)
verif("5 clics rapides : 2 envois au plus", bilan().get(104, 0) <= 2, str(bilan()))
ordre(8, 3)
time.sleep(4)
verif("zone non reliee : rien envoye", set(bilan()) == {104}, str(bilan()))

print("--- ordre donne dans eedomus")
get(BOX + "/essai/vider")
for z in range(1, 8):
    for c in (1, 2, 3, 0):
        r = json.loads(get(f"{BOX}/essai/clic?zone={z}&valeur={c}"))["code"]
        ok = attendre(lambda: etat()["zones"][z - 1] == c, 4)
        if r != 200 or not ok:
            verif(f"zone {z} {NOMS[c]}", False, str(r))
verif("28 ordres POST avec parametre dans le corps : recus", True)
verif("accord final", attendre(a_jour, 15))
time.sleep(8)
b = box()
verif("pas de boucle : aucun ordre en plus des 28 clics", b["clics"] == 28, str(b["clics"]))
verif("pas de boucle : pas plus d'envois que d'ordres", len(b["appels"]) <= 28, str(len(b["appels"])))
get(BOX + "/essai/vider")
time.sleep(10)
verif("au repos : aucun envoi", not box()["appels"], str(bilan()))

print("--- pannes de la box")
for m, texte in (("muet", "box injoignable"), ("coupe", "box injoignable"), ("lent", "box injoignable"),
                 ("http500", "zone 1 refusee (code 100)"), ("charabia", "zone 1 refusee (code 100)")):
    get(f"{BOX}/essai/mode?m={m}")
    cible = 3 if etat()["zones"][0] != 3 else 1
    ordre(1, cible)
    vu = attendre(lambda: etat()["eedomus"] == texte, 12)
    verif(f"{m} : signale", vu, etat()["eedomus"])
    # Page et commandes restent rapides pendant que la box ne repond pas.
    pire = 0
    for i in range(20):
        t = time.time()
        etat()
        pire = max(pire, time.time() - t)
        time.sleep(0.1)
    t = time.time()
    ordre(2, 1 if etat()["zones"][1] != 1 else 2)
    vise = None
    verif(f"{m} : page rapide", pire < 1.0, f"pire {pire * 1000:.0f} ms")
    get(BOX + "/essai/mode?m=normal")
    verif(f"{m} : retour, tout est rattrape", attendre(a_jour, 75) and
          attendre(lambda: etat()["eedomus"] == "a jour", 5), etat()["eedomus"])
verif("pannes : aucun redemarrage", etat()["duree"] > 100, str(etat()["duree"]))

print("--- une zone mal configuree n'empeche pas les autres")
get(BOX + "/essai/refus?periph=102&code=6")
ordre(2, 3)
ordre(5, 3)
verif("zone 5 envoyee", attendre(lambda: box()["valeurs"]["105"] == 3, 10))
verif("zone 2 signalee", attendre(lambda: etat()["eedomus"] == "zone 2 refusee (code 6)", 5), etat()["eedomus"])
get(BOX + "/essai/vider")
time.sleep(40)
verif("zone refusee : peu d'insistance", bilan().get(102, 0) <= 3, str(bilan()))
get(BOX + "/essai/refus?periph=102&code=0")
verif("refus leve : envoyee", attendre(a_jour, 75))

print("--- box qui ignorerait update_only : pas de boucle sans fin")
get(BOX + "/essai/mode?m=sourd")
get(BOX + "/essai/vider")
for c in (3, 1, 2, 0, 3):
    ordre(6, c)
    time.sleep(3)
time.sleep(15)
b = box()
verif("5 ordres : 5 envois, 5 retours", len(b["appels"]) == 5 and b["clics"] == 5, f"{len(b['appels'])} {b['clics']}")
verif("dernier ordre garde", etat()["zones"][5] == 3 and a_jour())
get(BOX + "/essai/mode?m=normal")

print("--- impulsions : pas d'envoi 5 s avant ni pendant")
for z in range(1, 8):
    ordre(z, 5)
attendre(a_jour, 60)
get(BOX + "/essai/vider")
vus, mauvais, fin, n = 0, 0, time.time() + 310, 0
impulsions = []      # (debut, fin) vues par /etat
actif = None
dernier = 0
while time.time() < fin:
    e = etat()
    t = time.time()
    if e["impulsions"] and actif is None:
        actif = t
    if not e["impulsions"] and actif is not None:
        impulsions.append((actif, t))
        actif = None
    if t - dernier > 3:      # la zone 7 change sans arret, pour provoquer des envois
        dernier = t
        n += 1
        ordre(7, 3 if n % 2 else 2)
    time.sleep(0.1)
ap = box()["appels"]
for d, f in impulsions:
    for a in ap:
        if d - 4.5 < a[0] < f - 0.3:
            mauvais += 1
verif("impulsions vues", len(impulsions) >= 6, str(len(impulsions)))
verif("envois provoques", len(ap) > 30, str(len(ap)))
verif("aucun envoi dans la fenetre interdite", mauvais == 0, str(mauvais))
verif("durees des impulsions", all(6.7 < f - d < 7.4 for d, f in impulsions), str([round(f - d, 1) for d, f in impulsions]))

print("--- redemarrage : tout est renvoye")
for z in range(1, 8):
    ordre(z, 2)
attendre(a_jour, 60)
time.sleep(14)
get(BOX + "/essai/vider")
get(ESP + "/button/redemarrer/press", b"")
verif("consignes renvoyees", attendre(lambda: set(bilan()) == set(range(101, 108)), 120), str(bilan()))
verif("valeurs justes, aucun ordre parasite", a_jour() and box()["clics"] == 0)
print("RESULTAT :", echecs, "echec(s)")
sys.exit(echecs != 0)
