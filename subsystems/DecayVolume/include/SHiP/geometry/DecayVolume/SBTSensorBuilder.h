// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/DecayVolume/SBTConstants.h"

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoMaterial.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <string>

namespace SHiP::geometry {

/**
 * @brief Builds the SBT scintillator sensor containers into @p mother.
 *
 * Ports the standalone SBTSensorBuilder: ~130 GeoTrap containers (side and
 * top/bottom faces of the frustum), each holding 7 aluminium walls and 6 LAB
 * cells stacked along Z. Containers are Z-split at the column front-flange
 * edge and inset per-face so that, in the flat (non-hierarchical) layout,
 * neighbouring volumes keep a real air gap.
 */
class SBTSensorBuilder {
   public:
    /// Build the sensors. @p alMat is the aluminium wall material, @p labMat
    /// the LAB cell material; the frustum/sensor parameters come from
    /// SBTConstants.h.
    /// @throws std::invalid_argument if !sbt::isWellFormed(params), or if the
    /// cell-wall stack is not shorter than either Z-split container piece.
    static void build(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoMaterial>& alMat,
                      const GeoIntrusivePtr<const GeoMaterial>& labMat,
                      const std::string& tag = "/SHiP/decay_volume/sbt/sensors",
                      const sbt::SBTParams& params = sbt::kSBT);
};

}  // namespace SHiP::geometry
