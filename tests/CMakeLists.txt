# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) CERN for the benefit of the SHiP Collaboration

include(Catch)

add_executable(test_builder test_builder.cpp)
target_link_libraries(test_builder PRIVATE ship_geometry Catch2::Catch2WithMain)
catch_discover_tests(test_builder)

add_executable(test_materials test_materials.cpp)
target_link_libraries(
    test_materials
    PRIVATE ship_geometry Catch2::Catch2WithMain
)
catch_discover_tests(test_materials)

add_executable(test_consistency test_consistency.cpp)
target_link_libraries(
    test_consistency
    PRIVATE ship_geometry Catch2::Catch2WithMain
)
catch_discover_tests(test_consistency)

add_executable(test_placement test_placement.cpp)
target_link_libraries(
    test_placement
    PRIVATE ship_geometry Catch2::Catch2WithMain
)
catch_discover_tests(test_placement)

add_executable(test_publishing test_publishing.cpp)
target_link_libraries(
    test_publishing
    PRIVATE ship_geometry Catch2::Catch2WithMain
)
catch_discover_tests(test_publishing)

add_executable(test_registry test_registry.cpp)
target_link_libraries(
    test_registry
    PRIVATE ship_geometry Catch2::Catch2WithMain
)
# Hand the test the build's subsystem list, so that a subsystem which is linked
# but never calls REGISTER_SUBSYSTEM fails the test instead of silently
# vanishing from the geometry.
list(JOIN SHIP_REGISTERED_SUBSYSTEMS "," _ship_subsystems_csv)
target_compile_definitions(
    test_registry
    PRIVATE "SHIP_EXPECTED_SUBSYSTEMS=\"${_ship_subsystems_csv}\""
)
catch_discover_tests(test_registry)

# Integration test: build the geometry into SQLite and read it back.
add_test(
    NAME BuildAndReadBack
    COMMAND
        bash -c
        "\"$<TARGET_FILE:build_geometry>\" -o ship_test_readback.db &&
    \"$<TARGET_FILE:validate_geometry>\" ship_test_readback.db"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)
set_tests_properties(BuildAndReadBack PROPERTIES FIXTURES_SETUP geometry_db)

# validate_geometry must fail on a missing database, and must not create it.
# Require status 1: a crash, or a binary that does not start (126/127), would
# also leave no file behind.
add_test(
    NAME ValidateRejectsMissingDb
    COMMAND
        bash -c
        "\"$<TARGET_FILE:validate_geometry>\" does_not_exist.db; test $? -eq 1 && test ! -e does_not_exist.db"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# The database says which configuration it holds.
add_test(
    NAME GeometryIdentityRecorded
    COMMAND validate_geometry ship_test_readback.db
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)
set_tests_properties(
    GeometryIdentityRecorded
    PROPERTIES
        FIXTURES_REQUIRED geometry_db
        PASS_REGULAR_EXPRESSION "configuration: hcal-ship-v1"
)

# The same for the configuration that is not the default. grep rather than
# PASS_REGULAR_EXPRESSION, which would ignore a failing validate_geometry.
add_test(
    NAME BuildAndReadBackHcalLhcb
    COMMAND
        bash -c
        "set -o pipefail
    \"$<TARGET_FILE:build_geometry>\" --config hcal-lhcb-v1 -o ship_test_hcal_lhcb.db &&
    \"$<TARGET_FILE:validate_geometry>\" ship_test_hcal_lhcb.db | tee validate_hcal_lhcb.log &&
    grep -q 'configuration: hcal-lhcb-v1' validate_hcal_lhcb.log"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# A subsystem in its local frame is told apart from one placed in the world.
add_test(
    NAME GeometryIdentityStandalone
    COMMAND
        bash -c
        "set -o pipefail
    \"$<TARGET_FILE:build_geometry>\" --standalone Target -o ship_test_standalone.db &&
    \"$<TARGET_FILE:validate_geometry>\" ship_test_standalone.db | tee validate_standalone.log &&
    grep -qx 'configuration: standalone' validate_standalone.log &&
    \"$<TARGET_FILE:build_geometry>\" Target -o ship_test_custom.db &&
    \"$<TARGET_FILE:validate_geometry>\" ship_test_custom.db | tee validate_custom.log &&
    grep -qx 'configuration: custom' validate_custom.log"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Overlap check: run gmclash (Geant4 CheckOverlaps) on the geometry that
# BuildAndReadBack wrote, and compare its report with known_clashes.json. With
# 100 random points per volume this takes a few minutes; skip it with
# `ctest -LE overlap`. After an intended change, refresh the list with
# check_clashes.py --update (see the script).
#
# x86_64 only: the geometry is the same everywhere, but the random points
# gmclash samples are not, so on aarch64 Geant4 reports other partners and
# depths for the same clashing volumes. The check matches clashes by volume
# and only warns on depth, so this may no longer matter, but it has not been
# tried on aarch64.
find_program(GMCLASH_EXECUTABLE gmclash)
find_package(Python3 COMPONENTS Interpreter)
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    message(STATUS "OverlapCheck runs on x86_64 only")
elseif(GMCLASH_EXECUTABLE AND Python3_Interpreter_FOUND)
    add_test(
        NAME OverlapCheck
        COMMAND
            bash -c
            "rm -f gmclash_report.json &&
    \"${GMCLASH_EXECUTABLE}\" -g ship_test_readback.db -n 100 -o gmclash_report.json > gmclash.log 2>&1 ||
    { tail -n 50 gmclash.log; exit 1; }
    \"${Python3_EXECUTABLE}\" \"${CMAKE_CURRENT_SOURCE_DIR}/check_clashes.py\" gmclash_report.json \"${CMAKE_CURRENT_SOURCE_DIR}/known_clashes.json\""
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    )
    set_tests_properties(
        OverlapCheck
        PROPERTIES FIXTURES_REQUIRED geometry_db LABELS overlap TIMEOUT 1800
    )
    # hcal-lhcb-v1 differs from the geometry above only in its calorimeter, so
    # that is checked on its own. Layout.h checks its container against the
    # other subsystems.
    add_test(
        NAME OverlapCheckCalorimeterLhcb
        COMMAND
            bash -c
            "rm -f gmclash_calorimeter_lhcb.json &&
    \"$<TARGET_FILE:build_geometry>\" --standalone CalorimeterLhcb -o calorimeter_lhcb.db &&
    \"${GMCLASH_EXECUTABLE}\" -g calorimeter_lhcb.db -n 100 -o gmclash_calorimeter_lhcb.json > gmclash_calorimeter_lhcb.log 2>&1 ||
    { tail -n 50 gmclash_calorimeter_lhcb.log; exit 1; }
    \"${Python3_EXECUTABLE}\" \"${CMAKE_CURRENT_SOURCE_DIR}/check_clashes.py\" gmclash_calorimeter_lhcb.json \"${CMAKE_CURRENT_SOURCE_DIR}/known_clashes_calorimeter_lhcb.json\""
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    )
    set_tests_properties(
        OverlapCheckCalorimeterLhcb
        PROPERTIES LABELS overlap TIMEOUT 1800
    )
else()
    message(WARNING "gmclash or Python 3 not found: no OverlapCheck test")
endif()

# libship_geometry's own DT_NEEDED must list every subsystem, or a consumer that
# does not link it through CMake (dlopen, plain -lship_geometry) gets an empty
# registry. See the link-anchor note in src/CMakeLists.txt. Only meaningful for
# shared libraries, and the RTLD_NOLOAD lookup by soname is ELF-specific.
if(BUILD_SHARED_LIBS AND UNIX AND NOT APPLE)
    add_executable(test_dt_needed test_dt_needed.cpp)
    target_link_libraries(test_dt_needed PRIVATE ${CMAKE_DL_LIBS})
    add_dependencies(test_dt_needed ship_geometry)
    set(_subsystem_sonames "")
    foreach(subsys ${SHIP_SUBSYSTEM_TARGETS})
        list(APPEND _subsystem_sonames "$<TARGET_SONAME_FILE_NAME:${subsys}>")
    endforeach()
    add_test(
        NAME SubsystemsInDtNeeded
        COMMAND
            test_dt_needed $<TARGET_FILE:ship_geometry> ${_subsystem_sonames}
    )
endif()
