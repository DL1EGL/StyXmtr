# StyXmtr in C++ with Qt6 - core, service and later the application.
# The contract (contract/) comes from AdalmPluto and is the benchmark.

cmake_minimum_required(VERSION 3.24)
project(StyxMTR VERSION 0.8.4 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Test Gui Qml Quick QuickControls2 WebSockets WebEngineQuick)
qt_policy(SET QTP0001 NEW) # QML-Module unter :/qt/qml

# Warnings are errors - as in plutodecim, and without -ffast-math or
# -march=native, so that all three systems compute the same way. One exception:
# the FIR stages (dsp/resample.cpp, firPoint) use SSE2 on x86-64 and so differ
# from ARM in the last digits of a float.
if(MSVC)
    set(STYXMTR_WARNINGS /W4 /WX /permissive- /utf-8)
else()
    set(STYXMTR_WARNINGS -Wall -Wextra -Wpedantic -Werror)
endif()

# -- Wire protocol -------------------------------------------------------------
add_library(styxmtr_wire STATIC
    src/wire/value.cpp
    src/wire/json.cpp
    src/wire/codec.cpp
)
target_include_directories(styxmtr_wire PUBLIC src)
target_compile_options(styxmtr_wire PRIVATE ${STYXMTR_WARNINGS})

# -- Layers ---------------------------------------------------------------------
# One static library per directory, each linked only to the layers below it:
#   wire <- base <- core <- dsp <- iq <- device <- rig <- service
# base holds what every layer uses (log, threads), core the configuration and
# pure domain logic, dsp the signal processing, iq recording and measuring,
# device the hardware (libiio, PTT switches, serial lines, MQTT), rig the
# transceiver, service the network service. An include against this order
# fails to link (at the latest with GNU ld). Programs that need everything link
# styxmtr_service.
add_library(styxmtr_base STATIC
    src/base/log.cpp
    src/base/threads.cpp
    src/base/dynlib.cpp
)
target_link_libraries(styxmtr_base PUBLIC styxmtr_wire Qt6::Core ${CMAKE_DL_LIBS})
target_compile_options(styxmtr_base PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_base PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(styxmtr_base PRIVATE winmm) # timeBeginPeriod (threads::fineTimer)
endif()
target_include_directories(styxmtr_base PUBLIC src)
# The version with pre-release tag: a beta runs for 90 days from its build date
# (core/licensing). The build date counts from configuring - a
# release is configured from scratch (tools/build_windows.cmd, installer).
set(STYXMTR_PRERELEASE "b32" CACHE STRING "Vorabkennung (leer = Vollversion)")
string(TIMESTAMP STYXMTR_BUILD_DATE "%Y-%m-%d" UTC)
target_compile_definitions(styxmtr_base PUBLIC
    STYXMTR_VERSION="${PROJECT_VERSION}${STYXMTR_PRERELEASE}"
    QT_NO_KEYWORDS
)

add_library(styxmtr_core STATIC
    src/core/qo100.cpp
    src/core/bandplan.cpp
    src/core/bands.cpp
    src/core/ed25519.cpp
    src/core/licensing.cpp
    src/core/config.cpp
    src/core/relay_channels.cpp
    src/core/callsign.cpp
    src/core/pluto_uri.cpp
    src/core/numtext.cpp
    src/core/paddle_keyer.cpp
    src/core/send_clock.cpp
    src/core/core_resources.qrc
)
target_link_libraries(styxmtr_core PUBLIC styxmtr_base)
target_compile_options(styxmtr_core PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_core PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_compile_definitions(styxmtr_core PRIVATE STYXMTR_BUILD_DATE="${STYXMTR_BUILD_DATE}")

add_library(styxmtr_dsp STATIC
    src/dsp/fft.cpp
    src/dsp/filters.cpp
    src/dsp/resample.cpp
    src/dsp/wfm.cpp
    src/dsp/beacon.cpp
    src/dsp/beacon_search.cpp
    src/dsp/beaconcheck.cpp
    src/dsp/beaconpll.cpp
    src/dsp/finebeacon.cpp
    src/dsp/beaconglide.cpp
    src/dsp/beacontext.cpp
    src/dsp/pskcal.cpp
    src/dsp/hsframe.cpp
    src/dsp/mmbeacon.cpp
    src/dsp/mmcontent.cpp
    src/dsp/zipread.cpp
    src/dsp/limiter.cpp
    src/dsp/compressor.cpp
    src/dsp/txaudio.cpp
    src/dsp/modulator.cpp
    src/dsp/keyclock.cpp
    src/dsp/alc.cpp
    src/dsp/envelope.cpp
    src/dsp/upconv.cpp
    src/dsp/txchain.cpp
    src/dsp/vox.cpp
    src/dsp/mic_eq.cpp
    src/dsp/roger.cpp
    src/dsp/rade.cpp
    src/dsp/gtcrn.cpp
    src/dsp/mic_denoiser.cpp
    src/dsp/transcription.cpp
    src/dsp/spoken_calls.cpp
    src/dsp/whisper_runtime.cpp
    src/dsp/onnx_runtime.cpp
    src/dsp/translation.cpp
    src/dsp/channel.cpp
    src/dsp/omlsa.cpp
    src/dsp/rx_chain.cpp
    src/dsp/autotune.cpp
    src/dsp/spectrum.cpp
    src/dsp/detail.cpp
    src/dsp/notch.cpp
    src/dsp/cw_decoder.cpp
    src/dsp/hamdrm.cpp
    src/dsp/hamdrm_tx.cpp
    src/dsp/hamdrm_bsr.cpp
    src/dsp/datalink_ldpc.cpp
    src/dsp/datalink_frame.cpp
    src/dsp/datalink_tx.cpp
    src/dsp/datalink.cpp
    src/dsp/datalink_request.cpp
)
# The callsign text of RADE V2 from freedv-backend (BSD 2-Clause), unchanged:
# third_party/freedv_text/README.md.
add_library(styxmtr_freedv_text STATIC third_party/freedv_text/src/pipeline/rade_text.cpp)
target_include_directories(styxmtr_freedv_text SYSTEM PUBLIC third_party/freedv_text/src/pipeline)
if(MSVC)
    target_compile_options(styxmtr_freedv_text PRIVATE /W0)
else()
    target_compile_options(styxmtr_freedv_text PRIVATE -w)
endif()
target_link_libraries(styxmtr_dsp PUBLIC styxmtr_core ${CMAKE_DL_LIBS})
# The HamDRM receiver of OnAir SDR (GPL-3.0-or-later with an attribution that the
# page "Über" shows): third_party/onair_hamdrm/README.md.
add_library(styxmtr_onair_hamdrm STATIC
    third_party/onair_hamdrm/src/hfdig/hfdig_hamdrm.cpp
    third_party/onair_hamdrm/src/hfdig/hfdig_hamdrm_tx.cpp
    third_party/onair_hamdrm/src/drm/drm_defs.cpp
    third_party/onair_hamdrm/src/drm/drm_fec.cpp
    third_party/onair_hamdrm/src/drm/drm_fft.cpp
    third_party/onair_hamdrm/src/drm/drm_tables.cpp)
target_include_directories(styxmtr_onair_hamdrm SYSTEM PUBLIC third_party/onair_hamdrm/include)
if(MSVC)
    target_compile_options(styxmtr_onair_hamdrm PRIVATE /W0 /wd4244 /utf-8)
    target_compile_definitions(styxmtr_onair_hamdrm PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(styxmtr_onair_hamdrm PRIVATE -w)
endif()
target_link_libraries(styxmtr_dsp PRIVATE styxmtr_freedv_text styxmtr_onair_hamdrm)
target_compile_options(styxmtr_dsp PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_dsp PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_include_directories(styxmtr_dsp SYSTEM PRIVATE third_party/pocketfft third_party/onnxruntime third_party/whisper)
# RADE (FreeDV) and ONNX Runtime (translation) are optional and are loaded only at
# run time, first from next to the program. During development these two folders
# are added as a further search location; empty means: none. The default is the
# folder build/rade (from native/rade/build.sh), otherwise the folder next to the
# repo, if one of them exists. The path is compiled into the program, so the
# release scripts leave both empty.
set(_styxmtr_rade_default "")
if(EXISTS "${CMAKE_SOURCE_DIR}/build/rade")
    set(_styxmtr_rade_default "${CMAKE_SOURCE_DIR}/build/rade")
elseif(EXISTS "${CMAKE_SOURCE_DIR}/../AdalmPluto/plutotrx/native")
    set(_styxmtr_rade_default "${CMAKE_SOURCE_DIR}/../AdalmPluto/plutotrx/native")
endif()
set(STYXMTR_RADE_DEV_DIR "${_styxmtr_rade_default}" CACHE PATH
    "Folder with rade_speech.dll/.so/.dylib for development (empty = none)")
if(STYXMTR_RADE_DEV_DIR)
    target_compile_definitions(styxmtr_dsp PRIVATE STYXMTR_RADE_DEV_DIR="${STYXMTR_RADE_DEV_DIR}")
endif()
# ONNX Runtime 1.32 from the NuGet package Microsoft.ML.OnnxRuntime, with one
# subfolder per platform (win-x64, osx-arm64, linux-arm64, linux-x64);
# third_party/onnxruntime/VERSION.txt.
set(_styxmtr_ort_default "")
if(EXISTS "${CMAKE_SOURCE_DIR}/../deps/onnxruntime-1.32.0")
    set(_styxmtr_ort_default "${CMAKE_SOURCE_DIR}/../deps/onnxruntime-1.32.0")
endif()
set(STYXMTR_ORT_DIR "${_styxmtr_ort_default}" CACHE PATH
    "ONNX Runtime for the translation for development (empty = none)")
if(STYXMTR_ORT_DIR)
    target_compile_definitions(styxmtr_dsp PRIVATE STYXMTR_ORT_DEV_DIR="${STYXMTR_ORT_DIR}")
endif()
# whisper.cpp for the transcription, built from the tag in
# third_party/whisper/VERSION.txt and installed with one subfolder per platform,
# plus a folder models/ with the speech and VAD models.
set(_styxmtr_whisper_default "")
if(EXISTS "${CMAKE_SOURCE_DIR}/../deps/whisper.cpp-1.9.6")
    set(_styxmtr_whisper_default "${CMAKE_SOURCE_DIR}/../deps/whisper.cpp-1.9.6")
endif()
set(STYXMTR_WHISPER_DIR "${_styxmtr_whisper_default}" CACHE PATH
    "whisper.cpp and models for the transcription for development (empty = none)")
if(STYXMTR_WHISPER_DIR)
    target_compile_definitions(styxmtr_dsp PRIVATE STYXMTR_WHISPER_DEV_DIR="${STYXMTR_WHISPER_DIR}")
endif()
# Opus-MT for the translation of the transcription, exported by
# tools/export_opus_mt.py: one subfolder per language pair (fr-de, en-de ...).
set(_styxmtr_opusmt_default "")
if(EXISTS "${CMAKE_SOURCE_DIR}/../deps/opus-mt")
    set(_styxmtr_opusmt_default "${CMAKE_SOURCE_DIR}/../deps/opus-mt")
endif()
set(STYXMTR_OPUSMT_DIR "${_styxmtr_opusmt_default}" CACHE PATH
    "Opus-MT models for the translation for development (empty = none)")
if(STYXMTR_OPUSMT_DIR)
    target_compile_definitions(styxmtr_dsp PRIVATE STYXMTR_OPUSMT_DEV_DIR="${STYXMTR_OPUSMT_DIR}")
endif()

add_library(styxmtr_iq STATIC
    src/iq/recording.cpp
    src/iq/wav_iq.cpp
    src/iq/measure.cpp
)
target_link_libraries(styxmtr_iq PUBLIC styxmtr_dsp)
target_compile_options(styxmtr_iq PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_iq PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_library(styxmtr_device STATIC
    src/device/backend.cpp
    src/device/fir.cpp
    src/device/safety.cpp
    src/device/startup.cpp
    src/device/iio_backend.cpp
    src/device/mio.cpp
    src/device/joint_ptt.cpp
    src/device/relay_switch.cpp
    src/device/relay_hub.cpp
    src/device/usb_relay.cpp
    src/device/hid_relay.cpp
    src/device/serial_lines.cpp
    src/device/serial_lines_internal.h
    src/device/serial_stream.cpp
    src/device/cwkeyer.cpp
    src/device/foot_switch.cpp
    src/device/mqtt.cpp
    src/device/rtl_backend.cpp
    src/device/airspyhf_backend.cpp
    src/device/optional_library.cpp
    src/device/synth_backend.cpp
    src/device/calibrate.cpp
)
target_link_libraries(styxmtr_device PUBLIC styxmtr_iq Qt6::Network ${CMAKE_DL_LIBS})
# The USB relay with an ATtiny45 is a HID device (hidapi, defined further down).
target_link_libraries(styxmtr_device PRIVATE styxmtr_hidapi)
target_compile_options(styxmtr_device PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_device PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# The serial port: one platform part each, instead of #ifdef in one file.
if(WIN32)
    target_sources(styxmtr_device PRIVATE src/device/serial_lines_win.cpp)
    target_link_libraries(styxmtr_device PUBLIC setupapi)
else()
    target_sources(styxmtr_device PRIVATE src/device/serial_lines_posix.cpp)
endif()

add_library(styxmtr_rig STATIC
    src/rig/rig.cpp
    src/rig/fake_rig.cpp
    src/rig/fake_defaults.qrc
    src/rig/pluto_rig.cpp
    src/rig/pluto_rig_beacon.cpp
    src/rig/pluto_rig_tx.cpp
    src/rig/pluto_rig_txcal.cpp
    src/rig/pluto_rig_qtoc.cpp
    src/rig/aux_receivers.cpp
    src/rig/iq_stream.cpp
    src/txcal/safety.cpp
    src/txcal/session.cpp
    src/rig/pluto_rig_band.cpp
    src/rig/pluto_rig_autotune.cpp
    src/rig/hub.cpp
    src/rig/autotune_ring.cpp
    src/rig/pluto_rig_rade.cpp
    src/rig/tx_feed.cpp
)
target_link_libraries(styxmtr_rig PUBLIC styxmtr_device)
target_compile_options(styxmtr_rig PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_rig PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_library(styxmtr_service STATIC
    src/service/token.cpp
    src/service/session.cpp
    src/service/server.cpp
    src/service/announce.cpp
)
target_link_libraries(styxmtr_service PUBLIC styxmtr_rig Qt6::Network)
target_compile_options(styxmtr_service PRIVATE ${STYXMTR_WARNINGS})
if(WIN32)
    target_compile_definitions(styxmtr_service PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_include_directories(styxmtr_service SYSTEM PRIVATE third_party/mdns)
if(WIN32)
    target_link_libraries(styxmtr_service PUBLIC ws2_32 iphlpapi)
endif()

# -- Path checker -----------------------------------------------------------------
add_library(styxmtr_pathcheck STATIC
    src/pathcheck/profile.cpp
    src/pathcheck/generator.cpp
    src/pathcheck/align.cpp
    src/pathcheck/analyze.cpp
    src/pathcheck/speech.cpp
    src/pathcheck/iqtap.cpp
    src/pathcheck/loopback.cpp
    src/pathcheck/run.cpp
    src/pathcheck/pathcheck_data.qrc
)
target_link_libraries(styxmtr_pathcheck PUBLIC styxmtr_dsp)
target_compile_options(styxmtr_pathcheck PRIVATE ${STYXMTR_WARNINGS})
target_compile_definitions(styxmtr_pathcheck PRIVATE STYXMTR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

add_executable(styxmtr-pathcheck tools/pathcheck.cpp)
target_link_libraries(styxmtr-pathcheck PRIVATE styxmtr_pathcheck)
target_compile_options(styxmtr-pathcheck PRIVATE ${STYXMTR_WARNINGS})

# -- Service -------------------------------------------------------------------
add_executable(styxmtr-service src/app/service_main.cpp)
target_link_libraries(styxmtr-service PRIVATE styxmtr_service)
target_compile_options(styxmtr-service PRIVATE ${STYXMTR_WARNINGS})

# Calibrate gain and noise floor, reception only.
add_executable(styxmtr-calibrate tools/calibrate.cpp)
target_link_libraries(styxmtr-calibrate PRIVATE styxmtr_service)
target_compile_options(styxmtr-calibrate PRIVATE ${STYXMTR_WARNINGS})

# Beacon tracking against an unsteady LNB, synthetic, without a device.
add_executable(styxmtr-beacon-wobble tools/beacon_wobble.cpp)
target_link_libraries(styxmtr-beacon-wobble PRIVATE styxmtr_device)
target_compile_options(styxmtr-beacon-wobble PRIVATE ${STYXMTR_WARNINGS})

# Bare RX reader for measurements (RX only, without service and chain).
add_executable(styxmtr-rx-bare tools/rx_bare.cpp)
target_link_libraries(styxmtr-rx-bare PRIVATE styxmtr_service)
target_compile_options(styxmtr-rx-bare PRIVATE ${STYXMTR_WARNINGS})

# Measure RX1 and RX2 alternately (antenna selection, firmware 2r2t), reception only.
add_executable(styxmtr-rx-port tools/rx_port.cpp)
target_link_libraries(styxmtr-rx-port PRIVATE styxmtr_service)
target_compile_options(styxmtr-rx-port PRIVATE ${STYXMTR_WARNINGS})

# Test TX1 and TX2 alternately without transmitting (LO off, both closed).
add_executable(styxmtr-tx-port tools/tx_port.cpp)
target_link_libraries(styxmtr-tx-port PRIVATE styxmtr_service)
target_compile_options(styxmtr-tx-port PRIVATE ${STYXMTR_WARNINGS})

# Does the network carry the TX stream? Zeros with the TX LO off, RX alongside (measurement).
add_executable(styxmtr-tx-bare tools/tx_bare.cpp)
target_link_libraries(styxmtr-tx-bare PRIVATE styxmtr_service)
target_compile_options(styxmtr-tx-bare PRIVATE ${STYXMTR_WARNINGS})

# Second connector with factory firmware 1r1t: register against driver re-init (measurement).
add_executable(styxmtr-port-1r1t tools/port_1r1t.cpp)
target_link_libraries(styxmtr-port-1r1t PRIVATE styxmtr_service)
target_compile_options(styxmtr-port-1r1t PRIVATE ${STYXMTR_WARNINGS})

# -- Application -----------------------------------------------------------------
# miniaudio for audio: a separate C unit without our warnings.
# LAME for MP3 (recording): loaded at run time. On Windows from
# vcpkg (mp3lame, LAME 3.100) next to the programs, so that tests and build find it.
if(WIN32)
    set(STYXMTR_LAME_DLL "C:/vcpkg/installed/x64-windows/bin/libmp3lame.dll" CACHE FILEPATH "libmp3lame.dll for MP3")
    if(EXISTS "${STYXMTR_LAME_DLL}")
        configure_file("${STYXMTR_LAME_DLL}" "${CMAKE_BINARY_DIR}/libmp3lame.dll" COPYONLY)
    endif()
endif()
add_library(styxmtr_miniaudio STATIC src/app/miniaudio_impl.c)
target_include_directories(styxmtr_miniaudio SYSTEM PUBLIC third_party/miniaudio)
if(NOT WIN32 AND NOT APPLE)
    find_package(Threads REQUIRED)
    target_link_libraries(styxmtr_miniaudio PUBLIC Threads::Threads m ${CMAKE_DL_LIBS})
endif()

# RtMidi 6.0.0 for MIDI controllers, MIT license: WinMM, CoreMIDI
# or ALSA. If the ALSA headers (libasound2-dev) are missing on Linux, it builds
# without MIDI (__RTMIDI_DUMMY__) - StyXmtr then runs as before.
add_library(styxmtr_rtmidi STATIC third_party/rtmidi/RtMidi.cpp)
target_include_directories(styxmtr_rtmidi SYSTEM PUBLIC third_party/rtmidi)
if(WIN32)
    target_compile_definitions(styxmtr_rtmidi PUBLIC __WINDOWS_MM__)
    target_link_libraries(styxmtr_rtmidi PUBLIC winmm)
elseif(APPLE)
    target_compile_definitions(styxmtr_rtmidi PUBLIC __MACOSX_CORE__)
    target_link_libraries(styxmtr_rtmidi PUBLIC "-framework CoreMIDI" "-framework CoreAudio" "-framework CoreFoundation")
else()
    find_package(ALSA)
    if(ALSA_FOUND)
        target_compile_definitions(styxmtr_rtmidi PUBLIC __LINUX_ALSA__)
        target_link_libraries(styxmtr_rtmidi PUBLIC ALSA::ALSA Threads::Threads)
    else()
        message(WARNING "ALSA headers missing (libasound2-dev): StyXmtr is built without MIDI")
        target_compile_definitions(styxmtr_rtmidi PUBLIC __RTMIDI_DUMMY__)
    endif()
endif()

# hidapi 0.16.0 for the MX Creative Console without Logitech software,
# BSD license (third_party/hidapi/LICENSE-bsd.txt): hidraw, Windows HID or IOKit.
# If libudev-dev is missing on Linux, it builds without console (STYXMTR_NO_HIDAPI) -
# StyXmtr then runs as before.
if(WIN32)
    # hid.c includes hidapi_descriptor_reconstruct.c itself.
    add_library(styxmtr_hidapi STATIC third_party/hidapi/windows/hid.c)
elseif(APPLE)
    add_library(styxmtr_hidapi STATIC third_party/hidapi/mac/hid.c)
    target_link_libraries(styxmtr_hidapi PUBLIC "-framework IOKit" "-framework CoreFoundation")
else()
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
        pkg_check_modules(UDEV IMPORTED_TARGET libudev)
    endif()
    if(UDEV_FOUND)
        add_library(styxmtr_hidapi STATIC third_party/hidapi/linux/hid.c)
        target_link_libraries(styxmtr_hidapi PUBLIC PkgConfig::UDEV Threads::Threads)
    else()
        message(WARNING "libudev-dev missing: StyXmtr is built without the MX Creative Console")
        add_library(styxmtr_hidapi INTERFACE)
        target_compile_definitions(styxmtr_hidapi INTERFACE STYXMTR_NO_HIDAPI)
    endif()
endif()
get_target_property(_hidapi_type styxmtr_hidapi TYPE)
if(NOT _hidapi_type STREQUAL "INTERFACE_LIBRARY")
    target_include_directories(styxmtr_hidapi SYSTEM PUBLIC third_party/hidapi/hidapi)
    # Statically linked: no __declspec(dllexport) on Windows.
    target_compile_definitions(styxmtr_hidapi PUBLIC HID_API_NO_EXPORT_DEFINE)
endif()

# JPEG 2000 for the pictures of digital SSTV, BSD license: third_party/openjpeg/README.md.
set(STYXMTR_OPENJPEG_NAMES thread bio cio dwt event ht_dec image invert j2k jp2 mct mqc openjpeg opj_clock pi t1
    t2 tcd tgt function_list opj_malloc sparse_array)
list(TRANSFORM STYXMTR_OPENJPEG_NAMES PREPEND third_party/openjpeg/src/)
list(TRANSFORM STYXMTR_OPENJPEG_NAMES APPEND .c)
add_library(styxmtr_openjpeg STATIC ${STYXMTR_OPENJPEG_NAMES})
target_include_directories(styxmtr_openjpeg SYSTEM PUBLIC third_party/openjpeg/src)
target_compile_definitions(styxmtr_openjpeg PUBLIC OPJ_STATIC)
if(MSVC)
    target_compile_options(styxmtr_openjpeg PRIVATE /W0 /utf-8)
    target_compile_definitions(styxmtr_openjpeg PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(styxmtr_openjpeg PRIVATE -w)
    target_link_libraries(styxmtr_openjpeg PUBLIC m)
endif()

# The audio of an UberSDR (app/web_ubersdr.cpp) is packed with zstd, BSD license:
# third_party/zstd/README.md. Its symbols stay hidden: Qt may bring a zstd of its own.
add_library(styxmtr_zstddec STATIC third_party/zstd/zstddeclib.c)
target_include_directories(styxmtr_zstddec SYSTEM PUBLIC third_party/zstd)
target_compile_definitions(styxmtr_zstddec PRIVATE ZSTDLIB_VISIBLE= ZSTDERRORLIB_VISIBLE=)
set_target_properties(styxmtr_zstddec PROPERTIES C_VISIBILITY_PRESET hidden)
if(MSVC)
    target_compile_options(styxmtr_zstddec PRIVATE /W0)
else()
    target_compile_options(styxmtr_zstddec PRIVATE -w)
endif()

# AV1 for the pictures of the ALT-Modem (app/strip_picture.h): libaom, BSD license,
# the release of the project, loaded while building. It is a project of its own here,
# because it sets compiler flags for everything around it. It needs Perl, and on x86-64
# an assembler (nasm or yasm); without one it builds as well, but encodes much slower.
include(ExternalProject)
find_program(STYXMTR_PERL perl HINTS "$ENV{ProgramFiles}/Git/usr/bin" REQUIRED)
set(STYXMTR_AOM_OPTIONS
    -DPERL_EXECUTABLE=${STYXMTR_PERL}
    -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
    -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}
    -DBUILD_SHARED_LIBS=0 -DCONFIG_PIC=1
    -DENABLE_APPS=0 -DENABLE_DOCS=0 -DENABLE_EXAMPLES=0 -DENABLE_TESTS=0 -DENABLE_TESTDATA=0 -DENABLE_TOOLS=0
    # Eight bits are enough, and no strip from the air may ask for more memory than this.
    -DCONFIG_AV1_HIGHBITDEPTH=0 -DCONFIG_WEBM_IO=0 -DCONFIG_LIBYUV=0
    -DCONFIG_SIZE_LIMIT=1 -DDECODE_WIDTH_LIMIT=8192 -DDECODE_HEIGHT_LIMIT=8192)
if(APPLE)
    list(APPEND STYXMTR_AOM_OPTIONS
        -DCMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}
        -DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET})
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    find_program(STYXMTR_NASM NAMES nasm yasm)
    if(STYXMTR_NASM)
        list(APPEND STYXMTR_AOM_OPTIONS -DENABLE_NASM=1)
    else()
        message(WARNING "nasm missing: the ALT-Modem compresses pictures without assembler, much slower")
        list(APPEND STYXMTR_AOM_OPTIONS -DAOM_TARGET_CPU=generic)
    endif()
endif()
ExternalProject_Add(styxmtr_aom_build
    URL https://storage.googleapis.com/aom-releases/libaom-3.15.3.tar.gz
    URL_HASH SHA256=12c01dc731ed7b5a999e28120b45bf58a002ba3435a4ba2cfbc1e084a27c9c04
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
    PREFIX "${CMAKE_BINARY_DIR}/aom"
    CMAKE_ARGS ${STYXMTR_AOM_OPTIONS}
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target aom
    BUILD_BYPRODUCTS "<BINARY_DIR>/${CMAKE_STATIC_LIBRARY_PREFIX}aom${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INSTALL_COMMAND "")
ExternalProject_Get_Property(styxmtr_aom_build SOURCE_DIR BINARY_DIR)
file(MAKE_DIRECTORY "${SOURCE_DIR}") # the include path must exist before the download
add_library(styxmtr_aom STATIC IMPORTED)
set_target_properties(styxmtr_aom PROPERTIES
    IMPORTED_LOCATION "${BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}aom${CMAKE_STATIC_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES "${SOURCE_DIR}")
add_dependencies(styxmtr_aom styxmtr_aom_build)
find_package(Threads REQUIRED)
target_link_libraries(styxmtr_aom INTERFACE Threads::Threads)
if(NOT MSVC)
    target_link_libraries(styxmtr_aom INTERFACE m)
endif()

qt_add_library(styxmtr_ui STATIC)
# The translations (tools/update_translations.cmd) as resource :/i18n.
qt_add_resources(styxmtr_ui "i18n" PREFIX "/i18n" BASE src/app/i18n FILES
    src/app/i18n/styxmtr_en.qm src/app/i18n/styxmtr_es.qm src/app/i18n/styxmtr_fr.qm
    src/app/i18n/styxmtr_it.qm src/app/i18n/styxmtr_pt.qm)
# Bundled MIDI templates as resource :/midi.
qt_add_resources(styxmtr_ui "midi_templates" PREFIX "/midi" BASE src/app/midi_templates FILES
    src/app/midi_templates/behringer_xtouch_mini.json src/app/midi_templates/korg_nanokontrol2.json)
# The models for Mic NR (GTCRN, MIT, 535 KB) and the CW decoder (DeepCW, MIT, 1.2 MB)
# as resource :/models.
qt_add_resources(styxmtr_ui "models" PREFIX "/models" BASE src/app/models FILES
    src/app/models/gtcrn_simple.onnx src/app/models/deepcw_narrow.onnx src/app/models/catalog.json)
# Colour schemes that come with StyXmtr as resource :/colorschemes; copied once
# into ~/StyXmtr/ColorSchemes (ScopeSchemes::installShipped). Nine are the
# waterfall palettes by Alexandru Csete (SatNOGS), WebSDR follows the
# waterfall of the WebSDR pages, see THIRD-PARTY-NOTICES.
qt_add_resources(styxmtr_ui "colorschemes" PREFIX "/colorschemes" BASE src/app/colorschemes FILES
    src/app/colorschemes/Black-white.json src/app/colorschemes/Blue-white.json
    src/app/colorschemes/Current.json src/app/colorschemes/Glow.json src/app/colorschemes/Linrad.json
    src/app/colorschemes/Nature.json src/app/colorschemes/RGB1.json src/app/colorschemes/RGB2.json
    "src/app/colorschemes/SDR#.json" src/app/colorschemes/WebSDR.json)
# Linux: the script that finishes an update from Settings > About (app/update_check.h).
qt_add_resources(styxmtr_ui "linux" PREFIX "/linux" BASE packaging/linux FILES
    packaging/linux/update_helper.sh)
# Logo (light/dark) and program icon as resource :/images.
qt_add_resources(styxmtr_ui "images" PREFIX "/images" BASE src/app/images FILES
    src/app/images/logo_dark.png src/app/images/logo_light.png src/app/images/icon_256.png)
# Icons of the section buttons as resource :/icons. The source is the SVGs
# next to them, rendered with tools/render_icons.qml - PNG, so the Pi needs no Qt SVG.
qt_add_resources(styxmtr_ui "icons" PREFIX "/icons" BASE src/app/icons FILES
    src/app/icons/alt_modem.png src/app/icons/alt_modem@2x.png src/app/icons/alt_modem@3x.png src/app/icons/audio.png src/app/icons/audio@2x.png src/app/icons/audio@3x.png src/app/icons/beacon_sync.png src/app/icons/beacon_sync@2x.png src/app/icons/beacon_sync@3x.png src/app/icons/cw.png src/app/icons/cw@2x.png src/app/icons/cw@3x.png src/app/icons/detail.png src/app/icons/detail@2x.png src/app/icons/detail@3x.png src/app/icons/freedv.png src/app/icons/freedv@2x.png src/app/icons/freedv@3x.png src/app/icons/memory.png src/app/icons/memory@2x.png src/app/icons/memory@3x.png src/app/icons/mm_beacon.png src/app/icons/mm_beacon@2x.png src/app/icons/mm_beacon@3x.png src/app/icons/receive.png src/app/icons/receive@2x.png src/app/icons/receive@3x.png src/app/icons/s_plot.png src/app/icons/s_plot@2x.png src/app/icons/s_plot@3x.png src/app/icons/transmit.png src/app/icons/transmit@2x.png src/app/icons/transmit@3x.png src/app/icons/tune.png src/app/icons/tune@2x.png src/app/icons/tune@3x.png src/app/icons/voice_keyer.png src/app/icons/voice_keyer@2x.png src/app/icons/voice_keyer@3x.png src/app/icons/waterfall.png src/app/icons/waterfall@2x.png src/app/icons/waterfall@3x.png src/app/icons/recording.png src/app/icons/recording@2x.png src/app/icons/recording@3x.png src/app/icons/transcription.png src/app/icons/transcription@2x.png src/app/icons/transcription@3x.png src/app/icons/hamdrm.png src/app/icons/hamdrm@2x.png src/app/icons/hamdrm@3x.png src/app/icons/user.png src/app/icons/user@2x.png src/app/icons/user@3x.png)
# Before qt_add_qml_module: only then does Theme count as a singleton.
set_source_files_properties(src/app/qml/Theme.qml PROPERTIES QT_RESOURCE_ALIAS Theme.qml QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(src/app/qml/Choices.qml PROPERTIES QT_RESOURCE_ALIAS Choices.qml QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(styxmtr_ui
    URI StyxMTR
    VERSION 1.0
    QML_FILES
        src/app/qml/Main.qml
        src/app/qml/FrequencyDisplay.qml
        src/app/qml/FrequencyKeypad.qml
        src/app/qml/ConnectionPanel.qml
        src/app/qml/Section.qml
        src/app/qml/CtlSlider.qml
        src/app/qml/StepWheel.qml
        src/app/qml/VfoDrag.qml
        src/app/qml/CtlCheck.qml
        src/app/qml/CtlChoice.qml
        src/app/qml/Meter.qml
        src/app/qml/MeterBar.qml
        src/app/qml/GroupToggle.qml
        src/app/qml/CallsignDisplay.qml
        src/app/qml/GpoButtons.qml
        src/app/qml/ClockDisplay.qml
        src/app/qml/PeakHold.qml
        src/app/qml/VoiceKeyer.qml
        src/app/qml/RigControls.qml
        src/app/qml/Choices.qml
        src/app/qml/VfoBlock.qml
        src/app/qml/SpotStrip.qml
        src/app/qml/StatusStrip.qml
        src/app/qml/SplitHandle.qml
        src/app/qml/Instruments.qml
        src/app/qml/MmBeaconPanel.qml
        src/app/qml/LinePlot.qml
        src/app/qml/SMeterPlot.qml
        src/app/qml/MemoryKeys.qml
        src/app/qml/MemoryRxColumn.qml
        src/app/qml/MemoryRxWindow.qml
        src/app/qml/DetailView.qml
        src/app/qml/FineTuneView.qml
        src/app/qml/TunePanel.qml
        src/app/qml/RecordingPanel.qml
        src/app/qml/FileModemPanel.qml
        src/app/qml/FileModemMessages.qml
        src/app/qml/FileModemPicture.qml
        src/app/qml/FileModemWindow.qml
        src/app/qml/FileModemChoice.qml
        src/app/qml/HamDrmPanel.qml
        src/app/qml/AltModemPanel.qml
        src/app/qml/SegmentStrip.qml
        src/app/qml/CwPanel.qml
        src/app/qml/TranscriptionPanel.qml
        src/app/qml/TranscriptionWindow.qml
        src/app/qml/ReporterWindow.qml
        src/app/qml/SideWindow.qml
        src/app/qml/AudioPanel.qml
        src/app/qml/Theme.qml
        src/app/qml/SettingsDialog.qml
        src/app/qml/HintRow.qml
        src/app/qml/RelayTable.qml
        src/app/qml/KeyField.qml
        src/app/qml/ColorSchemeEditor.qml
        src/app/qml/ColorSwatch.qml
        src/app/qml/GradientBar.qml
    SOURCES
        src/app/spsc_ring.h
        src/app/audio_out.h src/app/audio_out.cpp
        src/app/rig_client.h src/app/rig_client.cpp src/app/aux_feed.h
        src/app/aux_cables.h src/app/aux_cables.cpp
        src/app/memory_rx_port.h src/app/memory_rx_port.cpp
        src/app/remote_rig.cpp
        src/app/tcp_link.h src/app/tcp_link.cpp
        src/app/radio.h src/app/radio.cpp src/app/radio_station.cpp src/app/radio_diagnostics.cpp
        src/app/radio_profiles.h src/app/radio_profiles.cpp src/app/radio_selector.cpp
        src/app/web_receiver.h src/app/web_receiver.cpp src/app/web_kiwi.h src/app/web_kiwi.cpp
        src/app/web_openwebrx.h src/app/web_openwebrx.cpp src/app/web_ubersdr.h src/app/web_ubersdr.cpp
        src/app/web_rig.h src/app/web_rig.cpp
        src/app/diagnostics.h src/app/diagnostics.cpp
        src/app/machine_info.h src/app/machine_info.cpp
        src/app/mm_page.h src/app/mm_page.cpp
        src/app/hsmodem_feed.h src/app/hsmodem_feed.cpp
        src/app/audio_in.h src/app/audio_in.cpp
        src/app/audio_devices.h src/app/audio_devices.cpp
        src/app/audio_watch.h src/app/audio_watch.cpp
        src/app/voice_keyer.h src/app/voice_keyer.cpp
        src/app/audio_file.h src/app/audio_file.cpp
        src/app/recorder.h src/app/recorder.cpp
        src/app/sstv_image.h src/app/sstv_image.cpp
        src/app/strip_picture.h src/app/strip_picture.cpp
        src/app/data_file.h src/app/data_file.cpp
        src/app/bbs_message.h src/app/bbs_message.cpp
        src/app/bbs_store.h src/app/bbs_store.cpp
        src/app/bbs_station.h src/app/bbs_station.cpp
        src/app/bbs_commands.h src/app/bbs_commands.cpp
        src/app/file_modem.h src/app/file_modem.cpp
        src/app/hamdrm.h src/app/hamdrm.cpp src/app/alt_modem.h src/app/alt_modem.cpp
        src/app/picture_view.h
        src/app/transcriber.h src/app/transcriber.cpp
        src/app/cw_reader.h src/app/cw_reader.cpp
        src/app/model_download.h src/app/model_download.cpp
        src/app/iq_recorder.h src/app/iq_recorder.cpp
        src/app/update_check.h src/app/update_check.cpp
        src/app/transmit.h src/app/transmit.cpp
        src/app/ptt_key.h src/app/ptt_key.cpp
        src/app/quit_signal.h src/app/quit_signal.cpp
        src/app/render_choice.h src/app/render_choice.cpp
        src/app/rigctld.h src/app/rigctld.cpp
        src/app/rigctld_port.h src/app/rigctld_port.cpp
        src/app/tci_protocol.h src/app/tci_protocol.cpp
        src/app/tci_server.h src/app/tci_server.cpp
        src/app/rig_mirror.h src/app/rig_mirror.cpp
        src/app/reporter.h src/app/reporter.cpp
        src/app/share_host.h src/app/share_host.cpp
        src/app/midi_map.h src/app/midi_map.cpp
        src/app/vfo_dyn.h src/app/vfo_dyn.cpp
        src/app/midi.h src/app/midi.cpp
        src/app/foot_switch.h src/app/foot_switch.cpp
        src/app/cw_keyer_input.h src/app/cw_keyer_input.cpp
        src/app/cw_paddle_input.h src/app/cw_paddle_input.cpp
        src/app/console_protocol.h src/app/console_protocol.cpp
        src/app/console_face.h src/app/console_face.cpp
        src/app/console.h src/app/console.cpp
        src/app/options_plus.h src/app/options_plus.cpp
        src/app/settings_file.h src/app/settings_file.cpp
        src/app/single_instance.h src/app/single_instance.cpp
        src/app/link_check.h src/app/link_check.cpp
        src/app/translations.h src/app/translations.cpp
        src/app/waterfall_item.h src/app/waterfall_item.cpp
        src/app/trace_item.h src/app/trace_item.cpp
        src/app/scope_colors.h src/app/scope_colors.cpp
        src/app/scope_schemes.h src/app/scope_schemes.cpp
        src/app/ui_fonts.h
)
set_source_files_properties(src/app/qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(src/app/qml/TunePanel.qml PROPERTIES QT_RESOURCE_ALIAS TunePanel.qml)
set_source_files_properties(src/app/qml/RecordingPanel.qml PROPERTIES QT_RESOURCE_ALIAS RecordingPanel.qml)
set_source_files_properties(src/app/qml/FileModemPanel.qml PROPERTIES QT_RESOURCE_ALIAS FileModemPanel.qml)
set_source_files_properties(src/app/qml/FileModemMessages.qml PROPERTIES QT_RESOURCE_ALIAS FileModemMessages.qml)
set_source_files_properties(src/app/qml/FileModemPicture.qml PROPERTIES QT_RESOURCE_ALIAS FileModemPicture.qml)
set_source_files_properties(src/app/qml/FileModemWindow.qml PROPERTIES QT_RESOURCE_ALIAS FileModemWindow.qml)
set_source_files_properties(src/app/qml/FileModemChoice.qml PROPERTIES QT_RESOURCE_ALIAS FileModemChoice.qml)
set_source_files_properties(src/app/qml/HamDrmPanel.qml PROPERTIES QT_RESOURCE_ALIAS HamDrmPanel.qml)
set_source_files_properties(src/app/qml/AltModemPanel.qml PROPERTIES QT_RESOURCE_ALIAS AltModemPanel.qml)
set_source_files_properties(src/app/qml/SegmentStrip.qml PROPERTIES QT_RESOURCE_ALIAS SegmentStrip.qml)
set_source_files_properties(src/app/qml/CwPanel.qml PROPERTIES QT_RESOURCE_ALIAS CwPanel.qml)
set_source_files_properties(src/app/qml/TranscriptionPanel.qml PROPERTIES QT_RESOURCE_ALIAS TranscriptionPanel.qml)
set_source_files_properties(src/app/qml/TranscriptionWindow.qml PROPERTIES QT_RESOURCE_ALIAS TranscriptionWindow.qml)
set_source_files_properties(src/app/qml/ReporterWindow.qml PROPERTIES QT_RESOURCE_ALIAS ReporterWindow.qml)
set_source_files_properties(src/app/qml/SideWindow.qml PROPERTIES QT_RESOURCE_ALIAS SideWindow.qml)
set_source_files_properties(src/app/qml/AudioPanel.qml PROPERTIES QT_RESOURCE_ALIAS AudioPanel.qml)
set_source_files_properties(src/app/qml/FrequencyDisplay.qml PROPERTIES QT_RESOURCE_ALIAS FrequencyDisplay.qml)
set_source_files_properties(src/app/qml/FrequencyKeypad.qml PROPERTIES QT_RESOURCE_ALIAS FrequencyKeypad.qml)
set_source_files_properties(src/app/qml/ConnectionPanel.qml PROPERTIES QT_RESOURCE_ALIAS ConnectionPanel.qml)
set_source_files_properties(src/app/qml/Section.qml PROPERTIES QT_RESOURCE_ALIAS Section.qml)
set_source_files_properties(src/app/qml/CtlSlider.qml PROPERTIES QT_RESOURCE_ALIAS CtlSlider.qml)
set_source_files_properties(src/app/qml/StepWheel.qml PROPERTIES QT_RESOURCE_ALIAS StepWheel.qml)
set_source_files_properties(src/app/qml/VfoDrag.qml PROPERTIES QT_RESOURCE_ALIAS VfoDrag.qml)
set_source_files_properties(src/app/qml/CtlCheck.qml PROPERTIES QT_RESOURCE_ALIAS CtlCheck.qml)
set_source_files_properties(src/app/qml/CtlChoice.qml PROPERTIES QT_RESOURCE_ALIAS CtlChoice.qml)
set_source_files_properties(src/app/qml/Meter.qml PROPERTIES QT_RESOURCE_ALIAS Meter.qml)
set_source_files_properties(src/app/qml/MeterBar.qml PROPERTIES QT_RESOURCE_ALIAS MeterBar.qml)
set_source_files_properties(src/app/qml/GroupToggle.qml PROPERTIES QT_RESOURCE_ALIAS GroupToggle.qml)
set_source_files_properties(src/app/qml/CallsignDisplay.qml PROPERTIES QT_RESOURCE_ALIAS CallsignDisplay.qml)
set_source_files_properties(src/app/qml/GpoButtons.qml PROPERTIES QT_RESOURCE_ALIAS GpoButtons.qml)
set_source_files_properties(src/app/qml/ClockDisplay.qml PROPERTIES QT_RESOURCE_ALIAS ClockDisplay.qml)
set_source_files_properties(src/app/qml/PeakHold.qml PROPERTIES QT_RESOURCE_ALIAS PeakHold.qml)
set_source_files_properties(src/app/qml/VoiceKeyer.qml PROPERTIES QT_RESOURCE_ALIAS VoiceKeyer.qml)
set_source_files_properties(src/app/qml/VfoBlock.qml PROPERTIES QT_RESOURCE_ALIAS VfoBlock.qml)
set_source_files_properties(src/app/qml/SpotStrip.qml PROPERTIES QT_RESOURCE_ALIAS SpotStrip.qml)
set_source_files_properties(src/app/qml/StatusStrip.qml PROPERTIES QT_RESOURCE_ALIAS StatusStrip.qml)
set_source_files_properties(src/app/qml/SplitHandle.qml PROPERTIES QT_RESOURCE_ALIAS SplitHandle.qml)
set_source_files_properties(src/app/qml/Instruments.qml PROPERTIES QT_RESOURCE_ALIAS Instruments.qml)
set_source_files_properties(src/app/qml/MmBeaconPanel.qml PROPERTIES QT_RESOURCE_ALIAS MmBeaconPanel.qml)
set_source_files_properties(src/app/qml/LinePlot.qml PROPERTIES QT_RESOURCE_ALIAS LinePlot.qml)
set_source_files_properties(src/app/qml/SMeterPlot.qml PROPERTIES QT_RESOURCE_ALIAS SMeterPlot.qml)
set_source_files_properties(src/app/qml/MemoryKeys.qml PROPERTIES QT_RESOURCE_ALIAS MemoryKeys.qml)
set_source_files_properties(src/app/qml/MemoryRxColumn.qml PROPERTIES QT_RESOURCE_ALIAS MemoryRxColumn.qml)
set_source_files_properties(src/app/qml/MemoryRxWindow.qml PROPERTIES QT_RESOURCE_ALIAS MemoryRxWindow.qml)
set_source_files_properties(src/app/qml/DetailView.qml PROPERTIES QT_RESOURCE_ALIAS DetailView.qml)
set_source_files_properties(src/app/qml/FineTuneView.qml PROPERTIES QT_RESOURCE_ALIAS FineTuneView.qml)
set_source_files_properties(src/app/qml/RigControls.qml PROPERTIES QT_RESOURCE_ALIAS RigControls.qml)
set_source_files_properties(src/app/qml/SettingsDialog.qml PROPERTIES QT_RESOURCE_ALIAS SettingsDialog.qml)
set_source_files_properties(src/app/qml/HintRow.qml PROPERTIES QT_RESOURCE_ALIAS HintRow.qml)
set_source_files_properties(src/app/qml/RelayTable.qml PROPERTIES QT_RESOURCE_ALIAS RelayTable.qml)
set_source_files_properties(src/app/qml/KeyField.qml PROPERTIES QT_RESOURCE_ALIAS KeyField.qml)
set_source_files_properties(src/app/qml/ColorSchemeEditor.qml PROPERTIES QT_RESOURCE_ALIAS ColorSchemeEditor.qml)
set_source_files_properties(src/app/qml/ColorSwatch.qml PROPERTIES QT_RESOURCE_ALIAS ColorSwatch.qml)
set_source_files_properties(src/app/qml/GradientBar.qml PROPERTIES QT_RESOURCE_ALIAS GradientBar.qml)
target_link_libraries(styxmtr_ui PRIVATE styxmtr_openjpeg styxmtr_aom styxmtr_zstddec)
target_link_libraries(styxmtr_ui PUBLIC styxmtr_service styxmtr_miniaudio styxmtr_rtmidi styxmtr_hidapi
    Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::WebSockets Qt6::WebEngineQuick)
if(WIN32)
    target_link_libraries(styxmtr_ui PUBLIC powrprof) # power plan in the error report
endif()
# The generated type registration includes the headers without folder.
target_include_directories(styxmtr_ui PRIVATE src/app)
target_compile_options(styxmtr_ui PRIVATE ${STYXMTR_WARNINGS})
# RigMirror is not ready for the public: without this option a build neither shows it
# nor sends anything. The sender itself is always built and tested (tst_rigmirror).
option(STYXMTR_RIGMIRROR "Offer RigMirror in the settings" OFF)
if(STYXMTR_RIGMIRROR)
    set_source_files_properties(src/app/radio.cpp PROPERTIES COMPILE_DEFINITIONS STYXMTR_RIGMIRROR)
endif()
# The Web-SDR stays on the author's own computers for now: nothing published on GitHub
# offers it. It is always built and tested (tst_web, tst_app).
option(STYXMTR_WEBSDR "Offer the Web-SDR as a radio (not for public releases)" OFF)
if(STYXMTR_WEBSDR)
    set_source_files_properties(src/app/radio_profiles.cpp PROPERTIES COMPILE_DEFINITIONS STYXMTR_WEBSDR)
endif()
# Bytecode only, no QML compiled to C++: Qt 6.8.3 crashed with the
# collapsible sections and tabs in AOTCompiledContext::initSetValueLookup
# (without cache the same QML ran without warning), and MSVC reported C4702 in the
# generated code. For controls the compilation brings no measurable benefit.
set_target_properties(styxmtr_ui PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

# Measure the app's receive path without UI: rig, audio at the sound card
# (muted), RADE timing. RX only, without TX permission.
add_executable(styxmtr-rx-audio-live tools/rx_audio_live.cpp)
target_link_libraries(styxmtr-rx-audio-live PRIVATE styxmtr_ui)
target_include_directories(styxmtr-rx-audio-live PRIVATE src)
target_compile_options(styxmtr-rx-audio-live PRIVATE ${STYXMTR_WARNINGS})

# Reads CW from an I/Q recording as the live path will, without a device.
add_executable(styxmtr-cw-file tools/cw_file.cpp)
target_link_libraries(styxmtr-cw-file PRIVATE styxmtr_iq)
target_include_directories(styxmtr-cw-file PRIVATE src)
target_compile_options(styxmtr-cw-file PRIVATE ${STYXMTR_WARNINGS})

# Runs a recording through the transcription as the live path does, for
# comparing models and settings without a device.
add_executable(styxmtr-transcribe-file tools/transcribe_file.cpp)
target_link_libraries(styxmtr-transcribe-file PRIVATE styxmtr_ui)
target_include_directories(styxmtr-transcribe-file PRIVATE src)
target_compile_options(styxmtr-transcribe-file PRIVATE ${STYXMTR_WARNINGS})

# Decodes digital SSTV (HamDRM) from a recording, without a device.
add_executable(styxmtr-hamdrm-file tools/hamdrm_file.cpp)
target_link_libraries(styxmtr-hamdrm-file PRIVATE styxmtr_ui)
target_include_directories(styxmtr-hamdrm-file PRIVATE src)
target_compile_options(styxmtr-hamdrm-file PRIVATE ${STYXMTR_WARNINGS})

# The own data mode: makes and decodes recordings and measures it, without a device.
add_executable(styxmtr-datalink-file tools/datalink_file.cpp)
target_link_libraries(styxmtr-datalink-file PRIVATE styxmtr_ui)
target_include_directories(styxmtr-datalink-file PRIVATE src)
target_compile_options(styxmtr-datalink-file PRIVATE ${STYXMTR_WARNINGS})

# Translates lines of text as the transcription does, for comparing with the
# reference (tools/export_opus_mt.py) and for timing.
add_executable(styxmtr-translate-text tools/translate_text.cpp)
target_link_libraries(styxmtr-translate-text PRIVATE styxmtr_dsp)
target_include_directories(styxmtr-translate-text PRIVATE src)
target_compile_options(styxmtr-translate-text PRIVATE ${STYXMTR_WARNINGS})

# Program icon of the .exe (logo).
if(WIN32)
    set(STYXMTR_RC src/app/styxmtr.rc)
endif()
# macOS: an .app bundle with its own Info.plist (microphone, local network) and
# icon; tools/build_release_mac.sh adds Qt, service and libraries.
if(APPLE)
    set(STYXMTR_ICNS ${CMAKE_SOURCE_DIR}/packaging/macos/styxmtr.icns)
    if(EXISTS ${STYXMTR_ICNS})
        set_source_files_properties(${STYXMTR_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set(STYXMTR_RC ${STYXMTR_ICNS})
    endif()
endif()
qt_add_executable(styxmtr WIN32 MACOSX_BUNDLE src/app/main.cpp ${STYXMTR_RC})
target_link_libraries(styxmtr PRIVATE styxmtr_ui styxmtr_uiplugin)
target_compile_options(styxmtr PRIVATE ${STYXMTR_WARNINGS})
if(APPLE)
    set_target_properties(styxmtr PROPERTIES
        OUTPUT_NAME StyXmtr
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}${STYXMTR_PRERELEASE}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}${STYXMTR_PRERELEASE}")
endif()

# -- Tests ---------------------------------------------------------------------
enable_testing()
# Qt Test's plain text log does not reach a pipe on Windows, so ctest would show
# nothing of a failed test. TAP does, with message, file and line of a failure.
set(STYXMTR_TEST_ARGS -o -,tap)
# Golden reference data for tst_dsp (generated in the sister project AdalmPluto).
# If they are missing, tst_dsp skips these comparisons with a message.
set(STYXMTR_GOLDEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../AdalmPluto/contract/golden" CACHE PATH
    "Golden reference data for tst_dsp (optional)")
foreach(name tst_json tst_wire_examples)
    add_executable(${name} tests/${name}.cpp)
    target_link_libraries(${name} PRIVATE styxmtr_wire Qt6::Test)
    target_compile_options(${name} PRIVATE ${STYXMTR_WARNINGS})
    target_compile_definitions(${name} PRIVATE
        STYXMTR_CONTRACT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contract")
    add_test(NAME ${name} COMMAND ${name} ${STYXMTR_TEST_ARGS})
endforeach()

foreach(name tst_core tst_rtl tst_airspyhf tst_ptt tst_dsp tst_rig tst_pathcheck tst_txcal tst_translation tst_hamdrm tst_datalink tst_cw)
    add_executable(${name} tests/${name}.cpp tests/memory_backend.h)
    target_link_libraries(${name} PRIVATE styxmtr_service styxmtr_pathcheck Qt6::Test)
    target_compile_options(${name} PRIVATE ${STYXMTR_WARNINGS})
    target_compile_definitions(${name} PRIVATE
        STYXMTR_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
        STYXMTR_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests"
        STYXMTR_CONTRACT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contract"
        STYXMTR_GOLDEN_DIR="${STYXMTR_GOLDEN_DIR}")
    add_test(NAME ${name} COMMAND ${name} ${STYXMTR_TEST_ARGS})
endforeach()
# The model file as it lies in the source.
target_compile_definitions(tst_cw PRIVATE STYXMTR_MODEL_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src/app/models")

# The Reed-Solomon decoder of the HamDRM receiver is tested directly.
target_include_directories(tst_hamdrm SYSTEM PRIVATE third_party/onair_hamdrm/src third_party/onair_hamdrm/include)

# Pictures of digital SSTV, intact and damaged.
add_executable(tst_sstv_image tests/tst_sstv_image.cpp)
target_link_libraries(tst_sstv_image PRIVATE styxmtr_ui Qt6::Test)
target_compile_options(tst_sstv_image PRIVATE ${STYXMTR_WARNINGS})
target_compile_definitions(tst_sstv_image PRIVATE STYXMTR_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME tst_sstv_image COMMAND tst_sstv_image ${STYXMTR_TEST_ARGS})

# Pictures of the ALT-Modem: a preview and strips, with parts missing.
add_executable(tst_strip_picture tests/tst_strip_picture.cpp)
target_link_libraries(tst_strip_picture PRIVATE styxmtr_ui Qt6::Test)
target_compile_options(tst_strip_picture PRIVATE ${STYXMTR_WARNINGS})
add_test(NAME tst_strip_picture COMMAND tst_strip_picture ${STYXMTR_TEST_ARGS})

# The BBS: messages, store, commands, and stations talking to each other.
add_executable(tst_bbs tests/tst_bbs.cpp)
target_link_libraries(tst_bbs PRIVATE styxmtr_ui Qt6::Test)
target_compile_options(tst_bbs PRIVATE ${STYXMTR_WARNINGS})
add_test(NAME tst_bbs COMMAND tst_bbs ${STYXMTR_TEST_ARGS})

# RigMirror: what goes out, and the sender against a server on this computer.
add_executable(tst_rigmirror tests/tst_rigmirror.cpp)
target_link_libraries(tst_rigmirror PRIVATE styxmtr_ui Qt6::Test)
target_compile_options(tst_rigmirror PRIVATE ${STYXMTR_WARNINGS})
add_test(NAME tst_rigmirror COMMAND tst_rigmirror ${STYXMTR_TEST_ARGS})

# The StyXmtr-Reporter: when it reports, against a server on this computer.
add_executable(tst_reporter tests/tst_reporter.cpp)
target_link_libraries(tst_reporter PRIVATE styxmtr_ui Qt6::Test)
target_compile_options(tst_reporter PRIVATE ${STYXMTR_WARNINGS})
add_test(NAME tst_reporter COMMAND tst_reporter ${STYXMTR_TEST_ARGS})

# The Web-SDR as a radio, against servers on this computer.
add_executable(tst_web tests/tst_web.cpp tests/fake_web_sdr.h)
target_link_libraries(tst_web PRIVATE styxmtr_ui Qt6::Test Qt6::WebSockets)
target_compile_options(tst_web PRIVATE ${STYXMTR_WARNINGS})
add_test(NAME tst_web COMMAND tst_web ${STYXMTR_TEST_ARGS})

# The UI without a screen: offscreen and software rendering.
add_executable(tst_app
    tests/tst_app/tst_app.h tests/tst_app/main.cpp
    tests/tst_app/audio.cpp tests/tst_app/radio.cpp tests/tst_app/main_window.cpp
    tests/tst_app/settings.cpp tests/tst_app/remote.cpp tests/tst_app/cw_midi.cpp
    tests/tst_app/console.cpp tests/tst_app/views.cpp tests/tst_app/layout.cpp
    tests/tst_app/recorder.cpp tests/tst_app/hamdrm.cpp tests/tst_app/alt_modem.cpp
    tests/tst_app/tci.cpp tests/tst_app/rig_mirror.cpp tests/tst_app/reporter.cpp tests/tst_app/cw_reader.cpp
    tests/tst_app/radio_selector.cpp)
target_link_libraries(tst_app PRIVATE styxmtr_ui styxmtr_uiplugin Qt6::Test Qt6::WebSockets)
target_compile_definitions(tst_app PRIVATE STYXMTR_SERVICE_EXE="$<TARGET_FILE:styxmtr-service>"
    STYXMTR_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
add_dependencies(tst_app styxmtr-service)
target_compile_options(tst_app PRIVATE ${STYXMTR_WARNINGS})
add_test(NAME tst_app COMMAND tst_app ${STYXMTR_TEST_ARGS})
set_tests_properties(tst_app PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
