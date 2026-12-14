// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <GeoModelKernel/GeoIntrusivePtr.h>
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
     * @return The world physical volume, freed with the last
     *         GeoIntrusivePtr to it
     */
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build();
};

}  // namespace SHiP::geometry
