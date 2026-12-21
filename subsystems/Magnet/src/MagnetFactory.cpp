// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Magnet/MagnetFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Placement.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>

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
    // Children are numbered in placement order.
    Placer placer{*containerPhys};
    placer.place(createYoke(), "/SHiP/magnet/yoke", GeoTrf::Transform3D::Identity());

    // Create and place the two vertical coil packs
    placer.place(createCoil("/SHiP/magnet/coil_1"), "/SHiP/magnet/coil_1",
                 GeoTrf::Translate3D(gm(s_coilXOffset), 0.0, 0.0));
    placer.place(createCoil("/SHiP/magnet/coil_2"), "/SHiP/magnet/coil_2",
                 GeoTrf::Translate3D(gm(-s_coilXOffset), 0.0, 0.0));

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
