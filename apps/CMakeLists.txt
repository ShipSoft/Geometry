# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) CERN for the benefit of the SHiP Collaboration

# The commit that build_geometry records in the databases it writes. A target
# without a dependency runs on every build, so the hash cannot go stale.
set(_git_info_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_target(
    ship_geometry_git_info
    COMMAND
        ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
        -DTEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/GitInfo.h.in
        -DOUTPUT=${_git_info_dir}/GitInfo.h -P
        ${PROJECT_SOURCE_DIR}/cmake/GitInfo.cmake
    BYPRODUCTS ${_git_info_dir}/GitInfo.h
    COMMENT "Looking up the commit"
    VERBATIM
)

add_executable(build_geometry build_geometry.cpp GeometryIdentity.cpp)
add_dependencies(build_geometry ship_geometry_git_info)
target_include_directories(build_geometry PRIVATE ${_git_info_dir})
target_compile_definitions(
    build_geometry
    PRIVATE SHIP_GEOMETRY_VERSION="${PROJECT_VERSION}"
)
target_link_libraries(
    build_geometry
    PRIVATE
        ship_geometry
        GeoModelCore::GeoModelKernel
        GeoModelIO::GeoModelDBManager
        GeoModelIO::GeoModelWrite
        SQLite3::SQLite3
        spdlog::spdlog
)

add_executable(validate_geometry validate_geometry.cpp)
target_link_libraries(validate_geometry PRIVATE SQLite3::SQLite3)

install(
    TARGETS build_geometry validate_geometry
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
