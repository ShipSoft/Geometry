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
 * @brief Builds the SBT steel H-beam supporting structure into @p mother.
 *
 * Ports the standalone SBTStructureBuilder: a rectangular frustum of HEA 260
 * H-beams (each modelled as three GeoBox siblings) comprising vertical
 * columns, segmented corner beams, top/bottom longitudinal beams and
 * top/bottom cross-beams. All pieces are placed as direct children of
 * @p mother (a flat architecture the clash-avoidance logic depends on).
 */
class SBTStructureBuilder {
   public:
    /// Build the structure. @p steel is the absorber material; the frustum
    /// and H-beam parameters come from SBTConstants.h; @p tag is the
    /// volume-name prefix.
    /// @throws std::invalid_argument if !sbt::isWellFormed(params).
    static void build(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoMaterial>& steel,
                      const std::string& tag = "/SHiP/decay_volume/sbt/structure",
                      const sbt::SBTParams& params = sbt::kSBT);
};

}  // namespace SHiP::geometry
