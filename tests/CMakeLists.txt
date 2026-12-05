# Pruebas de consola de Serializador y ArchivoCSV (Persona 5).
# Usan MOCKS minimos de Celda/HojaCalculo/LibroTrabajo (carpeta mocks/), asi que
# funcionan aunque los modulos reales todavia no existan. Para correrlas:
#   cmake -S tests -B build-tests [-DSANITIZAR=ON] && cmake --build build-tests
#   ./build-tests/pruebas_archivos
cmake_minimum_required(VERSION 3.16)
project(PruebasArchivos LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)

add_executable(pruebas_archivos
    test_archivos.cpp
    mocks/PilaHistorial.cpp
    mocks/Celda.cpp
    mocks/HojaCalculo.cpp
    mocks/LibroTrabajo.cpp
    ${SRC}/LibroTrabajo.h
    ${SRC}/Serializador.cpp
    ${SRC}/ArchivoCSV.cpp
    ${SRC}/RutaArchivo.cpp)

target_include_directories(pruebas_archivos PRIVATE ${SRC})
target_link_libraries(pruebas_archivos PRIVATE Qt6::Core)
target_compile_options(pruebas_archivos PRIVATE -Wall -Wextra)

option(SANITIZAR "Compilar con AddressSanitizer + UBSan (detecta fugas)" OFF)
if(SANITIZAR)
    target_compile_options(pruebas_archivos PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(pruebas_archivos PRIVATE -fsanitize=address,undefined)
endif()

# ---- Prueba de humo de Qt Charts (solo si el modulo esta instalado) ------
find_package(Qt6 QUIET COMPONENTS Widgets Charts)
if(Qt6Charts_FOUND AND Qt6Widgets_FOUND)
    add_executable(pruebas_grafico
        test_grafico.cpp
        mocks/Coordenadas.cpp
        mocks/Celda.cpp
        mocks/HojaCalculo.cpp
        mocks/LibroTrabajo.cpp
        ${SRC}/LibroTrabajo.h
        ${SRC}/GraficoEstadistico.h
        ${SRC}/GraficoEstadistico.cpp)
    target_include_directories(pruebas_grafico PRIVATE ${SRC})
    target_link_libraries(pruebas_grafico PRIVATE Qt6::Widgets Qt6::Charts)
    target_compile_options(pruebas_grafico PRIVATE -Wall -Wextra)
    if(SANITIZAR)
        target_compile_options(pruebas_grafico PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(pruebas_grafico PRIVATE -fsanitize=address,undefined)
    endif()
endif()
