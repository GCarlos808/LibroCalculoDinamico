cmake_minimum_required(VERSION 3.16)
project(LibroCalculo VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Charts)

# Todos los .cpp y .h de src/ (el IDE los muestra TODOS) -----------------
file(GLOB PROYECTO_CPP CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
file(GLOB PROYECTO_H   CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.h)

# .cpp PENDIENTES
# Dependen de clases que aun no tienen .cpp (Celda, HojaCalculo, LibroTrabajo,
# Coordenadas...). Se MUESTRAN en el IDE pero NO se compilan, para que el
# proyecto siga enlazando. Cuando esas clases existan, borra la linea de aqui.
set(CPP_PENDIENTES
    ${CMAKE_SOURCE_DIR}/src/GraficoEstadistico.cpp
    ${CMAKE_SOURCE_DIR}/src/Serializador.cpp
    ${CMAKE_SOURCE_DIR}/src/ArchivoCSV.cpp
    ${CMAKE_SOURCE_DIR}/src/EvaluadorFormulas.cpp
    ${CMAKE_SOURCE_DIR}/src/LibroTrabajo.cpp
)

qt_add_executable(LibroCalculo
    ${PROYECTO_CPP}
    ${PROYECTO_H}
    ${CMAKE_SOURCE_DIR}/src/recursos.qrc)

set_source_files_properties(${CPP_PENDIENTES} PROPERTIES HEADER_FILE_ONLY TRUE)

# Un header con Q_OBJECT cuyo .cpp no existe (o esta pendiente) NO debe pasar
# por moc: si pasa, el enlace falla. Se salta solo, sin listar nada a mano.
foreach(encabezado ${PROYECTO_H})
    get_filename_component(base ${encabezado} NAME_WE)
    set(archivo_cpp ${CMAKE_SOURCE_DIR}/src/${base}.cpp)
    if(NOT EXISTS ${archivo_cpp} OR "${archivo_cpp}" IN_LIST CPP_PENDIENTES)
        set_source_files_properties(${encabezado} PROPERTIES SKIP_AUTOMOC ON)
    endif()
endforeach()

target_link_libraries(LibroCalculo PRIVATE Qt6::Widgets Qt6::Charts)