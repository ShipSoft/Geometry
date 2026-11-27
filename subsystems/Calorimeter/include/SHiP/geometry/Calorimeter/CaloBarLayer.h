// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>

#include <cstdint>
#include <string_view>

namespace SHiP::geometry {

/// Which transverse axis the bars are replicated along.
enum class BarAxis : std::uint8_t { AlongX, AlongY };

/// Layers of identical scintillator bars.
namespace calo_bar {

/**
 * @brief Builds an envelope filled with one layer of bars, to be placed any
 * number of times.
 *
 * All calorimeter bar layers of one type are identical, so the calorimeter
 * builds each type once and places it in every slot. The bars fill
 * @p envLog at @p pitch, centred on its origin; bar @p i is named
 * `{barTag}_B{i}` and carries copy number @p i. The layer and module come
 * from the envelope's placement.
 */
GeoIntrusivePtr<GeoPhysVol> makeLayer(const GeoIntrusivePtr<const GeoLogVol>& envLog,
                                      const GeoIntrusivePtr<const GeoLogVol>& barLog,
                                      units::LengthMm pitch, int nBars, BarAxis axis,
                                      std::string_view barTag);

}  // namespace calo_bar

}  // namespace SHiP::geometry
