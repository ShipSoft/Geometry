// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Calorimeter/CaloBarLayer.h"

#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoTransform.h>

#include <format>
#include <string>

namespace SHiP::geometry {

using units::gm;

void calo_bar::placeLayer(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoLogVol>& barLog,
                          units::LengthMm pitch, int nBars, units::LengthMm zCenter,
                          std::string_view tagPrefix, int layerIndex, BarAxis axis,
                          const std::string& nameSuffix) {
    const double step = gm(pitch);
    const double firstBarCenter = -0.5 * (nBars - 1) * step;

    for (int i = 0; i < nBars; ++i) {
        const double barCenter = firstBarCenter + (i * step);

        double x = 0.0;
        double y = 0.0;
        if (axis == BarAxis::AlongX) {
            x = barCenter;
        } else {
            y = barCenter;
        }

        const auto name = std::format("{}_L{}_B{}{}", tagPrefix, layerIndex, i, nameSuffix);

        const auto barPhys = make_intrusive<GeoPhysVol>(barLog);
        mother.add(make_intrusive<GeoNameTag>(name));
        mother.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(x, y, gm(zCenter))));
        mother.add(barPhys);
    }
}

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

        envPhys->add(make_intrusive<GeoNameTag>(std::format("{}_B{}", barTag, i)));
        envPhys->add(make_intrusive<GeoIdentifierTag>(i));
        envPhys->add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(x, y, 0.0)));
        envPhys->add(make_intrusive<GeoPhysVol>(barLog));
    }
    return envPhys;
}

}  // namespace SHiP::geometry
