# Pruebas de INTEGRACION de la Persona 5 con los modulos REALES de todo el grupo
# (usa TODO src/ excepto main.cpp). Correrlas antes de cada merge a main:
#
#   cmake -S tests/integracion -B build-integracion -DSANITIZAR=ON
#   cmake --build build-integracion
#   QT_QPA_PLATFORM=offscreen ./build-integracion/pruebas_integracion      (Linux)
#   (en Windows basta ejecutar pruebas_integracion.exe)
#
# "bench_rendimiento" mide cuanto tardan cargar un libro lleno e importar un CSV grande.
cmake_minimum_required(VERSION 3.16)
project(PruebasIntegracion LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Charts)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
file(GLOB FUENTES      CONFIGURE_DEPENDS ${SRC}/*.cpp)
file(GLOB ENCABEZADOS  CONFIGURE_DEPENDS ${SRC}/*.h)
list(FILTER FUENTES EXCLUDE REGEX "main\\.cpp$")

# Un header con Q_OBJECT sin su .cpp no debe pasar por moc (rompe el enlace).
foreach(encabezado ${ENCABEZADOS})
    get_filename_component(base ${encabezado} NAME_WE)
    if(NOT EXISTS ${SRC}/${base}.cpp)
        set_source_files_properties(${encabezado} PROPERTIES SKIP_AUTOMOC ON)
    endif()
endforeach()

set(RECURSOS "")
if(EXISTS ${SRC}/recursos.qrc)
    set(RECURSOS ${SRC}/recursos.qrc)
endif()

option(SANITIZAR "Compilar con AddressSanitizer + UBSan (detecta fugas)" OFF)

foreach(objetivo pruebas_integracion bench_rendimiento)
    if(objetivo STREQUAL "pruebas_integracion")
        set(principal test_integracion.cpp)
    else()
        set(principal bench_rendimiento.cpp)
    endif()
    add_executable(${objetivo} ${principal} ${FUENTES} ${ENCABEZADOS} ${RECURSOS})
    target_include_directories(${objetivo} PRIVATE ${SRC})
    target_link_libraries(${objetivo} PRIVATE Qt6::Widgets Qt6::Charts)
    if(SANITIZAR)
        target_compile_options(${objetivo} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(${objetivo} PRIVATE -fsanitize=address,undefined)
    endif()
endforeach()
