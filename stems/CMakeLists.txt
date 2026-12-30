# Separador de stems: ONNX Runtime (MIT) y el modelo Demucs htdemucs (MIT). Ver docs/stems.md.
FetchContent_Declare(onnxruntime
  URL https://github.com/microsoft/onnxruntime/releases/download/v1.32.0/onnxruntime-win-x64-1.32.0.zip
  URL_HASH SHA256=aaa1d04fcf86bd31e84b90bc0cbde80e632bd0720dcc5d8ba05c4fe45c09d127)
FetchContent_MakeAvailable(onnxruntime)
set(MODEL ${CMAKE_BINARY_DIR}/_deps/htdemucs.onnx)
file(DOWNLOAD https://huggingface.co/StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx ${MODEL}
  EXPECTED_HASH SHA256=d05c269d0178d2a72ad484b10b11dd370193fc923201c3b27a99f848745db70a)

juce_add_console_app(vynl_stems)
target_sources(vynl_stems PRIVATE Separator.cpp ../ui/src/TrackLoader.cpp)
target_compile_definitions(vynl_stems PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_compile_options(vynl_stems PRIVATE /utf-8)
target_include_directories(vynl_stems SYSTEM PRIVATE ${onnxruntime_SOURCE_DIR}/include)
target_link_libraries(vynl_stems PRIVATE vynl_engine juce::juce_audio_formats juce::juce_events
  ${onnxruntime_SOURCE_DIR}/lib/onnxruntime.lib juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Carpeta lista para copiar junto a VYNL.exe.
set(READY ${CMAKE_BINARY_DIR}/stems-listo/stems)
add_custom_command(TARGET vynl_stems POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${READY}
  COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:vynl_stems> ${onnxruntime_SOURCE_DIR}/lib/onnxruntime.dll ${READY}
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${onnxruntime_SOURCE_DIR}/LICENSE ${READY}/LICENCIA-onnxruntime.txt
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${onnxruntime_SOURCE_DIR}/ThirdPartyNotices.txt ${READY}/AVISOS-onnxruntime.txt)
add_custom_command(OUTPUT ${READY}/htdemucs.onnx
  COMMAND ${READY}/vynl_stems.exe --preparar ${MODEL} ${READY}/htdemucs.onnx
  DEPENDS ${MODEL} COMMENT "Preparando el modelo de stems")
add_custom_target(vynl_stems_modelo ALL DEPENDS ${READY}/htdemucs.onnx)
add_dependencies(vynl_stems_modelo vynl_stems)
