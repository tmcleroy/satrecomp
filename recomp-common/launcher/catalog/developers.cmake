# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
#
# recomp_catalog_developers(GAMES_FOLDER OUT): writes OUT, a C++ table of who made each game, {"id", "Name||Name"}, from
# the `developer` of every GAMES_FOLDER/<id>/game.toml (README.md here). launcher.cmake calls it for LAUNCHER_CATALOG;
# the launcher's Developer filter reads it. Written again when one of the files changes or a game is added.
# As a script, for test.sh: cmake -DFOLDER=... -DOUT=... -P developers.cmake
function(recomp_catalog_developers folder out)
    if(CMAKE_SCRIPT_MODE_FILE) # (test.sh)
        file(GLOB entries "${folder}/*/game.toml")
    else()
        file(GLOB entries CONFIGURE_DEPENDS "${folder}/*/game.toml")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${entries})
    endif()
    if(NOT entries)
        message(FATAL_ERROR "LAUNCHER_CATALOG: no */game.toml in ${folder}")
    endif()
    set(table "")
    foreach(entry IN LISTS entries)
        file(READ "${entry}" text)
        get_filename_component(id "${entry}" DIRECTORY)
        get_filename_component(id "${id}" NAME)
        # (a list of plain "strings", on one line or several; anything else is an error, not a game left out)
        if(NOT "\n${text}" MATCHES "\n[ \t]*developer[ \t]*=[ \t]*\\[([ \t\r\n]*\"[^\"\\\\\n]+\"([ \t\r\n]*,[ \t\r\n]*\"[^\"\\\\\n]+\")*[ \t\r\n]*,?[ \t\r\n]*)\\]")
            message(FATAL_ERROR "${entry}: no developer = [\"Name\"] in it")
        endif()
        string(REGEX REPLACE "\"[ \t\r\n]*,[ \t\r\n]*\"" "||" names "${CMAKE_MATCH_1}")
        string(REGEX REPLACE "^[ \t\r\n]*\"|\"[ \t\r\n]*,?[ \t\r\n]*$" "" names "${names}")
        string(APPEND table "{\"${id}\", \"${names}\"},\n")
    endforeach()
    file(CONFIGURE OUTPUT "${out}" CONTENT "@table@" @ONLY)
endfunction()
if(CMAKE_SCRIPT_MODE_FILE AND FOLDER)
    recomp_catalog_developers("${FOLDER}" "${OUT}")
endif()
