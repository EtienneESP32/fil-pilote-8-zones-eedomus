#pragma once
// Petit GET HTTP vers une adresse IPv4, duree totale bornee. Testable sur PC.
// Ecrit a la main pour que l'adresse (qui contient le secret eedomus) ne passe jamais dans un journal.
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>
#ifdef ESP_PLATFORM
#include "lwip/inet.h"
#include "lwip/sockets.h"
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

namespace filpilote {

inline uint32_t horloge_ms() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return static_cast<uint32_t>(t.tv_sec) * 1000u + static_cast<uint32_t>(t.tv_nsec / 1000000);
}

// Rend le code HTTP (200...), ou -1 si la box ne repond pas correctement dans le delai.
// "corps" recoit le debut de la reponse (en-tetes retires), toujours termine par un zero.
inline int http_get(const char *ip, uint16_t port, const char *chemin, char *corps, size_t taille, uint32_t delai_ms) {
  corps[0] = 0;
  const uint32_t debut = horloge_ms();
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  if (inet_pton(AF_INET, ip, &a.sin_addr) != 1)
    return -1;
  const int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0)
    return -1;
  fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
  auto attendre = [&]() {  // faux quand le delai total est depasse
    if (horloge_ms() - debut >= delai_ms)
      return false;
    usleep(20000);
    return true;
  };
  bool ok = false;
  while (true) {
    if (connect(s, reinterpret_cast<sockaddr *>(&a), sizeof(a)) == 0 || errno == EISCONN) {
      ok = true;
      break;
    }
    if ((errno != EINPROGRESS && errno != EALREADY && errno != EWOULDBLOCK) || !attendre())
      break;
  }
  char tampon[640];
  if (ok) {
    const int n = snprintf(tampon, sizeof(tampon), "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", chemin, ip);
    ok = n > 0 && n < static_cast<int>(sizeof(tampon));
    for (int fait = 0; ok && fait < n;) {
      const int e = send(s, tampon + fait, n - fait, 0);
      if (e > 0)
        fait += e;
      else
        ok = (errno == EAGAIN || errno == EWOULDBLOCK) && attendre();
    }
  }
  size_t recu = 0;
  while (ok && recu < sizeof(tampon) - 1) {
    const int r = recv(s, tampon + recu, sizeof(tampon) - 1 - recu, 0);
    if (r > 0)
      recu += r;
    else if (r == 0)
      break;
    else
      ok = (errno == EAGAIN || errno == EWOULDBLOCK) && attendre();
  }
  close(s);
  tampon[ok ? recu : 0] = 0;
  const char *espace = strchr(tampon, ' ');
  if (strncmp(tampon, "HTTP/1.", 7) != 0 || espace == nullptr)
    return -1;
  const char *fin = strstr(tampon, "\r\n\r\n");
  snprintf(corps, taille, "%s", fin == nullptr ? "" : fin + 4);
  return atoi(espace + 1);
}

// Lecture de la reponse eedomus : 0 = accepte, 1 a 99 = error_code, 100 = reponse incomprise.
inline int lire_reponse_eedomus(const char *corps) {
  auto nombre = [corps](const char *cle) {
    const char *p = strstr(corps, cle);
    if (p == nullptr)
      return -1;
    p += strlen(cle);
    while (*p == '"' || *p == ' ' || *p == ':' || *p == '\t' || *p == '\r' || *p == '\n')
      p++;
    return *p >= '0' && *p <= '9' ? atoi(p) : -1;
  };
  const int succes = nombre("\"success\"");
  if (succes == 1)
    return 0;
  const int code = nombre("\"error_code\"");
  return succes == 0 && code >= 1 && code <= 99 ? code : 100;
}

}  // namespace filpilote
