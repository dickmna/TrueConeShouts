cmake_minimum_required(VERSION 3.25)

project(
  ConeShoutRuntimeVisuals
  VERSION 1.4.1
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_XBYAK OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY ON CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
option(TRUECONE_USE_INSTALLED_COMMONLIB "Link an installed CommonLibSSE-NG 10.0.1 built with matching layout flags" OFF)

set(COMMONLIBSSE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../dependencies/CommonLibSSE-NG-10.0.1"
  CACHE PATH "Path to the CommonLibSSE-NG 10.0.1 source checkout")
if(TRUECONE_USE_INSTALLED_COMMONLIB)
  find_package(directxtk CONFIG REQUIRED)
  find_package(CommonLibSSE 10.0.1 EXACT CONFIG REQUIRED)
else()
  # Build with the same compiler and SE/AE layout flags as this plugin.
  set(COMMONLIB_PREBUILT OFF CACHE BOOL "" FORCE)
  if(NOT EXISTS "${COMMONLIBSSE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "Set COMMONLIBSSE_PATH to a CommonLibSSE-NG 10.0.1 checkout")
  endif()
  add_subdirectory("${COMMONLIBSSE_PATH}" CommonLibSSE-NG EXCLUDE_FROM_ALL)
endif()

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/VanillaNifCalibration.h)

target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE)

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
