# Componente ESP-IDF con el núcleo del banco (C puro, sin dependencias).
idf_component_register(SRCS "banco_core.c" "bme280.c" INCLUDE_DIRS ".")
