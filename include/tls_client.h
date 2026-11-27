/** Cliente HTTPS minimo sobre la pila TCP de Xinu (wolfSSL). */
#ifndef _TLS_CLIENT_H_
#define _TLS_CLIENT_H_

/* Devuelve OK/SYSERR.  Deja la respuesta HTTP (incluidas cabeceras) en out. */
int xinu_https_get(const char *host, const char *path, char *out, int outsz);

/* Extraction helpers para respuestas JSON sencillas. */
double tls_json_number(const char *json, const char *key);

#endif
