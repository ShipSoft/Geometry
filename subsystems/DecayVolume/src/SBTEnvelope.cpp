// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/DecayVolume/SBTEnvelope.h"

#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoTrap.h>

#include <span>
#include <string>

namespace SHiP::geometry::sbt {

using units::gm;

void buildHelium(GeoPhysVol& container, const GeoIntrusivePtr<const GeoMaterial>& helium,
                 std::span<const HeliumPiece> pieces) {
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const HeliumPiece& p = pieces[i];
        const double dz = 0.5 * gm(p.z_hi - p.z_lo);
        const double zMid = 0.5 * gm(p.z_lo + p.z_hi);
        const double dx1 = gm(p.dx_lo);
        const double dy1 = gm(p.dy_lo);
        const double dx2 = gm(p.dx_hi);
        const double dy2 = gm(p.dy_hi);

        const std::string name = "/SHiP/decay_volume/helium_" + std::to_string(i);
        const auto shape =
            make_intrusive<GeoTrap>(dz, 0.0, 0.0, dy1, dx1, dx1, 0.0, dy2, dx2, dx2, 0.0);
        const auto log = make_intrusive<GeoLogVol>(name, shape, helium);
        const auto phys = make_intrusive<GeoPhysVol>(log);
        container.add(make_intrusive<GeoNameTag>(name));
        container.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, 0.0, zMid)));
        container.add(phys);
    }
}

}  // namespace SHiP::geometry::sbt
