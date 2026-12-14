// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Calorimeter/CaloFibreHPLayer.h"

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoTube.h>

#include <format>
#include <stdexcept>
#include <string>

namespace SHiP::geometry {

using units::gm;

void calo_fibre_hp::buildLayer(GeoVPhysVol& mother,
                               const GeoIntrusivePtr<const GeoMaterial>& aluminiumMat,
                               const GeoIntrusivePtr<const GeoMaterial>& fibreMat,
                               const std::string& layerTag, units::LengthMm zCenter, int layerIndex,
                               units::LengthMm casingXYIn, units::LengthMm casingZIn,
                               units::LengthMm fiberDiam, units::LengthMm fiberCoreDiam,
                               bool fibresAlongY, const std::string& nameSuffix) {
    const double casingXY = gm(casingXYIn);
    const double casingZ = gm(casingZIn);
    const double rOuter = 0.5 * gm(fiberDiam);
    const double rCore = 0.5 * gm(fiberCoreDiam);

    // Validate everything before touching mother, so that a rejected call
    // leaves the caller's tree unchanged.
    if (rCore <= 0.0 || rCore > rOuter) {
        throw std::runtime_error(
            "calo_fibre_hp::buildLayer: invalid core diameter "
            "(must be >0 and <= outer diameter)");
    }
    if (casingZIn < calo::hplMinCasingZ(fiberDiam)) {
        throw std::runtime_error(
            "calo_fibre_hp::buildLayer: casing too thin for three close-packed "
            "fibre sublayers (needs >= fibre diameter * (1 + sqrt(3)))");
    }
    if (calo::fibresPerSublayer(0, casingXYIn, fiberDiam) < 1) {
        throw std::runtime_error(
            "calo_fibre_hp::buildLayer: casing too narrow for a fibre in every "
            "sublayer (needs >= 2 * fibre diameter)");
    }

    // ── aluminium casing ──────────────────────────────────────────────────
    const auto casingShape = make_intrusive<GeoBox>(0.5 * casingXY, 0.5 * casingXY, 0.5 * casingZ);
    const auto casingLog = make_intrusive<GeoLogVol>("HPL_CasingLog", casingShape, aluminiumMat);
    const auto casingPhys = make_intrusive<GeoPhysVol>(casingLog);

    mother.add(make_intrusive<GeoNameTag>(layerTag + "_HPL_Casing" + nameSuffix));
    mother.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, 0.0, gm(zCenter))));
    mother.add(casingPhys);

    // ── fibre geometry ────────────────────────────────────────────────────
    // GeoTube axis is Z; rotate so fibres run along Y or X
    const double halfLen = 0.5 * casingXY;
    // NOLINTBEGIN(cppcoreguidelines-slicing): the GeoTrf subclasses add no data, only a vtable
    const GeoTrf::Transform3D rotAxis =
        fibresAlongY ? GeoTrf::Transform3D(GeoTrf::RotateX3D(gm(90.0 * units::deg)))    // Z → Y
                     : GeoTrf::Transform3D(GeoTrf::RotateY3D(gm(-90.0 * units::deg)));  // Z → X
    // NOLINTEND(cppcoreguidelines-slicing)

    const auto cladShape = make_intrusive<GeoTube>(0.0, rOuter, halfLen);
    const auto coreShape = make_intrusive<GeoTube>(0.0, rCore, halfLen);
    const auto cladLog = make_intrusive<GeoLogVol>("HPL_CladLog", cladShape, fibreMat);
    const auto coreLog = make_intrusive<GeoLogVol>("HPL_FiberCoreLog", coreShape, fibreMat);

    // ── fibre tiling: three hexagonally close-packed sublayers ────────────
    // Positions come from calo::fibreCentre(), shared with the digitiser.
    const std::string orient = fibresAlongY ? "V_L" : "H_L";

    for (int sublayer = 0; sublayer < calo::kHplSublayers; ++sublayer) {
        const int nFib = calo::fibresPerSublayer(sublayer, casingXYIn, fiberDiam);
        for (int i = 0; i < nFib; ++i) {
            const auto centre = calo::fibreCentre(sublayer, i, casingXYIn, fiberDiam);
            const double fibrePosition = gm(centre.across);
            const double sublayerZ = gm(centre.z);

            const auto baseName = std::format("{}_HPL_{}{}_S{}_F{}{}", layerTag, orient, layerIndex,
                                              sublayer, i, nameSuffix);

            // cladding physical volume; core is a child of it
            const auto cladPhys = make_intrusive<GeoPhysVol>(cladLog);
            cladPhys->add(make_intrusive<GeoNameTag>(std::format("{}_Core", baseName)));
            cladPhys->add(make_intrusive<GeoPhysVol>(coreLog));

            const double xPos = fibresAlongY ? fibrePosition : 0.0;
            const double yPos = fibresAlongY ? 0.0 : fibrePosition;

            casingPhys->add(make_intrusive<GeoNameTag>(std::format("{}_Clad", baseName)));
            casingPhys->add(
                make_intrusive<GeoTransform>(GeoTrf::Translate3D(xPos, yPos, sublayerZ) * rotAxis));
            casingPhys->add(cladPhys);
        }
    }
}

}  // namespace SHiP::geometry
