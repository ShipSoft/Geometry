// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <GeoModelKernel/GeoPhysVol.h>

namespace SHiP::geometry {

/**
 * @brief Main geometry builder for the SHiP detector
 */
class DetectorBuilder {
   public:
    DetectorBuilder();
    ~DetectorBuilder();

    /**
     * @brief Build the complete SHiP detector geometry
     *
     * Whatever the subsystems publish is discarded; use
     * assembleGeometry(Publishers&) to write the published volumes into a .db.
     *
     * @return Pointer to the world physical volume
     */
    [[nodiscard]] GeoPhysVol* build();
};

}  // namespace SHiP::geometry
