# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
#
# stb_image (public domain or MIT, Sean Barrett), for own_pictures.cpp: its JPEG, BMP and GIF readers. Downloaded, the same archive as
# the launcher's (launcher/launcher.cmake: a port that builds both in one project downloads it once). A port:
#
#   include(recomp-common/own_pictures.cmake)
#   recomp_own_pictures(<target>)      (every program that compiles recomp-common/own_pictures.cpp)
include_guard(GLOBAL)
include(FetchContent)
FetchContent_Declare(stb
    URL https://github.com/nothings/stb/archive/21866938dc8288aec83f31bb02e655a0d3847cd7.tar.gz
        https://codeload.github.com/nothings/stb/tar.gz/21866938dc8288aec83f31bb02e655a0d3847cd7
    URL_HASH SHA256=53acae7521c3456309e5ca44a738819040e2c458b1a8e808d2950abbea5e146c
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(stb) # (its headers only: it has no CMakeLists.txt)
set(RECOMP_STB_FOLDER "${stb_SOURCE_DIR}" CACHE INTERNAL "stb's headers (recomp-common/own_pictures.cmake)")

function(recomp_own_pictures target)
    target_include_directories(${target} SYSTEM PRIVATE "${RECOMP_STB_FOLDER}")
endfunction()
