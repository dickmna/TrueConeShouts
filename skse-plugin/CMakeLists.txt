cmake_minimum_required(VERSION 3.25)

project(
  ConeShoutRuntimeVisuals
  VERSION 1.3.0
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(${PROJECT_NAME}
  AUTHOR "dickmna"
  SOURCES
    src/main.cpp
    src/VanillaNifCalibration.h)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_compile_options(${PROJECT_NAME} PRIVATE /utf-8)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)

target_compile_definitions(${PROJECT_NAME}
  PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX)

install(
  TARGETS ${PROJECT_NAME}
  RUNTIME DESTINATION "Data/SKSE/Plugins")

install(
  FILES package/Data/SKSE/Plugins/ConeShoutRuntimeVisuals.ini
  DESTINATION "Data/SKSE/Plugins")
