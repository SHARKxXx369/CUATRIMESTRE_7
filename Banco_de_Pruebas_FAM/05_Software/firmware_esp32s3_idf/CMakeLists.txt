# Banco de pruebas de empuje - firmware ESP32-S3 (ESP-IDF)
cmake_minimum_required(VERSION 3.22)

# Versión que se muestra en la interfaz web y en el monitor serie
set(PROJECT_VER "1.0.0")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Compila solo los componentes que "main" declara en REQUIRES (más rápido)
idf_build_set_property(MINIMAL_BUILD ON)
project(banco_empuje)
