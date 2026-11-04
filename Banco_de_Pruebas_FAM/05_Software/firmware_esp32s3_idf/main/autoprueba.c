#include "autoprueba.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "wifi_ap.h"

#define TAM_RESP   4096
#define TAM_LINEA  128
#define ESPERA_PESO_MS 2500

static char s_resp[TAM_RESP];   /* cuerpo de la última respuesta (truncado) */
static size_t s_len;
static int s_ok, s_fallas, s_paso;

/* ---------- Cliente HTTP mínimo (sockets + chunked) ---------- */

typedef void (*cb_byte_t)(char c, void *ctx);

typedef struct {
    int estado;             /* 0 encabezados, 1 tamaño, 2 datos, 3 CRLF, 4 fin */
    bool chunked;
    size_t restante;
    char ultimos[4];
    char encabezados[512];
    size_t n_enc;
    unsigned long tam;
} parser_t;

static void procesar(parser_t *p, char c, cb_byte_t cb, void *ctx)
{
    switch (p->estado) {
    case 0:
        if (p->n_enc + 1 < sizeof(p->encabezados)) {
            p->encabezados[p->n_enc++] = c;
            p->encabezados[p->n_enc] = '\0';
        }
        memmove(p->ultimos, p->ultimos + 1, 3);
        p->ultimos[3] = c;
        if (memcmp(p->ultimos, "\r\n\r\n", 4) == 0) {
            /* El servidor mantiene la conexión abierta: hay que saber cuándo
             * termina el cuerpo (chunked o Content-Length). */
            p->chunked = strstr(p->encabezados, "Transfer-Encoding: chunked") != NULL;
            const char *cl = strstr(p->encabezados, "Content-Length:");
            p->tam = 0;
            if (p->chunked) {
                p->estado = 1;
            } else {
                p->restante = cl ? strtoul(cl + 15, NULL, 10) : 0;
                p->estado = p->restante ? 2 : 4;
            }
        }
        break;
    case 1:
        if (c == '\n') {
            if (p->tam == 0) {
                p->estado = 4;
            } else {
                p->restante = p->tam;
                p->estado = 2;
            }
        } else if (c != '\r') {
            p->tam = p->tam * 16 + (unsigned long)strtol((char[]){ c, 0 }, NULL, 16);
        }
        break;
    case 2:
        cb(c, ctx);
        if (--p->restante == 0) {
            p->estado = p->chunked ? 3 : 4;
        }
        break;
    case 3:
        if (c == '\n') {
            p->estado = 1;
            p->tam = 0;
        }
        break;
    }
}

/* Devuelve el código HTTP (o -1); los bytes del cuerpo van a "cb". */
static int http_cb(const char *metodo, const char *ruta, cb_byte_t cb, void *ctx, char *enc, size_t len_enc)
{
    char ip[16];
    wifi_ap_ip(ip, sizeof(ip));
    struct sockaddr_in dir = { .sin_family = AF_INET, .sin_port = htons(80) };
    inet_pton(AF_INET, ip, &dir.sin_addr);

    const int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) {
        return -1;
    }
    const struct timeval espera = { .tv_sec = 20 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &espera, sizeof(espera));
    if (connect(s, (struct sockaddr *)&dir, sizeof(dir)) != 0) {
        close(s);
        return -1;
    }

    char req[256];
    const int n = snprintf(req, sizeof(req),
                           "%s %s HTTP/1.1\r\nHost: %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
                           metodo, ruta, ip);
    send(s, req, n, 0);

    static parser_t p;
    memset(&p, 0, sizeof(p));
    char buf[512];
    int r;
    while (p.estado != 4 && (r = recv(s, buf, sizeof(buf), 0)) > 0) {
        for (int i = 0; i < r && p.estado != 4; i++) {
            procesar(&p, buf[i], cb, ctx);
        }
    }
    close(s);

    if (enc) {
        strlcpy(enc, p.encabezados, len_enc);
    }
    int codigo = -1;
    sscanf(p.encabezados, "HTTP/1.%*d %d", &codigo);
    return codigo;
}

static void guardar_byte(char c, void *ctx)
{
    if (s_len + 1 < TAM_RESP) {
        s_resp[s_len++] = c;
        s_resp[s_len] = '\0';
    }
}

static int http(const char *metodo, const char *ruta)
{
    s_len = 0;
    s_resp[0] = '\0';
    return http_cb(metodo, ruta, guardar_byte, NULL, NULL, 0);
}

/* ---------- Utilidades de prueba ---------- */

static void verificar(bool cond, const char *nombre, const char *detalle)
{
    if (cond) {
        s_ok++;
        printf("AP OK    %s\n", nombre);
    } else {
        s_fallas++;
        printf("AP FALLA %s :: %.300s\n", nombre, detalle ? detalle : "");
    }
}

static bool respuesta_ok(void)
{
    return strstr(s_resp, "\"ok\":true") != NULL;
}

static double json_num(const char *clave)
{
    char patron[40];
    snprintf(patron, sizeof(patron), "\"%s\":", clave);
    const char *p = strstr(s_resp, patron);
    return p ? strtod(p + strlen(patron), NULL) : NAN;
}

static void leer_kg(double kg[3])
{
    http("GET", "/api/monitor");
    const char *p = strstr(s_resp, "\"kg\":[");
    for (int i = 0; i < 3; i++) {
        kg[i] = NAN;
    }
    if (!p) {
        return;
    }
    p += 6;
    for (int i = 0; i < 3; i++) {
        char *fin;
        kg[i] = strtod(p, &fin);
        p = fin + 1;
    }
}

static bool cerca(double a, double b, double tol)
{
    return fabs(a - b) <= tol;
}

/* El escenario de Wokwi espera exactamente este texto para mover la celda. */
static void pedir_peso(const char *celda, int kg)
{
    s_paso++;
    printf("AP> PASO %d PESO %s %d\n", s_paso, celda, kg);
    vTaskDelay(pdMS_TO_TICKS(ESPERA_PESO_MS));
}

static void esperar(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

/* ---------- Análisis del CSV descargado ---------- */

typedef struct {
    char linea[TAM_LINEA];
    size_t n;
    bool encabezado_ok;
    uint32_t lineas;
    long t_anterior;
    long t_ultimo;
    uint32_t no_monotonas;
    uint32_t inconsistentes;     /* total != suma o empuje != total*g */
    uint32_t intermedios;        /* C2 fuera de los niveles esperados */
    char previa[TAM_LINEA];
    char transicion[2][TAM_LINEA];
    int n_transicion;
    bool en_transicion;
    char ultima[TAM_LINEA];
} analisis_t;

static void analizar_linea(analisis_t *a)
{
    if (!a->encabezado_ok && a->lineas == 0 && a->t_anterior == 0 && strchr(a->linea, 'T')) {
        a->encabezado_ok = strcmp(a->linea, "Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N") == 0;
        a->t_anterior = -1;
        return;
    }
    long t;
    double c1, c2, c3, total, empuje;
    if (sscanf(a->linea, "%ld,%lf,%lf,%lf,%lf,%lf", &t, &c1, &c2, &c3, &total, &empuje) != 6) {
        a->inconsistentes++;
        return;
    }
    a->lineas++;
    if (t <= a->t_anterior) {
        a->no_monotonas++;
    }
    a->t_anterior = a->t_ultimo = t;
    if (!cerca(total, c1 + c2 + c3, 0.003) || !cerca(empuje, total * 9.80665, 0.02)) {
        a->inconsistentes++;
    }
    if (!cerca(c2, 10.0, 0.1) && !cerca(c2, 30.0, 0.1)) {
        a->intermedios++;
    }
    /* Guarda las 2 primeras líneas tras el salto de C2 de 10 a 30 kg */
    if (c2 > 20.0 && a->n_transicion == 0 && !a->en_transicion) {
        a->en_transicion = true;
    }
    if (a->en_transicion && a->n_transicion < 2) {
        strlcpy(a->transicion[a->n_transicion++], a->linea, TAM_LINEA);
    }
    if (!a->en_transicion) {
        strlcpy(a->previa, a->linea, TAM_LINEA);
    }
    strlcpy(a->ultima, a->linea, TAM_LINEA);
}

static void byte_csv(char c, void *ctx)
{
    analisis_t *a = ctx;
    if (c == '\n') {
        a->linea[a->n] = '\0';
        analizar_linea(a);
        a->n = 0;
    } else if (a->n + 1 < TAM_LINEA) {
        a->linea[a->n++] = c;
    }
}

/* ---------- Secuencia de pruebas ---------- */

static void tarea_autoprueba(void *arg)
{
    for (int i = 0; i < 300 && wifi_ap_clientes() == 0; i++) {
        esperar(100);
    }
    esperar(1000);
    printf("AUTOPRUEBA INICIO\n");

    char ruta[96], detalle[200];
    double kg[3];
    int c;

    /* 1. Interfaz y estado */
    c = http("GET", "/");
    verificar(c == 200 && strstr(s_resp, "Banco de Empuje"), "GET / entrega la interfaz", s_resp);
    c = http("GET", "/api/estado");
    verificar(c == 200 && strstr(s_resp, "\"flash_ok\":true"), "GET /api/estado con flash disponible", s_resp);
    printf("AP INFO estado: %s\n", s_resp);

    c = http("GET", "/api/monitor");
    verificar(c == 200 && strstr(s_resp, "\"en_linea\":[true,true,true]"), "las 3 celdas en linea", s_resp);
    const double hz = json_num("hz");
    printf("AP INFO frecuencia de muestreo: %.1f Hz\n", hz);
    verificar(hz > 1.0, "frecuencia de muestreo > 1 Hz", s_resp);
    leer_kg(kg);
    verificar(cerca(kg[0], 0, 0.01) && cerca(kg[1], 0, 0.01) && cerca(kg[2], 0, 0.01),
              "sin carga marca 0 kg (tara al arrancar)", s_resp);

    /* 2. Calibración de las 3 celdas con 10 kg */
    static const char *const CELDAS[] = { "c1", "c2", "c3" };
    for (int i = 0; i < 3; i++) {
        pedir_peso(CELDAS[i], 10);
        snprintf(ruta, sizeof(ruta), "/api/calibrar?celda=%d&peso=10", i + 1);
        c = http("POST", ruta);
        snprintf(detalle, sizeof(detalle), "calibrar C%d con 10 kg", i + 1);
        verificar(c == 200 && respuesta_ok(), detalle, s_resp);
        esperar(1000);
        leer_kg(kg);
        snprintf(detalle, sizeof(detalle), "C%d marca 10 kg tras calibrar", i + 1);
        verificar(cerca(kg[i], 10, 0.05), detalle, s_resp);
    }
    http("GET", "/api/monitor");
    verificar(cerca(json_num("total"), 30, 0.1) && cerca(json_num("empuje"), 294.2, 1),
              "total 30 kg y empuje 294.2 N", s_resp);

    /* 3. Tara con carga y sin carga */
    c = http("POST", "/api/tarar?celda=3");
    verificar(c == 200 && respuesta_ok(), "tarar C3 con 10 kg encima", s_resp);
    esperar(1000);
    leer_kg(kg);
    verificar(cerca(kg[2], 0, 0.05), "C3 marca 0 tras tarar con carga", s_resp);
    pedir_peso("c3", 0);
    leer_kg(kg);
    verificar(cerca(kg[2], -10, 0.05), "C3 marca -10 al quitar la carga tarada", s_resp);
    c = http("POST", "/api/tarar?celda=3");
    esperar(1000);
    leer_kg(kg);
    verificar(c == 200 && cerca(kg[2], 0, 0.05), "C3 vuelve a 0 tras tarar sin carga", s_resp);

    /* 4. Validaciones de calibración */
    c = http("POST", "/api/calibrar?celda=4&peso=1");
    verificar(c == 400 && !respuesta_ok(), "rechaza celda 4", s_resp);
    c = http("POST", "/api/calibrar?celda=1&peso=-2");
    verificar(c == 400 && !respuesta_ok(), "rechaza peso negativo", s_resp);
    c = http("POST", "/api/calibrar?celda=3&peso=1");
    verificar(c == 400 && strstr(s_resp, "casi no cambio"), "rechaza calibrar sin peso colocado", s_resp);
    leer_kg(kg);
    verificar(cerca(kg[2], 0, 0.05), "la calibracion rechazada no altera C3", s_resp);

    /* 5. Ensayo con un salto de carga */
    c = http("POST", "/api/ensayo/iniciar?nombre=sim%20test");
    verificar(c == 200 && strstr(s_resp, "E001_sim_test.csv"), "iniciar ensayo E001_sim_test.csv", s_resp);
    c = http("POST", "/api/ensayo/iniciar");
    verificar(c == 400 && strstr(s_resp, "Ya hay"), "rechaza un segundo inicio", s_resp);
    c = http("GET", "/api/descargar?archivo=E001_sim_test.csv");
    verificar(c == 400, "no descarga el ensayo en curso", s_resp);
    c = http("POST", "/api/borrar?archivo=E001_sim_test.csv");
    verificar(c == 400, "no borra el ensayo en curso", s_resp);
    http("GET", "/api/monitor");
    verificar(strstr(s_resp, "\"grabando\":true") != NULL, "monitor indica grabando", s_resp);
    esperar(2000);
    pedir_peso("c2", 30);
    esperar(1000);
    c = http("POST", "/api/ensayo/detener");
    verificar(c == 200 && respuesta_ok(), "detener ensayo", s_resp);
    printf("AP INFO resumen: %s\n", s_resp);

    /* 6. Lista y descarga del CSV */
    c = http("GET", "/api/ensayos");
    verificar(c == 200 && strstr(s_resp, "\"nombre\":\"E001_sim_test.csv\""), "el ensayo aparece en la lista", s_resp);

    static analisis_t a;
    memset(&a, 0, sizeof(a));
    char enc[512];
    c = http_cb("GET", "/api/descargar?archivo=E001_sim_test.csv", byte_csv, &a, enc, sizeof(enc));
    verificar(c == 200 && strstr(enc, "attachment; filename=\"E001_sim_test.csv\""), "descarga con nombre de archivo", enc);
    verificar(a.encabezado_ok, "encabezado del CSV compatible con el formato anterior", NULL);
    snprintf(detalle, sizeof(detalle), "%lu lineas", (unsigned long)a.lineas);
    verificar(a.lineas > 10, "el CSV tiene datos", detalle);
    snprintf(detalle, sizeof(detalle), "%lu tiempos no crecientes", (unsigned long)a.no_monotonas);
    verificar(a.no_monotonas == 0, "Tiempo_ms siempre creciente", detalle);
    snprintf(detalle, sizeof(detalle), "%lu lineas inconsistentes", (unsigned long)a.inconsistentes);
    verificar(a.inconsistentes == 0, "Total = C1+C2+C3 y Empuje = Total*g en todas las lineas", detalle);
    snprintf(detalle, sizeof(detalle), "%lu valores intermedios de C2", (unsigned long)a.intermedios);
    verificar(a.intermedios == 0, "sin picos ni valores corruptos en C2", detalle);
    verificar(a.n_transicion > 0 && strstr(a.ultima, ",30.000,"), "el salto de 10 a 30 kg quedo registrado", a.ultima);
    printf("AP INFO csv: %lu lineas en %.1f s (%.1f muestras/s)\n", (unsigned long)a.lineas,
           a.t_ultimo / 1000.0, a.t_ultimo > 0 ? a.lineas * 1000.0 / a.t_ultimo : 0.0);
    printf("AP INFO antes del salto: %s\n", a.previa);
    for (int i = 0; i < a.n_transicion; i++) {
        printf("AP INFO tras el salto %d: %s\n", i + 1, a.transicion[i]);
    }
    printf("AP INFO ultima linea: %s\n", a.ultima);

    /* 7. Segundo ensayo sin nombre */
    c = http("POST", "/api/ensayo/iniciar");
    verificar(c == 200 && strstr(s_resp, "E002.csv"), "segundo ensayo se llama E002.csv", s_resp);
    esperar(1000);
    c = http("POST", "/api/ensayo/detener");
    verificar(c == 200 && respuesta_ok(), "detener segundo ensayo", s_resp);
    c = http("POST", "/api/ensayo/detener");
    verificar(c == 400, "detener sin ensayo en curso responde error", s_resp);

    /* 8. Seguridad de rutas y borrado */
    c = http("GET", "/api/descargar?archivo=..%2Fnvs");
    verificar(c == 400, "rechaza rutas con ..", s_resp);
    c = http("GET", "/api/descargar?archivo=no_existe.csv");
    verificar(c == 400, "archivo inexistente responde error", s_resp);
    c = http("POST", "/api/borrar?archivo=E001_sim_test.csv");
    verificar(c == 200 && respuesta_ok(), "borrar E001_sim_test.csv", s_resp);
    c = http("GET", "/api/ensayos");
    verificar(c == 200 && !strstr(s_resp, "E001_sim_test") && strstr(s_resp, "E002.csv"),
              "la lista ya no incluye el borrado", s_resp);
    c = http("GET", "/no/existe");
    verificar(c == 302, "ruta desconocida redirige a la interfaz", NULL);

    printf("AUTOPRUEBA RESULTADO: %d OK, %d FALLAS\n", s_ok, s_fallas);
    printf("AUTOPRUEBA FIN\n");
    vTaskDelete(NULL);
}

void autoprueba_iniciar(void)
{
    xTaskCreate(tarea_autoprueba, "autoprueba", 8192, NULL, 3, NULL);
}
