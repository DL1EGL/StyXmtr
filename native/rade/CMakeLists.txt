# rade_speech: RADE V1/V2 (rade_c) plus FARGAN/LPCNet from Opus in one
# shared library, which StyXmtr loads at run time (dsp/rade.cpp).
#
# Built by build.sh next to this file: it fetches rade_c at the pinned
# release and runs this CMake with RADE_C_DIR. rade_c builds Opus itself
# (its cmake/BuildOpus.cmake, with the patch the V2 decoder needs) and
# offers all of rade, Opus included, as the static library rade_internal;
# this library is that plus the wrapper.
cmake_minimum_required(VERSION 3.16)
project(rade_speech C)
set(CMAKE_C_STANDARD 11)

if(NOT RADE_C_DIR)
    message(FATAL_ERROR "RADE_C_DIR is missing (path to a rade_c checkout)")
endif()

include(ExternalProject)
# Only the targets this library needs are built, not rade_c's tools.
add_subdirectory(${RADE_C_DIR} rade_c EXCLUDE_FROM_ALL)
# The Opus headers (dnn, celt, config.h) for the vocoder calls in the wrapper.
ExternalProject_Get_Property(build_opus SOURCE_DIR)
set(OPUS_DIR ${SOURCE_DIR})

add_library(rade_speech SHARED rade_speech.c)
# Opus first, as inside rade_c: both have a kiss_fft.h, and the vocoder needs Opus's.
target_include_directories(rade_speech PRIVATE
    ${OPUS_DIR}/dnn ${OPUS_DIR}/celt ${OPUS_DIR}/include ${OPUS_DIR} ${RADE_C_DIR}/src)
# rade's functions sit in this same library: declare them as exported, not imported.
target_compile_definitions(rade_speech PRIVATE IS_BUILDING_RADE_API=1)
target_link_libraries(rade_speech PRIVATE rade_internal)
set_target_properties(rade_speech PROPERTIES PREFIX "" C_VISIBILITY_PRESET hidden)
if(WIN32)
    # No MinGW runtime DLLs next to the library: link everything statically.
    target_link_libraries(rade_speech PRIVATE ssp)
    target_link_options(rade_speech PRIVATE -static -static-libgcc)
endif()
if(APPLE)
    set_target_properties(rade_speech PROPERTIES SUFFIX ".dylib")
endif()
