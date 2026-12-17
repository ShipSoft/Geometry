# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) CERN for the benefit of the SHiP Collaboration

ship_add_subsystem(CalorimeterLhcb)

# The public headers take the dimensions of the ECAL's bars and fibres from
# CalorimeterConstants.h. Only the header is used: there is no link dependency
# on the Calorimeter library.
target_include_directories(
    ship_geometry_calorimeterlhcb
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/subsystems/Calorimeter/include>
)
