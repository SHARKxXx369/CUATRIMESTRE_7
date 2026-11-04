#include "celdas.h"

#include <math.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include "hx711.h"

static const char *TAG = "celdas";

#define G_ESTANDAR          9.80665f
#define MASCARA_TODAS       ((1u << CELDAS_NUM) - 1)
#define FALLAS_PARA_CAIDA   3       /* timeouts seguidos para dejar de esperar a una celda */
#define CRUDO_MINIMO_CALIB  1000    /* cambio mínimo (cuentas ADC) para aceptar una calibración */
#define NVS_ESPACIO         "calib" /* mismo espacio y claves que usaba el firmware Arduino */

#define TAREA_PILA          4096
#define TAREA_PRIORIDAD     6
#define TAREA_NUCLEO        1       /* el Wi-Fi corre en el núcleo 0 */

static const char *const NVS_CLAVES[CELDAS_NUM] = { "f1", "f2", "f3" };

static const float FACTORES_DEFECTO[CELDAS_NUM] = {
    CONFIG_BANCO_FACTOR_C1_X100 / 100.0f,
    CONFIG_BANCO_FACTOR_C2_X100 / 100.0f,
    CONFIG_BANCO_FACTOR_C3_X100 / 100.0f,
};

static const hx711_bus_t s_bus = {
    .pin_sck  = { CONFIG_BANCO_PIN_SCK_C1,  CONFIG_BANCO_PIN_SCK_C2,  CONFIG_BANCO_PIN_SCK_C3 },
    .pin_dout = { CONFIG_BANCO_PIN_DOUT_C1, CONFIG_BANCO_PIN_DOUT_C2, CONFIG_BANCO_PIN_DOUT_C3 },
    .num_canales = CELDAS_NUM,
};

/* ---------- Comandos hacia la tarea de muestreo ---------- */

typedef enum { CMD_TARAR, CMD_CALIBRAR } tipo_comando_t;

typedef struct {
    tipo_comando_t tipo;
    int celda;                  /* 0 = todas (solo tarar) */
    float peso_kg;
    SemaphoreHandle_t hecho;
    esp_err_t resultado;
    float factor;
} comando_t;

/* ---------- Filtro anti-picos ---------- */

/*
 * Un salto mayor a BANCO_FILTRO_SALTO_MAX_G se descarta como pico aislado,
 * pero si la siguiente lectura confirma el nuevo nivel se acepta. Así un
 * cambio real y brusco (arranque del motor) no queda bloqueado para siempre.
 */
typedef struct {
    float ultimo;
    float candidato;
    bool hay_candidato;
    bool iniciado;
} filtro_t;

static float filtrar(filtro_t *f, float x)
{
    const float salto = CONFIG_BANCO_FILTRO_SALTO_MAX_G / 1000.0f;

    if (salto <= 0.0f || !f->iniciado || fabsf(x - f->ultimo) <= salto ||
        (f->hay_candidato && fabsf(x - f->candidato) <= salto)) {
        f->ultimo = x;
        f->hay_candidato = false;
        f->iniciado = true;
        return x;
    }
    f->candidato = x;
    f->hay_candidato = true;
    return f->ultimo;
}

/* ---------- Estado ---------- */

static QueueHandle_t s_cola_cmd;
static SemaphoreHandle_t s_mutex;           /* protege lo marcado abajo */
static celdas_lectura_t s_lectura;          /* s_mutex */
static float s_factor[CELDAS_NUM];          /* s_mutex; solo la tarea escribe */
static uint32_t s_cortes[CELDAS_NUM];       /* s_mutex */
static int32_t s_offset[CELDAS_NUM];        /* exclusivo de la tarea */
static filtro_t s_filtro[CELDAS_NUM];       /* exclusivo de la tarea */
static celdas_cb_muestra_t s_cb;

static void cargar_factores(void)
{
    nvs_handle_t h;
    const bool abierto = nvs_open(NVS_ESPACIO, NVS_READONLY, &h) == ESP_OK;

    for (int i = 0; i < CELDAS_NUM; i++) {
        float f = 0.0f;
        size_t len = sizeof(f);
        if (!abierto || nvs_get_blob(h, NVS_CLAVES[i], &f, &len) != ESP_OK ||
            len != sizeof(f) || !isfinite(f) || fabsf(f) < 1.0f) {
            f = FACTORES_DEFECTO[i];
        }
        s_factor[i] = f;
        ESP_LOGI(TAG, "Factor C%d: %.2f", i + 1, f);
    }
    if (abierto) {
        nvs_close(h);
    }
}

static esp_err_t guardar_factor(int i, float f)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_ESPACIO, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_set_blob(h, NVS_CLAVES[i], &f, sizeof(f));
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    }
    return err;
}

/*
 * Espera hasta que todos los canales de "esperados" tengan dato listo, o
 * hasta el timeout. Si no se espera a ninguno, regresa en cuanto haya alguno.
 * Devuelve la máscara de canales listos.
 */
static uint32_t esperar_datos(uint32_t esperados)
{
    const int64_t limite = esp_timer_get_time() + CONFIG_BANCO_HX711_TIMEOUT_MS * 1000LL;

    for (;;) {
        const uint32_t listos = hx711_canales_listos(&s_bus);
        const bool completo = esperados ? (listos & esperados) == esperados : listos != 0;
        if (completo || esp_timer_get_time() >= limite) {
            return listos;
        }
        vTaskDelay(1);
    }
}

/* Promedia n lecturas crudas de los canales de la máscara. */
static esp_err_t promediar_crudo(uint32_t mascara, int n, double promedio[])
{
    int64_t suma[CELDAS_NUM] = {0};
    int cuenta[CELDAS_NUM] = {0};
    int32_t crudo[CELDAS_NUM];

    for (int k = 0; k < n; k++) {
        const uint32_t listos = esperar_datos(mascara) & mascara;
        if (listos) {
            hx711_leer(&s_bus, listos, crudo);
            for (int i = 0; i < CELDAS_NUM; i++) {
                if (listos & (1u << i)) {
                    suma[i] += crudo[i];
                    cuenta[i]++;
                }
            }
        }
        vTaskDelay(1);
    }
    for (int i = 0; i < CELDAS_NUM; i++) {
        if (mascara & (1u << i)) {
            if (cuenta[i] == 0) {
                return ESP_ERR_TIMEOUT;
            }
            promedio[i] = (double)suma[i] / cuenta[i];
        }
    }
    return ESP_OK;
}

static void atender_comando(comando_t *cmd)
{
    const uint32_t mascara = cmd->celda == 0 ? MASCARA_TODAS : 1u << (cmd->celda - 1);
    double promedio[CELDAS_NUM];
    esp_err_t err = promediar_crudo(mascara, CONFIG_BANCO_MUESTRAS_PROMEDIO, promedio);

    if (err == ESP_OK && cmd->tipo == CMD_TARAR) {
        for (int i = 0; i < CELDAS_NUM; i++) {
            if (mascara & (1u << i)) {
                s_offset[i] = (int32_t)lround(promedio[i]);
                s_filtro[i].iniciado = false;
            }
        }
    } else if (err == ESP_OK && cmd->tipo == CMD_CALIBRAR) {
        const int i = cmd->celda - 1;
        const double delta = promedio[i] - s_offset[i];
        if (fabs(delta) < CRUDO_MINIMO_CALIB) {
            err = ESP_ERR_INVALID_STATE;
        } else {
            const float factor = (float)(delta / cmd->peso_kg);
            xSemaphoreTake(s_mutex, portMAX_DELAY);
            s_factor[i] = factor;
            xSemaphoreGive(s_mutex);
            s_filtro[i].iniciado = false;
            cmd->factor = factor;
            if (guardar_factor(i, factor) != ESP_OK) {
                ESP_LOGW(TAG, "No se pudo guardar el factor de C%d en NVS", i + 1);
            }
            ESP_LOGI(TAG, "C%d calibrada: factor %.2f", i + 1, factor);
        }
    }

    cmd->resultado = err;
    xSemaphoreGive(cmd->hecho);
}

static void tarea_muestreo(void *arg)
{
    float kg[CELDAS_NUM] = {0};
    int32_t crudo[CELDAS_NUM];
    uint8_t fallas[CELDAS_NUM] = {0};
    bool en_corte[CELDAS_NUM] = {false};
    uint32_t caidas = 0;            /* celdas a las que ya no se espera */

    int64_t ultima_fresca[CELDAS_NUM];
    const int64_t arranque = esp_timer_get_time();
    for (int i = 0; i < CELDAS_NUM; i++) {
        ultima_fresca[i] = arranque;
    }

    int64_t inicio_ventana = arranque;
    uint32_t lecturas_ventana = 0;
    float frecuencia = 0.0f;

    for (;;) {
        comando_t *cmd;
        if (xQueueReceive(s_cola_cmd, &cmd, 0) == pdTRUE) {
            atender_comando(cmd);
        }

        const uint32_t esperados = MASCARA_TODAS & ~caidas;
        const uint32_t listos = esperar_datos(esperados);
        const int64_t ahora = esp_timer_get_time();

        if (listos) {
            hx711_leer(&s_bus, listos, crudo);
            lecturas_ventana++;
        }

        uint32_t nuevos_cortes = 0;
        bool en_linea[CELDAS_NUM];
        for (int i = 0; i < CELDAS_NUM; i++) {
            const uint32_t bit = 1u << i;
            if (listos & bit) {
                kg[i] = filtrar(&s_filtro[i], (float)(crudo[i] - s_offset[i]) / s_factor[i]);
                ultima_fresca[i] = ahora;
                fallas[i] = 0;
                caidas &= ~bit;
            } else if ((esperados & bit) && ++fallas[i] >= FALLAS_PARA_CAIDA) {
                caidas |= bit;
            }

            en_linea[i] = (ahora - ultima_fresca[i]) < CONFIG_BANCO_UMBRAL_CORTE_MS * 1000LL;
            if (!en_linea[i] && !en_corte[i]) {
                nuevos_cortes |= bit;
                ESP_LOGW(TAG, "C%d sin datos (revisa el cableado)", i + 1);
            }
            en_corte[i] = !en_linea[i];
        }

        if (ahora - inicio_ventana >= 1000000) {
            frecuencia = lecturas_ventana * 1e6f / (float)(ahora - inicio_ventana);
            lecturas_ventana = 0;
            inicio_ventana = ahora;
        }

        const float total = kg[0] + kg[1] + kg[2];

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        memcpy(s_lectura.kg, kg, sizeof(kg));
        memcpy(s_lectura.en_linea, en_linea, sizeof(en_linea));
        s_lectura.total_kg = total;
        s_lectura.empuje_n = total * G_ESTANDAR;
        s_lectura.frecuencia_hz = frecuencia;
        for (int i = 0; i < CELDAS_NUM; i++) {
            if (nuevos_cortes & (1u << i)) {
                s_cortes[i]++;
            }
        }
        xSemaphoreGive(s_mutex);

        if (listos && s_cb) {
            celdas_muestra_t m = {
                .t_ms = (uint32_t)(ahora / 1000),
                .total_kg = total,
                .empuje_n = total * G_ESTANDAR,
                .validas = (uint8_t)listos,
            };
            memcpy(m.kg, kg, sizeof(kg));
            s_cb(&m);
        }

        /* Cede el CPU aunque un DOUT quede pegado en bajo (corto a GND). */
        if (listos) {
            vTaskDelay(1);
        }
    }
}

/* ---------- API pública ---------- */

esp_err_t celdas_iniciar(celdas_cb_muestra_t cb)
{
    esp_err_t err = hx711_iniciar(&s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Pines de HX711 inválidos: %s", esp_err_to_name(err));
        return err;
    }

    s_cb = cb;
    s_mutex = xSemaphoreCreateMutex();
    s_cola_cmd = xQueueCreate(4, sizeof(comando_t *));
    if (!s_mutex || !s_cola_cmd) {
        return ESP_ERR_NO_MEM;
    }
    cargar_factores();

    if (xTaskCreatePinnedToCore(tarea_muestreo, "muestreo", TAREA_PILA, NULL,
                                TAREA_PRIORIDAD, NULL, TAREA_NUCLEO) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    /* Igual que el firmware Arduino: tara al encender (sin carga). */
    err = celdas_tarar(0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Tara inicial incompleta: alguna celda no responde");
    }
    return ESP_OK;
}

void celdas_obtener_lectura(celdas_lectura_t *lectura)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *lectura = s_lectura;
    xSemaphoreGive(s_mutex);
}

void celdas_obtener_factores(float factores[CELDAS_NUM])
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    memcpy(factores, s_factor, sizeof(s_factor));
    xSemaphoreGive(s_mutex);
}

void celdas_obtener_cortes(uint32_t cortes[CELDAS_NUM])
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    memcpy(cortes, s_cortes, sizeof(s_cortes));
    xSemaphoreGive(s_mutex);
}

void celdas_reiniciar_cortes(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    memset(s_cortes, 0, sizeof(s_cortes));
    xSemaphoreGive(s_mutex);
}

/*
 * Entrega el comando a la tarea de muestreo y espera el resultado. La espera
 * está acotada: la tarea tarda como máximo MUESTRAS_PROMEDIO * TIMEOUT.
 */
static esp_err_t ejecutar(comando_t *cmd)
{
    StaticSemaphore_t buffer;
    cmd->hecho = xSemaphoreCreateBinaryStatic(&buffer);
    if (xQueueSend(s_cola_cmd, &cmd, pdMS_TO_TICKS(2000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    xSemaphoreTake(cmd->hecho, portMAX_DELAY);
    return cmd->resultado;
}

esp_err_t celdas_tarar(int celda)
{
    if (celda < 0 || celda > CELDAS_NUM) {
        return ESP_ERR_INVALID_ARG;
    }
    comando_t cmd = { .tipo = CMD_TARAR, .celda = celda };
    return ejecutar(&cmd);
}

esp_err_t celdas_calibrar(int celda, float peso_kg, float *factor_nuevo)
{
    if (celda < 1 || celda > CELDAS_NUM || !(peso_kg > 0.0f) || peso_kg > 1000.0f) {
        return ESP_ERR_INVALID_ARG;
    }
    comando_t cmd = { .tipo = CMD_CALIBRAR, .celda = celda, .peso_kg = peso_kg };
    esp_err_t err = ejecutar(&cmd);
    if (err == ESP_OK && factor_nuevo) {
        *factor_nuevo = cmd.factor;
    }
    return err;
}
