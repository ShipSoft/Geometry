// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbConstants.h"
#include "SHiP/geometry/SubsystemDescriptor.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoPhysVol.h>

namespace SHiP::geometry {

class Materials;

/**
 * @brief Factory for the calorimeter with the LHCb-type HCAL.
 *
 * A complete calorimeter: SplitCal ECAL, lead and iron absorbers, SPD, a wall
 * of LHCb outer HCAL modules, more iron and the PS, in one air container
 * (CalorimeterLhcbConstants.h). It takes the place of Calorimeter and is used
 * by the configurations that list it instead (Configurations.h).
 *
 * Every sensitive volume carries a unique id, see CalorimeterLhcbChannels.h.
 */
class CalorimeterLhcbFactory {
   public:
    /// Construct the factory against the shared materials catalogue.
    explicit CalorimeterLhcbFactory(const Materials& materials);
    ~CalorimeterLhcbFactory() = default;

    /**
     * @brief This subsystem's self-description (name, node, id, placement).
     *
     * The container starts at the ECAL front face of integration layout
     * 2026-2, z = 96.87 m, and ends at 102.49 m.
     */
    static constexpr SubsystemDescriptor descriptor() {
        using units::gm;
        return {.name = "CalorimeterLhcb",
                .node = "/SHiP/calorimeter_lhcb",
                .id = 10,
                .x_mm = 0.0,
                .y_mm = 0.0,
                .z_mm = gm(calo_lhcb::kContainerCentreZ),
                .isWorld = false};
    }

    /// Build the calorimeter; returns the air container.
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build() const;

   private:
    const Materials* m_materials;  ///< not owned; outlives the factory
};

}  // namespace SHiP::geometry
