FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(vynl_app PRODUCT_NAME "VYNL" COMPANY_NAME "VYNL" BUNDLE_ID "app.vynl")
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

set(VYNL_SERVICES src/services/OAuthSession.cpp src/services/SecretStore.cpp src/services/Spotify.cpp
  src/services/SoundCloud.cpp src/services/TraktorCollection.cpp)
target_sources(vynl_app PRIVATE ${VYNL_SERVICES} src/SourcesComponent.cpp src/History.cpp)
target_link_libraries(vynl_app PRIVATE vynl_core vynl_data juce::juce_cryptography $<$<PLATFORM_ID:Windows>:crypt32>)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(VYNL_BUILD_TESTS AND Python3_FOUND)
  juce_add_console_app(vynl_service_tests)
  target_sources(vynl_service_tests PRIVATE tests/ServiceTests.cpp tests/PanelTests.cpp
    src/SourcesComponent.cpp src/History.cpp src/Theme.cpp src/Controls.cpp src/TrackLoader.cpp ${VYNL_SERVICES})
  target_compile_definitions(vynl_service_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1)
  if(MSVC)
    target_compile_options(vynl_service_tests PRIVATE /utf-8)
  endif()
  target_link_libraries(vynl_service_tests PRIVATE vynl_core vynl_engine vynl_data juce::juce_audio_formats juce::juce_gui_basics juce::juce_cryptography
    $<$<PLATFORM_ID:Windows>:crypt32> juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  add_test(NAME servicios COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/servidor_falso.py
    $<TARGET_FILE:vynl_service_tests>)
  juce_add_console_app(vynl_app_tests)
  target_sources(vynl_app_tests PRIVATE tests/AppTests.cpp src/MainComponent.cpp src/DeckComponent.cpp
    src/WaveformViews.cpp src/TrackLoader.cpp src/Theme.cpp src/Controls.cpp src/MixerComponent.cpp
    src/FxComponent.cpp src/Recorder.cpp src/HerculesMp3e2.cpp src/ControllerMap.cpp src/ControllerDiagram.cpp
  src/SettingsComponent.cpp src/StemService.cpp src/SourcesComponent.cpp src/History.cpp ${VYNL_SERVICES})
  target_compile_definitions(vynl_app_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1)
  if(MSVC)
    target_compile_options(vynl_app_tests PRIVATE /utf-8)
  endif()
  target_link_libraries(vynl_app_tests PRIVATE vynl_core vynl_engine vynl_data juce::juce_audio_utils juce::juce_opengl
    juce::juce_cryptography $<$<PLATFORM_ID:Windows>:crypt32> juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  add_test(NAME aplicacion COMMAND vynl_app_tests)
  add_test(NAME perfiles COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tests/comprobar_perfiles.py)
endif()
