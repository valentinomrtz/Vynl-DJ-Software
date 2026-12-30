set(HIDAPI_BUILD_HIDTEST OFF CACHE BOOL "" FORCE)
set(HIDAPI_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(hidapi
  GIT_REPOSITORY https://github.com/libusb/hidapi.git
  GIT_TAG hidapi-0.16.0 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(hidapi)

add_executable(vynl_hid_monitor HidMonitor.cpp)
target_link_libraries(vynl_hid_monitor PRIVATE hidapi::hidapi)
if(MSVC)
  target_compile_options(vynl_hid_monitor PRIVATE /W4 /utf-8)
endif()
