FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(vynl_app PRODUCT_NAME "VYNL" COMPANY_NAME "VYNL" BUNDLE_ID "app.vynl")
target_sources(vynl_app PRIVATE
  src/Main.cpp src/MainComponent.cpp src/DeckComponent.cpp
  src/WaveformViews.cpp src/TrackLoader.cpp)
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
  PRIVATE vynl_engine juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
