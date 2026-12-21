# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) CERN for the benefit of the SHiP Collaboration

cmake_minimum_required(VERSION 3.16)

project(
    SHiPGeometry
    VERSION 0.3.0
    DESCRIPTION "SHiP detector geometry implementation using GeoModel"
    LANGUAGES CXX
)

# C++23: required by Phlex
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# clang-tidy replays these commands; see .github/workflows/clang-tidy.yml.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BUILD_SHARED_LIBS "Build shared libraries by default" ON)

# Find GeoModel packages
find_package(GeoModelCore 6.34 REQUIRED)
find_package(GeoModelIO 6.34 REQUIRED)
find_package(mp-units 2.5 CONFIG REQUIRED)
find_package(SQLite3 REQUIRED)
# Logging. PRIVATE to the executables: keeping spdlog out of ship_geometry's
# public interface means downstream consumers do not inherit the dependency.
find_package(spdlog REQUIRED)
# Compatibility shim recommended by CMake's FindSQLite3 docs: older CMake
# (< 4.3) only defines SQLite::SQLite3; newer CMake defines SQLite3::SQLite3
# and marks the old name deprecated. Adding the alias lets us use the new
# canonical name unconditionally.
if(NOT TARGET SQLite3::SQLite3)
    add_library(SQLite3::SQLite3 ALIAS SQLite::SQLite3)
endif()

# Testing
include(CTest)
if(BUILD_TESTING)
    find_package(Catch2 3 REQUIRED)
endif()

# Installation directory layout. Included before add_subdirectory(...) so
# subsystem CMakeLists can reference CMAKE_INSTALL_DATADIR / _BINDIR /
# _LIBDIR / _INCLUDEDIR in their own install() rules.
include(GNUInstallDirs)

# The single source of truth for the subsystem list: drives the subdirectory
# walk, the exported-target set, and the header-install loop below.
set(SHIP_SUBSYSTEMS
    Cavern
    Target
    MuonShield
    NeutrinoDetector
    Magnet
    DecayVolume
    Trackers
    Calorimeter
    CalorimeterLhcb
    UpstreamTagger
    TimingDetector
)

# The subsystems they register. Most libraries register one, named after the
# directory; the trackers have a container on each side of the magnet.
set(SHIP_REGISTERED_SUBSYSTEMS ${SHIP_SUBSYSTEMS})
list(REMOVE_ITEM SHIP_REGISTERED_SUBSYSTEMS Trackers)
list(APPEND SHIP_REGISTERED_SUBSYSTEMS TrackersUpstream TrackersDownstream)

# Target names for the libraries in SHIP_SUBSYSTEMS. The libraries are ship_geometry_<name> rather
# than <Name> so that a source build does not put a target called Target or
# Magnet in the consumer's global namespace; see cmake/ShipAddSubsystem.cmake.
set(SHIP_SUBSYSTEM_TARGETS "")
foreach(subsys ${SHIP_SUBSYSTEMS})
    string(TOLOWER ${subsys} _subsys_lower)
    list(APPEND SHIP_SUBSYSTEM_TARGETS ship_geometry_${_subsys_lower})
endforeach()
unset(_subsys_lower)

# ship_add_subsystem(): the shared recipe each subsystem CMakeLists calls.
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(ShipAddSubsystem)

# Add subdirectories
add_subdirectory(src)
add_subdirectory(subsystems)
add_subdirectory(apps)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# ----------------------------------------------------------------------------
# Installation
# ----------------------------------------------------------------------------

include(CMakePackageConfigHelpers)

# Export all targets (main library + subsystem libraries)
install(
    TARGETS ship_geometry ${SHIP_SUBSYSTEM_TARGETS}
    EXPORT SHiPGeometryTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Install main headers
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Install subsystem headers (needed for transitive include dirs in exported targets)
foreach(subsys ${SHIP_SUBSYSTEMS})
    install(
        DIRECTORY subsystems/${subsys}/include/SHiP
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
    # The pre-0.3.0 bare-subsystem path, kept as forwarding headers until 0.4.0.
    # Newer subsystems never had it, and installing a directory that does not
    # exist is an error.
    set(_legacy_headers subsystems/${subsys}/include/${subsys})
    if(IS_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/${_legacy_headers})
        install(
            DIRECTORY ${_legacy_headers}
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        )
    endif()
endforeach()
unset(_legacy_headers)

# Install the export targets file
install(
    EXPORT SHiPGeometryTargets
    FILE SHiPGeometryTargets.cmake
    NAMESPACE SHiP::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SHiPGeometry
)

# Generate package config
configure_package_config_file(
    cmake/SHiPGeometryConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/SHiPGeometryConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SHiPGeometry
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/SHiPGeometryConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(
    FILES
        ${CMAKE_CURRENT_BINARY_DIR}/SHiPGeometryConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/SHiPGeometryConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SHiPGeometry
)
