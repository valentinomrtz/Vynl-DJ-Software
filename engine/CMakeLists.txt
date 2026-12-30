# El motor no puede depender de JUCE, de la interfaz ni de la plataforma.
add_library(vynl_engine STATIC src/Attacks.cpp src/ChannelStrip.cpp src/Deck.cpp
  src/Effects.cpp src/Engine.cpp src/FxRack.cpp src/Grid.cpp src/KeyLock.cpp src/Loudness.cpp src/Waveform.cpp)
target_include_directories(vynl_engine PUBLIC include)
if(MSVC)
  target_compile_options(vynl_engine PRIVATE /W4 /WX /permissive- /utf-8)
  # Relleno por alineación: es intencionado en las colas.
  target_compile_options(vynl_engine PUBLIC /wd4324)
else()
  target_compile_options(vynl_engine PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(vynl_bench bench/Bench.cpp)
target_link_libraries(vynl_bench PRIVATE vynl_engine)

if(VYNL_BUILD_TESTS)
  FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(Catch2)
  add_executable(vynl_tests tests/EngineTests.cpp tests/FxTests.cpp tests/PerformanceTests.cpp tests/TrackTests.cpp)
  target_link_libraries(vynl_tests PRIVATE vynl_engine Catch2::Catch2WithMain)
  add_test(NAME engine COMMAND vynl_tests)
endif()
