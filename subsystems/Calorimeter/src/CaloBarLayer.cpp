// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Calorimeter/CaloBarLayer.h"

#include "SHiP/geometry/Placement.h"

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>

#include <format>
#include <string>

namespace SHiP::geometry {

using units::gm;

GeoIntrusivePtr<GeoPhysVol> calo_bar::makeLayer(const GeoIntrusivePtr<const GeoLogVol>& envLog,
                                                const GeoIntrusivePtr<const GeoLogVol>& barLog,
                                                units::LengthMm pitch, int nBars, BarAxis axis,
                                                std::string_view barTag) {
    const auto envPhys = make_intrusive<GeoPhysVol>(envLog);
    const double step = gm(pitch);
    const double firstBarCenter = -0.5 * (nBars - 1) * step;

    for (int i = 0; i < nBars; ++i) {
        const double barCenter = firstBarCenter + (i * step);
        const double x = axis == BarAxis::AlongX ? barCenter : 0.0;
        const double y = axis == BarAxis::AlongX ? 0.0 : barCenter;

        placeChild(*envPhys, make_intrusive<GeoPhysVol>(barLog), std::format("{}_B{}", barTag, i),
                   i, GeoTrf::Translate3D(x, y, 0.0));
    }
    return envPhys;
}

}  // namespace SHiP::geometry
