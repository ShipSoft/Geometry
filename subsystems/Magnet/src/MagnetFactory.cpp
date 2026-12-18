// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Magnet/MagnetFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>
#include <GeoModelKernel/GeoTransform.h>

namespace SHiP::geometry {

using units::gm;

MagnetFactory::MagnetFactory(Materials& materials) : m_materials(materials) {}

GeoIntrusivePtr<GeoPhysVol> MagnetFactory::build() {
    const auto air = m_materials.requireMaterial("Air");

    // Create container
    const auto containerBox =
        make_intrusive<GeoBox>(gm(s_containerHalfX), gm(s_containerHalfY), gm(s_containerHalfZ));
    const auto containerLog = make_intrusive<GeoLogVol>("/SHiP/magnet", containerBox, air);
    const auto containerPhys = make_intrusive<GeoPhysVol>(containerLog);

    // Create and place yoke
    const auto yoke = createYoke();
    containerPhys->add(make_intrusive<GeoNameTag>("/SHiP/magnet/yoke"));
    containerPhys->add(make_intrusive<GeoIdentifierTag>(0));
    containerPhys->add(make_intrusive<GeoTransform>(GeoTrf::Transform3D::Identity()));
    containerPhys->add(yoke);

    // Create and place the two vertical coil packs
    const auto coil1 = createCoil("/SHiP/magnet/coil_1");
    containerPhys->add(make_intrusive<GeoNameTag>("/SHiP/magnet/coil_1"));
    containerPhys->add(make_intrusive<GeoIdentifierTag>(1));
    containerPhys->add(
        make_intrusive<GeoTransform>(GeoTrf::Translate3D(gm(s_coilXOffset), 0.0, 0.0)));
    containerPhys->add(coil1);

    const auto coil2 = createCoil("/SHiP/magnet/coil_2");
    containerPhys->add(make_intrusive<GeoNameTag>("/SHiP/magnet/coil_2"));
    containerPhys->add(make_intrusive<GeoIdentifierTag>(2));
    containerPhys->add(
        make_intrusive<GeoTransform>(GeoTrf::Translate3D(gm(-s_coilXOffset), 0.0, 0.0)));
    containerPhys->add(coil2);

    return containerPhys;
}

GeoIntrusivePtr<GeoPhysVol> MagnetFactory::createYoke() {
    const auto iron = m_materials.requireMaterial("Iron");

    // Outer box
    const auto outerBox =
        make_intrusive<GeoBox>(gm(s_yokeOuterHalfX), gm(s_yokeOuterHalfY), gm(s_yokeOuterHalfZ));
    // Inner cutout
    const auto innerBox =
        make_intrusive<GeoBox>(gm(s_yokeInnerHalfX), gm(s_yokeInnerHalfY), gm(s_yokeInnerHalfZ));
    // Subtract to create yoke shape
    const GeoIntrusivePtr<const GeoShape> yokeShape{&outerBox->subtract(*innerBox)};

    const auto yokeLog = make_intrusive<GeoLogVol>("/SHiP/magnet/yoke", yokeShape, iron);
    return make_intrusive<GeoPhysVol>(yokeLog);
}

GeoIntrusivePtr<GeoPhysVol> MagnetFactory::createCoil(const std::string& name) {
    const auto aluminium = m_materials.requireMaterial("Aluminium");

    const auto coilBox = make_intrusive<GeoBox>(gm(s_coilHalfX), gm(s_coilHalfY), gm(s_coilHalfZ));
    const auto coilLog = make_intrusive<GeoLogVol>(name, coilBox, aluminium);
    return make_intrusive<GeoPhysVol>(coilLog);
}

REGISTER_SUBSYSTEM(MagnetFactory)

}  // namespace SHiP::geometry
