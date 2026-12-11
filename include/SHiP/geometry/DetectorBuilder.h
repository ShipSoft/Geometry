// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Publishing.h"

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
     * Whatever the subsystems publish is discarded; use build(Publishers&) to
     * write the published volumes into a .db.
     *
     * @return Pointer to the world physical volume
     */
    [[nodiscard]] GeoPhysVol* build();

    /**
     * @brief Build the complete SHiP detector geometry, collecting the volumes
     * that subsystems publish for readers such as ACTS (see Publishing.h).
     *
     * @param publishers Receives the published volumes.
     * @return Pointer to the world physical volume
     */
    [[nodiscard]] GeoPhysVol* build(Publishers& publishers);
};

}  // namespace SHiP::geometry
