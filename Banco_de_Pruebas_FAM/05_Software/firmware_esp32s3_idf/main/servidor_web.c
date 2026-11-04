#include "servidor_web.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "celdas.h"
#include "registro.h"
#include "wifi_ap.h"

static const char *TAG = "web";

#define TAM_CHUNK_DESCARGA 2048

/* index.html embebido en el firmware (EMBED_FILES en main/CMakeLists.txt) */
extern const char index_html_inicio[] asm("_binary_index_html_start");
extern const char index_html_fin[]    asm("_binary_index_html_end");

/* ---------- Utilidades ---------- */

/* Copia "texto" escapando lo necesario para meterlo entre comillas en JSON. */
static void json_escapar(const char *texto, char *salida, size_t len)
{
    size_t n = 0;
    for (; *texto && n + 2 < len; texto++) {
        const char c = *texto;
        if (c == '"' || c == '\\') {
            salida[n++] = '\\';
            salida[n++] = c;
        } else if ((unsigned char)c >= 0x20) {
            salida[n++] = c;
        }
    }
    salida[n] = '\0';
}

/* Decodifica %XX y '+' de un parámetro de URL, en el mismo buffer. */
static void url_decodificar(char *s)
{
    char *w = s;
    for (char *r = s; *r; r++) {
        if (*r == '+') {
            *w++ = ' ';
        } else if (*r == '%' && isxdigit((unsigned char)r[1]) && isxdigit((unsigned char)r[2])) {
            const char hex[3] = { r[1], r[2], '\0' };
            *w++ = (char)strtol(hex, NULL, 16);
            r += 2;
        } else {
            *w++ = *r;
        }
    }
    *w = '\0';
}

static bool leer_param(httpd_req_t *req, const char *clave, char *valor, size_t len)
{
    char query[160];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, clave, valor, len) != ESP_OK) {
        return false;
    }
    url_decodificar(valor);
    return true;
}

static esp_err_t enviar_json(httpd_req_t *req, const char *estado_http, const char *json)
{
    httpd_resp_set_status(req, estado_http);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json);
}

/* Respuesta estándar de las acciones: {"ok":bool,"mensaje":"..."} */
static esp_err_t responder(httpd_req_t *req, bool ok, const char *formato, ...)
{
    char mensaje[256], escapado[300], json[340];
    va_list args;
    va_start(args, formato);
    vsnprintf(mensaje, sizeof(mensaje), formato, args);
    va_end(args);
    json_escapar(mensaje, escapado, sizeof(escapado));
    snprintf(json, sizeof(json), "{\"ok\":%s,\"mensaje\":\"%s\"}", ok ? "true" : "false", escapado);
    return enviar_json(req, ok ? "200 OK" : "400 Bad Request", json);
}

static int leer_celda(httpd_req_t *req)
{
    char valor[8];
    return leer_param(req, "celda", valor, sizeof(valor)) ? atoi(valor) : 0;
}

/* ---------- Páginas ---------- */

static esp_err_t get_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, index_html_inicio, index_html_fin - index_html_inicio);
}

/* Cualquier ruta desconocida lleva a la interfaz. */
static esp_err_t error_404(httpd_req_t *req, httpd_err_code_t err)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "/");
    return httpd_resp_send(req, NULL, 0);
}

/* ---------- API de lectura ---------- */

static esp_err_t get_estado(httpd_req_t *req)
{
    char ip[16];
    float f[CELDAS_NUM];
    size_t total = 0, usado = 0;
    wifi_ap_ip(ip, sizeof(ip));
    celdas_obtener_factores(f);
    registro_espacio(&total, &usado);

    char json[400];
    snprintf(json, sizeof(json),
             "{\"version\":\"%s\",\"ssid\":\"%s\",\"ip\":\"%s\",\"clientes\":%d,"
             "\"flash_ok\":%s,\"flash_total\":%u,\"flash_usado\":%u,"
             "\"factores\":[%.2f,%.2f,%.2f]}",
             esp_app_get_description()->version, wifi_ap_ssid(), ip, wifi_ap_clientes(),
             registro_disponible() ? "true" : "false", (unsigned)total, (unsigned)usado,
             f[0], f[1], f[2]);
    return enviar_json(req, "200 OK", json);
}

static esp_err_t get_monitor(httpd_req_t *req)
{
    celdas_lectura_t l;
    registro_estado_t r;
    char aviso[256], aviso_json[300], archivo_json[64];
    celdas_obtener_lectura(&l);
    registro_obtener_estado(&r);
    const uint32_t aviso_id = registro_obtener_aviso(aviso, sizeof(aviso));
    json_escapar(aviso, aviso_json, sizeof(aviso_json));
    json_escapar(r.archivo, archivo_json, sizeof(archivo_json));

    char json[640];
    snprintf(json, sizeof(json),
             "{\"kg\":[%.3f,%.3f,%.3f],\"total\":%.3f,\"empuje\":%.2f,"
             "\"en_linea\":[%s,%s,%s],\"hz\":%.1f,"
             "\"grabando\":%s,\"archivo\":\"%s\",\"muestras\":%lu,\"duracion_s\":%.1f,"
             "\"descartadas\":%lu,\"aviso_id\":%lu,\"aviso\":\"%s\"}",
             l.kg[0], l.kg[1], l.kg[2], l.total_kg, l.empuje_n,
             l.en_linea[0] ? "true" : "false", l.en_linea[1] ? "true" : "false",
             l.en_linea[2] ? "true" : "false", l.frecuencia_hz,
             r.grabando ? "true" : "false", archivo_json, (unsigned long)r.muestras,
             r.duracion_ms / 1000.0, (unsigned long)r.descartadas,
             (unsigned long)aviso_id, aviso_json);
    return enviar_json(req, "200 OK", json);
}

typedef struct {
    httpd_req_t *req;
    bool primero;
} contexto_lista_t;

static void enviar_archivo_lista(const char *nombre, size_t bytes, void *ctx)
{
    contexto_lista_t *c = ctx;
    char item[REGISTRO_MAX_NOMBRE + 48];
    snprintf(item, sizeof(item), "%s{\"nombre\":\"%s\",\"bytes\":%u}",
             c->primero ? "" : ",", nombre, (unsigned)bytes);
    c->primero = false;
    httpd_resp_send_chunk(c->req, item, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t get_ensayos(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr_chunk(req, "{\"archivos\":[");
    contexto_lista_t ctx = { .req = req, .primero = true };
    registro_listar(enviar_archivo_lista, &ctx);
    httpd_resp_sendstr_chunk(req, "]}");
    return httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t get_descargar(httpd_req_t *req)
{
    char nombre[REGISTRO_MAX_NOMBRE];
    FILE *f = NULL;
    esp_err_t err = leer_param(req, "archivo", nombre, sizeof(nombre))
                        ? registro_abrir(nombre, &f) : ESP_ERR_INVALID_ARG;
    if (err == ESP_ERR_INVALID_STATE) {
        return responder(req, false, "No se puede descargar el ensayo que se esta grabando. Detenlo primero.");
    }
    if (err != ESP_OK) {
        return responder(req, false, "Archivo no encontrado.");
    }

    char *buffer = malloc(TAM_CHUNK_DESCARGA);
    if (!buffer) {
        fclose(f);
        return responder(req, false, "Sin memoria para la descarga.");
    }
    char disposicion[REGISTRO_MAX_NOMBRE + 32];
    snprintf(disposicion, sizeof(disposicion), "attachment; filename=\"%s\"", nombre);
    httpd_resp_set_type(req, "text/csv");
    httpd_resp_set_hdr(req, "Content-Disposition", disposicion);

    size_t leidos;
    err = ESP_OK;
    while (err == ESP_OK && (leidos = fread(buffer, 1, TAM_CHUNK_DESCARGA, f)) > 0) {
        err = httpd_resp_send_chunk(req, buffer, leidos);
    }
    free(buffer);
    fclose(f);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Descarga de %s interrumpida", nombre);
        return err;
    }
    return httpd_resp_send_chunk(req, NULL, 0);
}

/* ---------- API de acciones ---------- */

static esp_err_t post_tarar(httpd_req_t *req)
{
    const int celda = leer_celda(req);
    const esp_err_t err = celdas_tarar(celda);
    if (err == ESP_ERR_INVALID_ARG) {
        return responder(req, false, "Celda invalida.");
    }
    if (err != ESP_OK) {
        return responder(req, false, "Tara fallida: %s no responde. Revisa el cableado.",
                         celda ? "la celda" : "alguna celda");
    }
    return celda ? responder(req, true, "Tara aplicada a C%d.", celda)
                 : responder(req, true, "Tara aplicada a las 3 celdas.");
}

static esp_err_t post_calibrar(httpd_req_t *req)
{
    const int celda = leer_celda(req);
    char valor[16];
    const float peso = leer_param(req, "peso", valor, sizeof(valor)) ? strtof(valor, NULL) : 0.0f;
    float factor = 0.0f;

    switch (celdas_calibrar(celda, peso, &factor)) {
    case ESP_OK:
        return responder(req, true, "C%d calibrada con %.3f kg. Nuevo factor: %.2f", celda, peso, factor);
    case ESP_ERR_INVALID_ARG:
        return responder(req, false, "Datos invalidos: celda 1 a 3 y peso mayor a 0 kg.");
    case ESP_ERR_INVALID_STATE:
        return responder(req, false, "C%d casi no cambio su lectura. Tara sin carga, coloca el peso y vuelve a calibrar.", celda);
    default:
        return responder(req, false, "C%d no responde. Revisa el cableado.", celda);
    }
}

static esp_err_t post_iniciar(httpd_req_t *req)
{
    char nombre[64] = "";
    leer_param(req, "nombre", nombre, sizeof(nombre));
    celdas_reiniciar_cortes();

    switch (registro_iniciar_ensayo(nombre)) {
    case ESP_OK: {
        registro_estado_t r;
        registro_obtener_estado(&r);
        return responder(req, true, "Grabando en %s", r.archivo);
    }
    case ESP_ERR_INVALID_STATE:
        return responder(req, false, "Ya hay un ensayo en curso.");
    case ESP_ERR_NO_MEM:
        return responder(req, false, "Memoria flash llena. Descarga y borra ensayos viejos.");
    case ESP_ERR_NOT_SUPPORTED:
        return responder(req, false, "La memoria flash no esta disponible; no se puede grabar.");
    default:
        return responder(req, false, "No se pudo crear el archivo del ensayo.");
    }
}

static esp_err_t post_detener(httpd_req_t *req)
{
    registro_estado_t r;
    if (registro_detener_ensayo(&r) != ESP_OK) {
        return responder(req, false, "No hay un ensayo en curso.");
    }

    uint32_t cortes[CELDAS_NUM];
    celdas_obtener_cortes(cortes);

    char extra[160] = "";
    size_t n = 0;
    for (int i = 0; i < CELDAS_NUM && n < sizeof(extra); i++) {
        if (cortes[i]) {
            n += snprintf(extra + n, sizeof(extra) - n, " C%d tuvo %lu corte(s) de senal.",
                          i + 1, (unsigned long)cortes[i]);
        }
    }
    if (r.descartadas && n < sizeof(extra)) {
        n += snprintf(extra + n, sizeof(extra) - n, " Se perdieron %lu muestras (flash lenta).",
                      (unsigned long)r.descartadas);
    }
    return responder(req, true, "Ensayo detenido: %s, %lu muestras en %.1f s.%s", r.archivo,
                     (unsigned long)r.muestras, r.duracion_ms / 1000.0,
                     n ? extra : " Sin cortes detectados.");
}

static esp_err_t post_borrar(httpd_req_t *req)
{
    char nombre[REGISTRO_MAX_NOMBRE];
    const esp_err_t err = leer_param(req, "archivo", nombre, sizeof(nombre))
                              ? registro_borrar(nombre) : ESP_ERR_INVALID_ARG;
    switch (err) {
    case ESP_OK:
        return responder(req, true, "%s borrado.", nombre);
    case ESP_ERR_INVALID_STATE:
        return responder(req, false, "No se puede borrar el ensayo que se esta grabando.");
    default:
        return responder(req, false, "Archivo no encontrado.");
    }
}

/* ---------- Arranque ---------- */

esp_err_t servidor_web_iniciar(void)
{
    static const httpd_uri_t rutas[] = {
        { .uri = "/",                   .method = HTTP_GET,  .handler = get_index },
        { .uri = "/api/estado",         .method = HTTP_GET,  .handler = get_estado },
        { .uri = "/api/monitor",        .method = HTTP_GET,  .handler = get_monitor },
        { .uri = "/api/ensayos",        .method = HTTP_GET,  .handler = get_ensayos },
        { .uri = "/api/descargar",      .method = HTTP_GET,  .handler = get_descargar },
        { .uri = "/api/tarar",          .method = HTTP_POST, .handler = post_tarar },
        { .uri = "/api/calibrar",       .method = HTTP_POST, .handler = post_calibrar },
        { .uri = "/api/ensayo/iniciar", .method = HTTP_POST, .handler = post_iniciar },
        { .uri = "/api/ensayo/detener", .method = HTTP_POST, .handler = post_detener },
        { .uri = "/api/borrar",         .method = HTTP_POST, .handler = post_borrar },
    };

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = sizeof(rutas) / sizeof(rutas[0]);
    config.stack_size = 8192;
    config.lru_purge_enable = true;     /* libera sockets de pestañas olvidadas */

    httpd_handle_t servidor = NULL;
    esp_err_t err = httpd_start(&servidor, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar el servidor HTTP: %s", esp_err_to_name(err));
        return err;
    }
    for (size_t i = 0; i < sizeof(rutas) / sizeof(rutas[0]); i++) {
        httpd_register_uri_handler(servidor, &rutas[i]);
    }
    httpd_register_err_handler(servidor, HTTPD_404_NOT_FOUND, error_404);
    return ESP_OK;
}
