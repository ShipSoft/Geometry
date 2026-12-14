// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/StaticChecks.h"
#include "SHiP/geometry/SubsystemDescriptor.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoPhysVol.h>

namespace SHiP::geometry {

class Materials;

/**
 * @brief Factory for the TimingDetector (TimeDet) geometry.
 *
 * Builds an air container populated with 330 scintillator bars arranged in a
 * regular 3-column × 110-row grid (bar positions are fully analytic). The bars
 * share a single GeoLogVol and are placed as GeoPhysVol with hierarchical
 * "/SHiP/timing_detector/bar_<col>_<row>" names; sensitive-detector assignment
 * is performed downstream by name pattern.
 *
 * Container half-sizes (mm): 2750 × 3250 × 230.
 * Bar half-sizes (mm):        700 × 30 × 5.
 * Z stagger (mm):             z = (row%2)·12 + (col%2)·90 → levels 0/12/90/102.
 */
class TimingDetectorFactory {
   public:
    explicit TimingDetectorFactory(Materials& materials);
    ~TimingDetectorFactory() = default;

    /**
     * @brief This subsystem's self-description (name, node, id, placement).
     *
     * Integration layout 2026-2 (EDMS 3287817 v2): 0.46 m slot from 96.14
     * to 96.60 m; placed at the slot centre, z = 96.37 m.
     */
    static constexpr SubsystemDescriptor descriptor() {
        using units::gm;
        using units::m;
        return {.name = "TimingDetector",
                .node = "/SHiP/timing_detector",
                .id = 7,
                .x_mm = 0.0,
                .y_mm = 0.0,
                .z_mm = gm(96.37 * m),
                .isWorld = false};
    }

    /** Build the TimingDetector geometry and return the container volume. */
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build();

    /** Number of bars placed during the last build() call. */
    int barCount() const { return m_barCount; }

    // Container dimensions. The length is the 0.46 m slot of the integration
    // layout 2026-2 (EDMS 3287817 v2); the bar layer sits at the front
    // of the slot, where the CAD model ST1967028_01 has the first bar layer.
    static constexpr auto s_containerHalfX = 2750.0 * units::mm;
    static constexpr auto s_containerHalfY = 3250.0 * units::mm;
    static constexpr auto s_containerHalfZ = 230.0 * units::mm;

    // Bar dimensions
    static constexpr auto s_barHalfX = 700.0 * units::mm;  // 140 cm full length
    static constexpr auto s_barHalfY = 30.0 * units::mm;   //   6 cm full width
    static constexpr auto s_barHalfZ = 5.0 * units::mm;    //   1 cm full thickness

    // Bar grid layout
    static constexpr int s_nColumns = 3;
    static constexpr int s_nRows = 110;
    static constexpr auto s_columnPitchX = 1300.0 * units::mm;      // column spacing in X
    static constexpr auto s_rowY0 = -3220.0 * units::mm;            // first-row Y
    static constexpr auto s_rowStepY = 6440.0 / 109.0 * units::mm;  // row pitch ≈ 59.083 mm
    static constexpr auto s_zStaggerRow = 12.0 * units::mm;         // odd-row Z offset
    static constexpr auto s_zStaggerCol = 90.0 * units::mm;         // odd-column Z offset

    struct BarCentre {
        units::LengthMm x, y, z;
    };

    /// Centre of the bar in column @p ic, row @p ir:
    ///   x = (ic - 1) * pitch          → -1300, 0, +1300 mm
    ///   y = y0 + ir * step            → -3220 … +3220 mm (step 6440/109)
    ///   z = -halfZ + barHalfZ + (ir%2)*12 + (ic%2)*90
    ///                                 → 4 stagger levels: 0, 12, 90, 102 mm behind
    ///                                   the first layer, whose front face is the
    ///                                   slot's front face (bar centres 5, 17, 95,
    ///                                   107 mm behind it)
    static constexpr BarCentre barCentre(int ic, int ir) {
        return {.x = (ic - 1) * s_columnPitchX,
                .y = s_rowY0 + ir * s_rowStepY,
                .z = -s_containerHalfZ + s_barHalfZ + (ir % 2) * s_zStaggerRow +
                     (ic % 2) * s_zStaggerCol};
    }

    static constexpr checks::Box barBox(int ic, int ir) {
        const auto c = barCentre(ic, ir);
        return checks::box(c.x, c.y, c.z, s_barHalfX, s_barHalfY, s_barHalfZ);
    }

   private:
    Materials& m_materials;
    int m_barCount{0};
};

}  // namespace SHiP::geometry
