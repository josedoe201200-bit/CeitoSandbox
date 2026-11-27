cmake_minimum_required(VERSION 3.22)
project(CeitoSandbox LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "CeitoSandbox requiere Windows.")
endif()

enable_language(RC)
set(CEITO_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/ceito.ico")
configure_file(src/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)

add_executable(CeitoSandbox WIN32
  src/main.cpp
  src/MainWindow.cpp
  src/StorageVirtualizer.cpp
  src/WindowsSandboxLauncher.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/app.rc"
)
target_include_directories(CeitoSandbox PRIVATE include)
target_compile_features(CeitoSandbox PRIVATE cxx_std_20)
target_compile_definitions(CeitoSandbox PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(CeitoSandbox PRIVATE comctl32 shell32 ole32 comdlg32)

if(MSVC)
  set_property(TARGET CeitoSandbox PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  target_compile_options(CeitoSandbox PRIVATE /W4 /permissive- /EHsc /utf-8)
  target_link_options(CeitoSandbox PRIVATE /MANIFEST:EMBED)
endif()
