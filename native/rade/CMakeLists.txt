# rade_speech: RADE V1/V2 (rade_c) plus FARGAN/LPCNet from Opus in one
# shared library, which StyXmtr loads at run time (dsp/rade.cpp).
#
# Built by build.sh next to this file: it fetches rade_c at the pinned
# version and runs this CMake with RADE_C_DIR. Opus is built as in
# rade_c/cmake/BuildOpus.cmake (same version, same patches), copied rather
# than included, because the patch paths there depend on CMAKE_SOURCE_DIR
# and this project is not rade_c.
cmake_minimum_required(VERSION 3.16)
project(rade_speech C)
set(CMAKE_C_STANDARD 11)

if(NOT RADE_C_DIR)
    message(FATAL_ERROR "RADE_C_DIR is missing (path to a rade_c checkout)")
endif()
set(RADE_SRC ${RADE_C_DIR}/src)

include(ExternalProject)
set(OPUS_URL https://github.com/xiph/opus/archive/940d4e5af64351ca8ba8390df3f555484c567fbb.zip)
# Through sh, because CMake would otherwise use cmd.exe on Windows.
set(OPUS_CONFIGURE sh -c "./autogen.sh && ./configure --with-pic --enable-osce --enable-dred --disable-shared --disable-doc --disable-extra-programs")
ExternalProject_Add(build_opus
    BUILD_IN_SOURCE 1
    DOWNLOAD_EXTRACT_TIMESTAMP NO
    URL ${OPUS_URL}
    PATCH_COMMAND sh -c "patch dnn/nnet.h < '${RADE_SRC}/opus-nnet.h.diff' && patch dnn/nnet.c < '${RADE_SRC}/opus-nnet.c.diff'"
    CONFIGURE_COMMAND ${OPUS_CONFIGURE}
    BUILD_COMMAND sh -c "make -j4"
    INSTALL_COMMAND ""
    # Ninja wants to know who produces the library.
    BUILD_BYPRODUCTS <SOURCE_DIR>/.libs/libopus${CMAKE_STATIC_LIBRARY_SUFFIX}
)
ExternalProject_Get_Property(build_opus SOURCE_DIR)
set(OPUS_DIR ${SOURCE_DIR})
add_library(opus STATIC IMPORTED)
add_dependencies(opus build_opus)
set_target_properties(opus PROPERTIES
    IMPORTED_LOCATION "${OPUS_DIR}/.libs/libopus${CMAKE_STATIC_LIBRARY_SUFFIX}")

add_library(rade_speech SHARED
    rade_speech.c
    ${RADE_SRC}/rade_api.c
    ${RADE_SRC}/rade_enc.c
    ${RADE_SRC}/rade_dec.c
    ${RADE_SRC}/rade_enc_data.c
    ${RADE_SRC}/rade_dec_data.c
    ${RADE_SRC}/rade_dsp.c
    ${RADE_SRC}/rade_ofdm.c
    ${RADE_SRC}/rade_bpf.c
    ${RADE_SRC}/rade_acq.c
    ${RADE_SRC}/rade_tx.c
    ${RADE_SRC}/rade_rx.c
    ${RADE_SRC}/rade_enc_v2.c
    ${RADE_SRC}/rade_dec_v2.c
    ${RADE_SRC}/rade_sync.c
    ${RADE_SRC}/rade_enc_v2_data.c
    ${RADE_SRC}/rade_dec_v2_data.c
    ${RADE_SRC}/rade_sync_data.c
    ${RADE_SRC}/rade_v2_ofdm.c
    ${RADE_SRC}/rade_tx_v2.c
    ${RADE_SRC}/rade_rx_v2.c
)
target_include_directories(rade_speech PRIVATE
    ${RADE_SRC} ${OPUS_DIR}/dnn ${OPUS_DIR}/celt ${OPUS_DIR}/include ${OPUS_DIR})
target_compile_definitions(rade_speech PRIVATE IS_BUILDING_RADE_API=1)
target_link_libraries(rade_speech PRIVATE opus m)
set_target_properties(rade_speech PROPERTIES PREFIX "" C_VISIBILITY_PRESET hidden)
if(WIN32)
    # No MinGW runtime DLLs next to the library: link everything statically.
    target_link_libraries(rade_speech PRIVATE ssp)
    target_link_options(rade_speech PRIVATE -static -static-libgcc)
endif()
if(APPLE)
    set_target_properties(rade_speech PROPERTIES SUFFIX ".dylib")
endif()
