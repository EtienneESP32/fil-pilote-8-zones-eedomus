"""Fausse box eedomus pour les essais : API locale /api/set, et actionneurs HTTP vers l'ESP32 simule.

Port 8081. Commandes d'essai : /essai/etat, /essai/vider, /essai/mode?m=normal|muet|coupe|http500|charabia|lent|sourd,
/essai/refus?periph=101&code=6 (code=0 pour annuler), /essai/clic?zone=1&valeur=3 (comme un clic dans eedomus).
Les identifiants sont fictifs.
"""
import http.client
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

NOMS = ["confort", "arret", "hors_gel", "eco", "confort_moins_1", "confort_moins_2"]
mode = "normal"
refus = {}
valeurs = {p: None for p in range(101, 108)}
appels = []   # (date, periph, valeur, update_only)
clics = 0     # ordres envoyes a l'ESP32
verrou = threading.Lock()


def clic(zone, valeur):
    """Comme un actionneur HTTP : POST, parametre dans le corps, puis valeur affichee."""
    global clics
    clics += 1
    c = http.client.HTTPConnection("127.0.0.1", 8080, timeout=5)
    c.request("POST", f"/select/zone{zone}_mode/set", "option=" + NOMS[valeur],
              {"Content-Type": "application/x-www-form-urlencoded"})
    code = c.getresponse().status
    c.close()
    valeurs[100 + zone] = valeur
    return code


class Box(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def repondre(self, objet, code=200, brut=None):
        d = brut if brut is not None else json.dumps(objet).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(d)))
        self.end_headers()
        self.wfile.write(d)

    def erreur(self, code, texte):
        self.repondre({"success": 0, "body": {"error_code": code, "error_msg": texte}})

    def do_GET(self):
        global mode, clics
        u = urlsplit(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        if u.path == "/essai/etat":
            return self.repondre({"valeurs": valeurs, "appels": appels, "clics": clics, "mode": mode})
        if u.path == "/essai/vider":
            appels.clear()
            clics = 0
            return self.repondre({})
        if u.path == "/essai/mode":
            mode = q["m"]
            return self.repondre({})
        if u.path == "/essai/refus":
            refus[int(q["periph"])] = int(q["code"])
            return self.repondre({})
        if u.path == "/essai/clic":
            return self.repondre({"code": clic(int(q["zone"]), int(q["valeur"]))})
        if u.path != "/api/set":
            return self.repondre({}, 404)

        p, v = int(q.get("periph_id", 0)), q.get("value")
        with verrou:
            appels.append((time.time(), p, v, q.get("update_only")))
        if mode == "coupe":      # la connexion se ferme sans reponse
            return None
        if mode == "muet":       # aucune reponse
            return time.sleep(20)
        if mode == "lent":       # un octet par seconde : le delai total doit couper
            for c in b"HTTP/1.0 200 OK\r\n\r\n":
                try:
                    self.wfile.write(bytes([c]))
                    self.wfile.flush()
                except OSError:
                    return None
                time.sleep(1)
            return None
        if mode == "http500":
            return self.repondre({}, 500)
        if mode == "charabia":
            return self.repondre(None, 200, b"<html>" + b"x" * 5000)
        if q.get("api_user") != "utilisateur" or q.get("api_secret") != "SecretFictif42":
            return self.erreur(1, "Authentification invalide")
        if q.get("action") != "periph.value" or p not in valeurs:
            return self.erreur(3, "Le peripherique n'existe pas.")
        if refus.get(p):
            return self.erreur(refus[p], "refus demande")
        if v not in ("0", "1", "2", "3", "4", "5"):
            return self.erreur(6, "Valeur inexistante")
        valeurs[p] = int(v)
        self.repondre({"success": 1, "body": {"result": "[OK]"}})
        if q.get("update_only") != "1" or mode == "sourd":   # une vraie box enverrait alors l'ordre a l'ESP32
            clic(p - 100, int(v))


class Serveur(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True


Serveur(("127.0.0.1", 8081), Box).serve_forever()
