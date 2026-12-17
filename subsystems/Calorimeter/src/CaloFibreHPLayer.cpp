// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Calorimeter/CaloFibreHPLayer.h"

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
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

namespace {

// Throws if makeLayer() cannot build a casing with these dimensions.
void validateLayer(units::LengthMm casingXYIn, units::LengthMm casingZIn, units::LengthMm fiberDiam,
                   units::LengthMm fiberCoreDiam) {
    if (fiberCoreDiam <= 0.0 * units::mm || fiberCoreDiam > fiberDiam) {
        throw std::runtime_error(
            "calo_fibre_hp::makeLayer: invalid core diameter "
            "(must be >0 and <= outer diameter)");
    }
    if (casingZIn < calo::hplMinCasingZ(fiberDiam)) {
        throw std::runtime_error(
            "calo_fibre_hp::makeLayer: casing too thin for three close-packed "
            "fibre sublayers (needs >= fibre diameter * (1 + sqrt(3)))");
    }
    // Bound the ratio itself on both sides before fibresPerSublayer() converts
    // it to int, which is undefined for a ratio outside the int range (a huge
    // or a negative width). The fibre diameter is positive, checked above. The
    // int check catches a ratio just below the stride that the rounding
    // tolerance lifts.
    const double fibresAcross = units::ratio(casingXYIn / fiberDiam);
    if (!(fibresAcross > 0.0)) {
        throw std::runtime_error("calo_fibre_hp::makeLayer: casing width must be positive");
    }
    if (!(fibresAcross < calo::kHplCopyNumberStride) ||
        calo::fibresPerSublayer(1, casingXYIn, fiberDiam) >= calo::kHplCopyNumberStride) {
        throw std::runtime_error(
            "calo_fibre_hp::makeLayer: too many fibres per sublayer for "
            "calo::fibreCopyNumber()");
    }
    if (calo::fibresPerSublayer(0, casingXYIn, fiberDiam) < 1) {
        throw std::runtime_error(
            "calo_fibre_hp::makeLayer: casing too narrow for a fibre in every "
            "sublayer (needs >= 2 * fibre diameter)");
    }
}

}  // namespace

GeoIntrusivePtr<GeoPhysVol> calo_fibre_hp::makeLayer(
    const GeoIntrusivePtr<const GeoMaterial>& aluminiumMat,
    const GeoIntrusivePtr<const GeoMaterial>& fibreMat, units::LengthMm casingXYIn,
    units::LengthMm casingZIn, units::LengthMm fiberDiam, units::LengthMm fiberCoreDiam,
    bool fibresAlongY) {
    const double casingXY = gm(casingXYIn);
    const double casingZ = gm(casingZIn);
    const double rOuter = 0.5 * gm(fiberDiam);
    const double rCore = 0.5 * gm(fiberCoreDiam);

    // Validate everything before creating any volume, so that a rejected
    // call leaves the caller's tree unchanged.
    validateLayer(casingXYIn, casingZIn, fiberDiam, fiberCoreDiam);

    const std::string orient = fibresAlongY ? "V" : "H";

    // ── aluminium casing ──────────────────────────────────────────────────
    const auto casingShape = make_intrusive<GeoBox>(0.5 * casingXY, 0.5 * casingXY, 0.5 * casingZ);
    const auto casingLog = make_intrusive<GeoLogVol>("HPL_CasingLog", casingShape, aluminiumMat);
    const auto casingPhys = make_intrusive<GeoPhysVol>(casingLog);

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

    // All fibres are identical, so one cladding with its core is placed at
    // every position.
    const auto fibre = make_intrusive<GeoPhysVol>(cladLog);
    fibre->add(make_intrusive<GeoNameTag>("HPL_Core"));
    fibre->add(make_intrusive<GeoPhysVol>(coreLog));

    // ── fibre tiling: three hexagonally close-packed sublayers ────────────
    // Positions come from calo::fibreCentre(), shared with the digitiser.
    // The casing is shared by every layer of this orientation, so names and
    // copy numbers identify a fibre within the casing only; the layer and
    // module come from the casing's placement.
    for (int sublayer = 0; sublayer < calo::kHplSublayers; ++sublayer) {
        const int nFib = calo::fibresPerSublayer(sublayer, casingXYIn, fiberDiam);
        for (int i = 0; i < nFib; ++i) {
            const auto centre = calo::fibreCentre(sublayer, i, casingXYIn, fiberDiam);
            const double fibrePosition = gm(centre.across);
            const double xPos = fibresAlongY ? fibrePosition : 0.0;
            const double yPos = fibresAlongY ? 0.0 : fibrePosition;
            casingPhys->add(make_intrusive<GeoNameTag>(
                std::format("HPL_{}_S{}_F{}_Clad", orient, sublayer, i)));
            casingPhys->add(make_intrusive<GeoIdentifierTag>(calo::fibreCopyNumber(sublayer, i)));
            casingPhys->add(make_intrusive<GeoTransform>(
                GeoTrf::Translate3D(xPos, yPos, gm(centre.z)) * rotAxis));
            casingPhys->add(fibre);
        }
    }
    return casingPhys;
}

}  // namespace SHiP::geometry
