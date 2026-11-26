// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace SHiP::geometry {

/// Which transverse axis the bars are replicated along.
enum class BarAxis : std::uint8_t { AlongX, AlongY };

/**
 * @brief Places an array of identical scintillator bars into a mother volume.
 *
 * Bars share a single GeoLogVol (reuse). They are spaced at @p pitch
 * centre-to-centre, centred on the mother origin in the transverse plane,
 * and all placed at @p zCenter along Z (local coordinates).
 */
namespace calo_bar {

void placeLayer(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoLogVol>& barLog,
                units::LengthMm pitch, int nBars, units::LengthMm zCenter,
                std::string_view tagPrefix, int layerIndex, BarAxis axis,
                const std::string& nameSuffix = "");

}  // namespace calo_bar

}  // namespace SHiP::geometry
