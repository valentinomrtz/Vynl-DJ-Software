FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(vynl_app PRODUCT_NAME "VYNL" COMPANY_NAME "VYNL" BUNDLE_ID "app.vynl"
  ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/images/icono.png ICON_SMALL ${CMAKE_CURRENT_SOURCE_DIR}/images/icono-pequeno.png)
target_sources(vynl_app PRIVATE
  src/Main.cpp src/MainComponent.cpp src/DeckComponent.cpp
  src/WaveformViews.cpp src/TrackLoader.cpp src/Theme.cpp src/Controls.cpp src/MixerComponent.cpp
  src/FxComponent.cpp src/Recorder.cpp src/HerculesMp3e2.cpp src/ControllerMap.cpp src/ControllerDiagram.cpp
  src/SettingsComponent.cpp src/StemService.cpp)
juce_add_binary_data(vynl_data SOURCES themes/perfiles.json
  fonts/Texto.ttf fonts/Fuerte.ttf fonts/Rotulo.ttf fonts/Deck.ttf)
target_compile_definitions(vynl_app PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
  JUCE_USE_MP3AUDIOFORMAT=1
  $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
  JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:vynl_app,JUCE_PRODUCT_NAME>"
  JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:vynl_app,JUCE_VERSION>")
if(MSVC)
  target_compile_options(vynl_app PRIVATE /utf-8)
endif()
target_link_libraries(vynl_app
  PRIVATE vynl_engine juce::juce_audio_utils juce::juce_opengl
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

target_sources(vynl_app PRIVATE src/TraktorCollection.cpp src/SourcesComponent.cpp src/History.cpp)
target_link_libraries(vynl_app PRIVATE vynl_core vynl_data)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(VYNL_BUILD_TESTS)
  juce_add_console_app(vynl_library_tests)
  target_sources(vynl_library_tests PRIVATE tests/LibraryTests.cpp tests/PanelTests.cpp
    src/SourcesComponent.cpp src/History.cpp src/Theme.cpp src/Controls.cpp src/TrackLoader.cpp src/TraktorCollection.cpp)
  target_compile_definitions(vynl_library_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1)
  if(MSVC)
    target_compile_options(vynl_library_tests PRIVATE /utf-8)
  endif()
  target_link_libraries(vynl_library_tests PRIVATE vynl_core vynl_engine vynl_data juce::juce_audio_formats juce::juce_gui_basics juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  add_test(NAME biblioteca COMMAND vynl_library_tests)
  juce_add_console_app(vynl_app_tests)
  target_sources(vynl_app_tests PRIVATE tests/AppTests.cpp src/MainComponent.cpp src/DeckComponent.cpp
    src/WaveformViews.cpp src/TrackLoader.cpp src/Theme.cpp src/Controls.cpp src/MixerComponent.cpp
    src/FxComponent.cpp src/Recorder.cpp src/HerculesMp3e2.cpp src/ControllerMap.cpp src/ControllerDiagram.cpp
  src/SettingsComponent.cpp src/StemService.cpp src/SourcesComponent.cpp src/History.cpp src/TraktorCollection.cpp)
  target_compile_definitions(vynl_app_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1)
  if(MSVC)
    target_compile_options(vynl_app_tests PRIVATE /utf-8)
  endif()
  target_link_libraries(vynl_app_tests PRIVATE vynl_core vynl_engine vynl_data juce::juce_audio_utils juce::juce_opengl
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  add_test(NAME aplicacion COMMAND vynl_app_tests)
  if(Python3_FOUND)
    add_test(NAME perfiles COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tests/comprobar_perfiles.py)
    add_test(NAME idiomas COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tests/comprobar_idiomas.py)
  endif()
endif()
