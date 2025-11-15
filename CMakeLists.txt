cmake_minimum_required(VERSION 3.20)
project(gsmoke CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_definitions(-DGMMODULE)

# MSVC runtime selection
if(MSVC)
  if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
  endif()
  add_compile_options(/permissive- /Zc:__cplusplus)
endif()

# Platform suffix used by GMod's loader
if(WIN32)
  set(GMOD_PLATFORM "win64")
elseif(UNIX)
  set(GMOD_PLATFORM "linux")
else()
  message(FATAL_ERROR "Unsupported platform")
endif()

# Binary prefix: gmsv_* (server) or gmcl_* (client)
set(GMOD_PREFIX "gmsv")

add_library(gsmoke MODULE
  src/main.cpp
  include/gsmoke/module.hpp
)

target_include_directories(gsmoke PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/external/GarrysMod/include
  ${CMAKE_SOURCE_DIR}/external/NVFlow/include
  ${CMAKE_SOURCE_DIR}/external/NVFlow/include/nvflow
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# On Windows, MODULE libraries are .dll; on Linux .so
set_target_properties(gsmoke PROPERTIES
  PREFIX ""  # no "lib" prefix
  OUTPUT_NAME "${GMOD_PREFIX}_gsmoke_${GMOD_PLATFORM}"
)

# Release-friendly flags
if(CMAKE_BUILD_TYPE MATCHES "Release")
  if(MSVC)
    target_compile_options(gsmoke PRIVATE /O2)
  else()
    target_compile_options(gsmoke PRIVATE -O3)
  endif()
endif()

# Install to a simple dist/ dir
include(GNUInstallDirs)
install(TARGETS gsmoke
  LIBRARY DESTINATION dist
  RUNTIME DESTINATION dist
  ARCHIVE DESTINATION dist)
