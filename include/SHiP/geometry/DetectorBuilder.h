// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

class GeoPhysVol;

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
     * Subsystems publish volumes for readers such as ACTS into the
     * PublishingScope open on this thread, if any; to write those into a .db,
     * open one around this call (see Publishing.h).
     *
     * @return Pointer to the world physical volume
     */
    [[nodiscard]] GeoPhysVol* build();
};

}  // namespace SHiP::geometry
