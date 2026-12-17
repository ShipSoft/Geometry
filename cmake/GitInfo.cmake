# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) CERN for the benefit of the SHiP Collaboration

# Writes the commit this source tree is at into a header:
#
#   cmake -DSOURCE_DIR=<tree> -DTEMPLATE=<in> -DOUTPUT=<header> -P GitInfo.cmake
#
# Run on every build rather than at configure time, where the hash would go
# stale with the next commit. configure_file() leaves an unchanged header alone,
# so nothing is rebuilt needlessly.
#
# SHIP_GIT_COMMIT    full hash, or "unknown"
# SHIP_GIT_MODIFIED  "yes" with uncommitted changes or untracked files, "no"
#                    without, "unknown" if there is no git checkout to compare

set(SHIP_GIT_COMMIT "unknown")
set(SHIP_GIT_MODIFIED "unknown")

# Only a checkout of this repository itself: an unpacked tarball inside some
# other checkout must not report that one's commit.
if(EXISTS "${SOURCE_DIR}/.git")
    find_package(Git QUIET)
    if(GIT_EXECUTABLE)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
            WORKING_DIRECTORY "${SOURCE_DIR}"
            RESULT_VARIABLE _result
            OUTPUT_VARIABLE _commit
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if(_result EQUAL 0)
            set(SHIP_GIT_COMMIT "${_commit}")
            # Said explicitly: status.showUntrackedFiles in the user's own Git
            # settings could hide them. Ignored files do not count.
            execute_process(
                COMMAND
                    "${GIT_EXECUTABLE}" status --porcelain
                    --untracked-files=normal
                WORKING_DIRECTORY "${SOURCE_DIR}"
                RESULT_VARIABLE _result
                OUTPUT_VARIABLE _changes
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(_result EQUAL 0)
                if("${_changes}" STREQUAL "")
                    set(SHIP_GIT_MODIFIED "no")
                else()
                    set(SHIP_GIT_MODIFIED "yes")
                endif()
            endif()
        endif()
    endif()
elseif(EXISTS "${SOURCE_DIR}/.git_archival.txt")
    # Filled in by `git archive`; see .gitattributes.
    file(READ "${SOURCE_DIR}/.git_archival.txt" _archival)
    if("${_archival}" MATCHES "commit: ([0-9a-f]+)")
        set(SHIP_GIT_COMMIT "${CMAKE_MATCH_1}")
    endif()
endif()

configure_file("${TEMPLATE}" "${OUTPUT}" @ONLY)
