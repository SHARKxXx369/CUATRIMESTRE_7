// almacen.h — CSV en SPIFFS y configuración en NVS.
#pragma once
#include "banco_core.h"

extern const banco_hooks_t ALMACEN_HOOKS;
extern bool almacen_fs_ok;
void almacen_init(void);                 // NVS + SPIFFS
void almacen_cargar_cfg(banco_cfg_t *c);
const char *almacen_ruta(int id);
