// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

namespace SHiP::geometry::detail {

/**
 * @brief Reference every subsystem library, so the linker keeps them all.
 *
 * Does nothing at run time. Defined in the LinkSubsystems.cpp that
 * src/CMakeLists.txt generates from SHIP_SUBSYSTEMS; the registry entry points
 * call it so that a static link also pulls that object, and through it every
 * subsystem's registration, into the executable.
 */
void linkSubsystems();

/**
 * @brief Reference Publishing.cpp from linkSubsystems(), so a static link keeps it.
 *
 * Does nothing. Subsystems call publish() but do not link ship_geometry, and an
 * executable that only builds the detector never names it either; without this
 * a static link would leave publish() undefined.
 */
void linkPublishing();

}  // namespace SHiP::geometry::detail
