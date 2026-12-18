// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Cavern/CavernFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoMaterial.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoShapeShift.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>
#include <GeoModelKernel/GeoTransform.h>

namespace SHiP::geometry {

using units::gm;

CavernFactory::CavernFactory(Materials& materials) : m_materials(materials) {}

GeoIntrusivePtr<GeoPhysVol> CavernFactory::build() {
    // Get materials from central manager with null checking
    const auto air = m_materials.requireMaterial("Air");
    const auto concrete = m_materials.requireMaterial("Concrete");

    // Create world volume (cave)
    const auto worldBox =
        make_intrusive<GeoBox>(gm(s_worldHalfX), gm(s_worldHalfY), gm(s_worldHalfZ));
    const auto worldLog = make_intrusive<GeoLogVol>("cave", worldBox, air);
    const auto world = make_intrusive<GeoPhysVol>(worldLog);

    // Create rock block
    const auto rockBox = make_intrusive<GeoBox>(gm(s_rockHalfX), gm(s_rockHalfY), gm(s_rockHalfZ));

    // Create cavities to subtract
    const auto muonCavern =
        make_intrusive<GeoBox>(gm(s_muonCavernHalfX), gm(s_muonCavernHalfY), gm(s_muonCavernHalfZ));
    const auto expCavern =
        make_intrusive<GeoBox>(gm(s_expCavernHalfX), gm(s_expCavernHalfY), gm(s_expCavernHalfZ));
    const auto stairStep =
        make_intrusive<GeoBox>(gm(s_stairHalfX), gm(s_stairHalfY), gm(s_stairHalfZ));
    const auto yokePit =
        make_intrusive<GeoBox>(gm(s_yokePitHalfX), gm(s_yokePitHalfY), gm(s_yokePitHalfZ));

    // Build the cavern shape by successive subtractions
    // First subtract muon shield cavern
    const auto muonCavernTrf =
        GeoTrf::Translate3D(gm(s_muonCavernPosX), gm(s_muonCavernPosY), gm(s_muonCavernPosZ));
    const GeoIntrusivePtr<const GeoShape> shape1{
        &rockBox->subtract((*muonCavern) << muonCavernTrf)};

    // Subtract experiment cavern
    const auto expCavernTrf =
        GeoTrf::Translate3D(gm(s_expCavernPosX), gm(s_expCavernPosY), gm(s_expCavernPosZ));
    const GeoIntrusivePtr<const GeoShape> shape2{&shape1->subtract((*expCavern) << expCavernTrf)};

    // Subtract stair step
    const auto stairTrf = GeoTrf::Translate3D(gm(s_stairPosX), gm(s_stairPosY), gm(s_stairPosZ));
    const GeoIntrusivePtr<const GeoShape> shape3{&shape2->subtract((*stairStep) << stairTrf)};

    // Subtract yoke pit
    const auto yokePitTrf =
        GeoTrf::Translate3D(gm(s_yokePitPosX), gm(s_yokePitPosY), gm(s_yokePitPosZ));
    const GeoIntrusivePtr<const GeoShape> cavernShape{&shape3->subtract((*yokePit) << yokePitTrf)};

    // Create cavern logical and physical volumes
    const auto cavernLog = make_intrusive<GeoLogVol>("/SHiP/cavern", cavernShape, concrete);
    const auto cavern = make_intrusive<GeoPhysVol>(cavernLog);

    // Place cavern in world with name tag
    const auto cavernTrf = GeoTrf::Translate3D(0.0, 0.0, gm(s_cavernPosZ));
    world->add(make_intrusive<GeoNameTag>("/SHiP/cavern"));
    world->add(make_intrusive<GeoIdentifierTag>(0));
    world->add(make_intrusive<GeoTransform>(cavernTrf));
    world->add(cavern);

    return world;
}

REGISTER_SUBSYSTEM(CavernFactory)

}  // namespace SHiP::geometry
