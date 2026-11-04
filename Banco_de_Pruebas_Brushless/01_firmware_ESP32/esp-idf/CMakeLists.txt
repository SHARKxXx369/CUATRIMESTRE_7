cmake_minimum_required(VERSION 3.16)
# ../comun es el núcleo compartido con Arduino y SITL
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../comun")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(banco_motores_idf)
