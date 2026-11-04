#include "registro.h"

#include <ctype.h>
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"

static const char *TAG = "registro";

#define BASE                "/datos"
#define PARTICION           "datos"
#define ENCABEZADO          "Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N\n"
#define MAX_NOMBRE_USUARIO  24
#define MAX_RUTA            (sizeof(BASE) + REGISTRO_MAX_NOMBRE + 1)

#define TAM_COLA            512     /* ~6 s de margen a 80 muestras/s */
#define ERRORES_PARA_ABORTAR 5
#define CHEQUEO_ESPACIO_US  2000000

#define NVS_ESPACIO         "registro"
#define NVS_SIGUIENTE       "siguiente"

#define TAREA_PILA          4096
#define TAREA_PRIORIDAD     4
#define TAREA_NUCLEO        0

typedef enum { MSG_MUESTRA, MSG_ABRIR, MSG_CERRAR } tipo_mensaje_t;

typedef struct {
    tipo_mensaje_t tipo;
    celdas_muestra_t muestra;       /* MSG_MUESTRA */
    SemaphoreHandle_t hecho;        /* MSG_ABRIR / MSG_CERRAR */
    esp_err_t *resultado;
} mensaje_t;

static bool s_montado;
static QueueHandle_t s_cola;
static SemaphoreHandle_t s_mutex_api;   /* serializa iniciar/detener/borrar */
static SemaphoreHandle_t s_mutex;       /* protege s_estado y el aviso */
static registro_estado_t s_estado;
static volatile bool s_grabando;        /* copia rápida para la tarea de muestreo */
static uint32_t s_inicio_ms;
static char s_ruta[MAX_RUTA];           /* archivo a abrir (bajo s_mutex_api) */
static char s_aviso[256];
static uint32_t s_aviso_id;

/* ---------- Utilidades ---------- */

static void publicar_aviso(const char *texto)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    strlcpy(s_aviso, texto, sizeof(s_aviso));
    s_aviso_id++;
    xSemaphoreGive(s_mutex);
    ESP_LOGW(TAG, "%s", texto);
}

static size_t espacio_libre(void)
{
    size_t total = 0, usado = 0;
    if (esp_littlefs_info(PARTICION, &total, &usado) != ESP_OK) {
        return 0;
    }
    return total > usado ? total - usado : 0;
}

/* Solo nombres simples de CSV: evita rutas como "../nvs" desde la web. */
static bool nombre_valido(const char *nombre)
{
    const size_t len = strlen(nombre);
    if (len < 5 || len >= REGISTRO_MAX_NOMBRE || strcmp(nombre + len - 4, ".csv") != 0) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        const char c = nombre[i];
        if (!isalnum((unsigned char)c) && c != '_' && c != '-' && c != '.') {
            return false;
        }
    }
    return strstr(nombre, "..") == NULL;
}

static void limpiar_nombre(const char *entrada, char *salida, size_t len)
{
    size_t n = 0;
    for (; entrada && *entrada && n + 1 < len && n < MAX_NOMBRE_USUARIO; entrada++) {
        const char c = *entrada;
        if (isalnum((unsigned char)c) || c == '-' || c == '_') {
            salida[n++] = c;
        } else if (c == ' ' || c == '.') {
            salida[n++] = '_';
        }
    }
    salida[n] = '\0';
}

static bool es_archivo_activo(const char *nombre)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    const bool activo = s_estado.grabando && strcmp(s_estado.archivo, nombre) == 0;
    xSemaphoreGive(s_mutex);
    return activo;
}

/* ---------- Tarea escritora ---------- */

static void cerrar(FILE **f)
{
    if (*f) {
        fflush(*f);
        fsync(fileno(*f));
        fclose(*f);
        *f = NULL;
    }
}

static void detener_por_error(FILE **f, const char *aviso)
{
    s_grabando = false;
    cerrar(f);
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_estado.grabando = false;
    xSemaphoreGive(s_mutex);
    publicar_aviso(aviso);
}

static void escribir_muestra(FILE **f, const celdas_muestra_t *m, int *errores)
{
    if (*f == NULL || m->t_ms < s_inicio_ms) {
        return;
    }
    const uint32_t t = m->t_ms - s_inicio_ms;
    const int n = fprintf(*f, "%lu,%.3f,%.3f,%.3f,%.3f,%.2f\n", (unsigned long)t,
                          m->kg[0], m->kg[1], m->kg[2], m->total_kg, m->empuje_n);
    if (n > 0) {
        *errores = 0;
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_estado.muestras++;
        s_estado.duracion_ms = t;
        xSemaphoreGive(s_mutex);
        return;
    }

    ESP_LOGE(TAG, "Fallo de escritura #%d, libres: %u bytes", *errores + 1, (unsigned)espacio_libre());
    if (++(*errores) >= ERRORES_PARA_ABORTAR) {
        detener_por_error(f, espacio_libre() < 4096
            ? "La grabacion se detuvo: la memoria flash se lleno. Descarga y borra ensayos viejos."
            : "La grabacion se detuvo por fallos repetidos al escribir en flash. Revisa el monitor serie.");
    }
}

static void tarea_escritura(void *arg)
{
    FILE *f = NULL;
    mensaje_t msg;
    int errores = 0;
    int64_t ultimo_sync = 0;
    int64_t ultimo_chequeo = 0;

    for (;;) {
        xQueueReceive(s_cola, &msg, portMAX_DELAY);

        switch (msg.tipo) {
        case MSG_ABRIR:
            cerrar(&f);
            f = fopen(s_ruta, "w");
            if (f && fputs(ENCABEZADO, f) >= 0 && fflush(f) == 0) {
                *msg.resultado = ESP_OK;
            } else {
                if (f) {
                    fclose(f);
                    f = NULL;
                    unlink(s_ruta);
                }
                *msg.resultado = ESP_FAIL;
            }
            errores = 0;
            ultimo_sync = ultimo_chequeo = esp_timer_get_time();
            xSemaphoreGive(msg.hecho);
            break;

        case MSG_CERRAR:
            cerrar(&f);
            *msg.resultado = ESP_OK;
            xSemaphoreGive(msg.hecho);
            break;

        case MSG_MUESTRA: {
            escribir_muestra(&f, &msg.muestra, &errores);
            if (f == NULL) {
                break;
            }
            const int64_t ahora = esp_timer_get_time();
            /* Guardado seguro periódico: ante un corte de energía se pierde
             * como máximo este intervalo, no el ensayo completo. */
            if (ahora - ultimo_sync >= CONFIG_BANCO_SYNC_MS * 1000LL) {
                fflush(f);
                fsync(fileno(f));
                ultimo_sync = ahora;
            }
            if (ahora - ultimo_chequeo >= CHEQUEO_ESPACIO_US) {
                ultimo_chequeo = ahora;
                if (espacio_libre() < CONFIG_BANCO_ESPACIO_MINIMO_KB * 1024u) {
                    detener_por_error(&f, "La grabacion se detuvo: la memoria flash esta casi llena. "
                                          "Lo grabado hasta ahora esta guardado; descargalo y borra ensayos viejos.");
                }
            }
            break;
        }
        }
    }
}

/* Envía un mensaje de control y espera a que la tarea lo procese. Como la
 * cola es FIFO, todas las muestras previas ya quedaron escritas. */
static esp_err_t enviar_control(tipo_mensaje_t tipo)
{
    StaticSemaphore_t buffer;
    esp_err_t resultado = ESP_FAIL;
    mensaje_t msg = {
        .tipo = tipo,
        .hecho = xSemaphoreCreateBinaryStatic(&buffer),
        .resultado = &resultado,
    };
    if (xQueueSend(s_cola, &msg, pdMS_TO_TICKS(5000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    xSemaphoreTake(msg.hecho, portMAX_DELAY);
    return resultado;
}

/* ---------- API pública ---------- */

esp_err_t registro_iniciar(void)
{
    s_mutex_api = xSemaphoreCreateMutex();
    s_mutex = xSemaphoreCreateMutex();
    s_cola = xQueueCreate(TAM_COLA, sizeof(mensaje_t));
    if (!s_mutex_api || !s_mutex || !s_cola) {
        return ESP_ERR_NO_MEM;
    }

    const esp_vfs_littlefs_conf_t conf = {
        .base_path = BASE,
        .partition_label = PARTICION,
        .format_if_mount_failed = true,
    };
    esp_err_t err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo montar LittleFS: %s", esp_err_to_name(err));
        return err;
    }
    s_montado = true;

    size_t total = 0, usado = 0;
    esp_littlefs_info(PARTICION, &total, &usado);
    ESP_LOGI(TAG, "Flash de datos: %u KB usados de %u KB", (unsigned)(usado / 1024), (unsigned)(total / 1024));

    if (xTaskCreatePinnedToCore(tarea_escritura, "escritura", TAREA_PILA, NULL,
                                TAREA_PRIORIDAD, NULL, TAREA_NUCLEO) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

bool registro_disponible(void)
{
    return s_montado;
}

esp_err_t registro_espacio(size_t *total, size_t *usado)
{
    if (!s_montado) {
        return ESP_ERR_INVALID_STATE;
    }
    return esp_littlefs_info(PARTICION, total, usado);
}

void registro_agregar_muestra(const celdas_muestra_t *muestra)
{
    if (!s_grabando) {
        return;
    }
    const mensaje_t msg = { .tipo = MSG_MUESTRA, .muestra = *muestra };
    if (xQueueSend(s_cola, &msg, 0) != pdTRUE) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_estado.descartadas++;
        xSemaphoreGive(s_mutex);
    }
}

/* Siguiente número de ensayo (persistente en NVS) y nombre libre. */
static void generar_nombre(const char *nombre_usuario, char *archivo)
{
    char limpio[MAX_NOMBRE_USUARIO + 1];
    limpiar_nombre(nombre_usuario, limpio, sizeof(limpio));

    uint32_t n = 1;
    nvs_handle_t h;
    const bool nvs_ok = nvs_open(NVS_ESPACIO, NVS_READWRITE, &h) == ESP_OK;
    if (nvs_ok) {
        nvs_get_u32(h, NVS_SIGUIENTE, &n);
    }

    struct stat st;
    do {
        snprintf(archivo, REGISTRO_MAX_NOMBRE, "E%03u%s%s.csv", (unsigned)(n % 100000),
                 limpio[0] ? "_" : "", limpio);
        snprintf(s_ruta, sizeof(s_ruta), BASE "/%s", archivo);
        n++;
    } while (stat(s_ruta, &st) == 0);

    if (nvs_ok) {
        nvs_set_u32(h, NVS_SIGUIENTE, n);
        nvs_commit(h);
        nvs_close(h);
    }
}

esp_err_t registro_iniciar_ensayo(const char *nombre)
{
    if (!s_montado) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    xSemaphoreTake(s_mutex_api, portMAX_DELAY);

    esp_err_t err = ESP_OK;
    char archivo[REGISTRO_MAX_NOMBRE];
    if (s_grabando) {
        err = ESP_ERR_INVALID_STATE;
    } else if (espacio_libre() < CONFIG_BANCO_ESPACIO_MINIMO_KB * 1024u) {
        err = ESP_ERR_NO_MEM;
    } else {
        generar_nombre(nombre, archivo);
        err = enviar_control(MSG_ABRIR);
    }

    if (err == ESP_OK) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        memset(&s_estado, 0, sizeof(s_estado));
        strlcpy(s_estado.archivo, archivo, sizeof(s_estado.archivo));
        s_estado.grabando = true;
        xSemaphoreGive(s_mutex);

        s_inicio_ms = (uint32_t)(esp_timer_get_time() / 1000);
        s_grabando = true;
        ESP_LOGI(TAG, "Ensayo iniciado: %s", archivo);
    }

    xSemaphoreGive(s_mutex_api);
    return err;
}

esp_err_t registro_detener_ensayo(registro_estado_t *estado)
{
    xSemaphoreTake(s_mutex_api, portMAX_DELAY);

    esp_err_t err = ESP_OK;
    if (!s_grabando) {
        err = ESP_ERR_INVALID_STATE;
    } else {
        s_grabando = false;
        err = enviar_control(MSG_CERRAR);
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        s_estado.grabando = false;
        xSemaphoreGive(s_mutex);
    }
    registro_obtener_estado(estado);

    xSemaphoreGive(s_mutex_api);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Ensayo detenido: %s, %lu muestras", estado->archivo, (unsigned long)estado->muestras);
    }
    return err;
}

void registro_obtener_estado(registro_estado_t *estado)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *estado = s_estado;
    xSemaphoreGive(s_mutex);
}

uint32_t registro_obtener_aviso(char *texto, size_t len)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    strlcpy(texto, s_aviso, len);
    const uint32_t id = s_aviso_id;
    xSemaphoreGive(s_mutex);
    return id;
}

esp_err_t registro_listar(registro_cb_archivo_t cb, void *ctx)
{
    if (!s_montado) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    DIR *dir = opendir(BASE);
    if (!dir) {
        return ESP_FAIL;
    }
    struct dirent *e;
    char ruta[sizeof(BASE) + 1 + sizeof(e->d_name)];
    while ((e = readdir(dir)) != NULL) {
        if (!nombre_valido(e->d_name)) {
            continue;
        }
        struct stat st;
        snprintf(ruta, sizeof(ruta), BASE "/%s", e->d_name);
        cb(e->d_name, stat(ruta, &st) == 0 ? (size_t)st.st_size : 0, ctx);
    }
    closedir(dir);
    return ESP_OK;
}

esp_err_t registro_borrar(const char *nombre)
{
    if (!s_montado) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (!nombre_valido(nombre)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(s_mutex_api, portMAX_DELAY);
    esp_err_t err = ESP_OK;
    char ruta[MAX_RUTA];
    snprintf(ruta, sizeof(ruta), BASE "/%s", nombre);
    if (es_archivo_activo(nombre)) {
        err = ESP_ERR_INVALID_STATE;
    } else if (unlink(ruta) != 0) {
        err = ESP_ERR_NOT_FOUND;
    }
    xSemaphoreGive(s_mutex_api);
    return err;
}

esp_err_t registro_abrir(const char *nombre, FILE **archivo)
{
    if (!s_montado) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (!nombre_valido(nombre)) {
        return ESP_ERR_INVALID_ARG;
    }
    if (es_archivo_activo(nombre)) {
        return ESP_ERR_INVALID_STATE;
    }
    char ruta[MAX_RUTA];
    snprintf(ruta, sizeof(ruta), BASE "/%s", nombre);
    *archivo = fopen(ruta, "r");
    return *archivo ? ESP_OK : ESP_ERR_NOT_FOUND;
}
