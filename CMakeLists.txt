cmake_minimum_required(VERSION 3.24)
project(VYNL VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VYNL_BUILD_APP "Compilar la aplicacion (descarga JUCE)" ON)
option(VYNL_BUILD_TOOLS "Compilar las herramientas HID (descarga hidapi)" ON)
option(VYNL_BUILD_TESTS "Compilar las pruebas (descarga Catch2)" ON)

option(VYNL_BUILD_STEMS "Compilar el separador de stems (descarga 260 MB, solo Windows)" ${WIN32})

include(FetchContent)

enable_testing()
add_subdirectory(engine)
add_subdirectory(core)
if(VYNL_BUILD_TOOLS)
  add_subdirectory(tools)
endif()
if(VYNL_BUILD_APP)
  add_subdirectory(ui)
  if(VYNL_BUILD_STEMS AND WIN32)
    add_subdirectory(stems)
  endif()
endif()
