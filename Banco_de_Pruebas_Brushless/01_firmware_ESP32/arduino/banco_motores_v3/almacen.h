// almacen.h — archivos en LittleFS y configuración en NVS (Preferences).
#pragma once
#include "banco_core.h"

extern const banco_hooks_t ALMACEN_HOOKS;   // hooks para banco_init
extern bool almacen_fs_ok;
bool almacen_init();                         // monta LittleFS y abre NVS
void almacen_cargar_cfg(banco_cfg_t *cfg);
const char *almacen_ruta(int id);
