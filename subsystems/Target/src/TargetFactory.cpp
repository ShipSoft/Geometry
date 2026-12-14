// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Target/TargetFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPcon.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShapeShift.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoTube.h>
#include <GeoModelKernel/GeoTubs.h>

#include <string>

namespace SHiP::geometry {

using units::gm;

TargetFactory::TargetFactory(Materials& materials) : m_materials(materials) {}

GeoIntrusivePtr<GeoPhysVol> TargetFactory::build() {
    // Get materials with null checking
    const auto vacuum = m_materials.requireMaterial("Vacuum");

    // Create target_vacuum_box (main container)
    const auto vacuumBox =
        make_intrusive<GeoBox>(gm(s_vacuumBoxHalfX), gm(s_vacuumBoxHalfY), gm(s_vacuumBoxHalfZ));
    const auto vacuumBoxLog = make_intrusive<GeoLogVol>("/SHiP/target", vacuumBox, vacuum);
    const auto vacuumBoxPhys = make_intrusive<GeoPhysVol>(vacuumBoxLog);

    // Create and place proximity shielding
    const auto proximityShielding = createProximityShielding();
    const auto proxTrf = GeoTrf::Translate3D(0.0, gm(s_proxPosY), 0.0);
    vacuumBoxPhys->add(make_intrusive<GeoNameTag>("/SHiP/target/proximity_shielding"));
    vacuumBoxPhys->add(make_intrusive<GeoIdentifierTag>(0));
    vacuumBoxPhys->add(make_intrusive<GeoTransform>(proxTrf));
    vacuumBoxPhys->add(proximityShielding);

    // Create and place top shielding
    const auto topShielding = createTopShielding();
    const auto topTrf = GeoTrf::Translate3D(0.0, gm(s_topShieldPosY), 0.0);
    vacuumBoxPhys->add(make_intrusive<GeoNameTag>("/SHiP/target/top_shielding"));
    vacuumBoxPhys->add(make_intrusive<GeoIdentifierTag>(1));
    vacuumBoxPhys->add(make_intrusive<GeoTransform>(topTrf));
    vacuumBoxPhys->add(topShielding);

    // Create and place bottom shielding
    const auto bottomShielding = createBottomShielding();
    const auto bottomTrf = GeoTrf::Translate3D(0.0, gm(s_bottomShieldPosY), 0.0);
    vacuumBoxPhys->add(make_intrusive<GeoNameTag>("/SHiP/target/bottom_shielding"));
    vacuumBoxPhys->add(make_intrusive<GeoIdentifierTag>(2));
    vacuumBoxPhys->add(make_intrusive<GeoTransform>(bottomTrf));
    vacuumBoxPhys->add(bottomShielding);

    // Create and place shielding pedestal
    const auto shieldingPedestal = createShieldingPedestal();
    const auto pedestalTrf = GeoTrf::Translate3D(0.0, gm(s_pedestalPosY), gm(s_pedestalPosZ));
    vacuumBoxPhys->add(make_intrusive<GeoNameTag>("/SHiP/target/shielding_pedestal"));
    vacuumBoxPhys->add(make_intrusive<GeoIdentifierTag>(3));
    vacuumBoxPhys->add(make_intrusive<GeoTransform>(pedestalTrf));
    vacuumBoxPhys->add(shieldingPedestal);

    // Create and place HeVolume (contains disks, steel core, jacket, flanges
    // and rear endcap). The tube is centred on the target-frame He centre,
    // and the target frame sits at (s_targetAreaPosY, s_targetAreaPosZ) in
    // the vacuum box.
    const auto heVolume = createHeVolume();
    const auto heVolumeTrf =
        GeoTrf::Translate3D(0.0, gm(s_targetAreaPosY), gm(s_targetAreaPosZ + s_heCentreZ));
    vacuumBoxPhys->add(make_intrusive<GeoNameTag>("/SHiP/target/he_volume"));
    vacuumBoxPhys->add(make_intrusive<GeoIdentifierTag>(4));
    vacuumBoxPhys->add(make_intrusive<GeoTransform>(heVolumeTrf));
    vacuumBoxPhys->add(heVolume);

    // Upstream cover plate remainder outside the He container: rectangular
    // plate, asymmetric about the beam axis, with a central hole covering
    // the He container radius; the stepped bore is modelled by the rings
    // inside HeVolume
    const auto steel316L = m_materials.requireMaterial("Steel316L");
    const auto coverBox =
        make_intrusive<GeoBox>(gm(s_coverPlateHalfX), gm(s_coverPlateHalfY), gm(s_coverPlateHalfZ));
    const auto coverHole =
        make_intrusive<GeoTube>(0.0, gm(s_heRadius), gm(s_coverPlateHalfZ + 1.0 * mm));
    const auto coverHoleTrf = GeoTrf::Translate3D(0.0, gm(-s_coverPlateOffsetY), 0.0);
    const GeoIntrusivePtr<const GeoShape> coverShape{
        &coverBox->subtract((*coverHole) << coverHoleTrf)};
    const auto coverLog =
        make_intrusive<GeoLogVol>("/SHiP/target/cover_plate", coverShape, steel316L);
    const auto coverCentreZ = 0.5 * (s_heZMin + s_coverZMax);
    const auto coverTrf = GeoTrf::Translate3D(0.0, gm(s_targetAreaPosY + s_coverPlateOffsetY),
                                              gm(s_targetAreaPosZ + coverCentreZ));
    vacuumBoxPhys->add(make_intrusive<GeoNameTag>("/SHiP/target/cover_plate"));
    vacuumBoxPhys->add(make_intrusive<GeoIdentifierTag>(5));
    vacuumBoxPhys->add(make_intrusive<GeoTransform>(coverTrf));
    vacuumBoxPhys->add(make_intrusive<GeoPhysVol>(coverLog));

    return vacuumBoxPhys;
}

GeoIntrusivePtr<GeoPhysVol> TargetFactory::createProximityShielding() {
    const auto copper = m_materials.requireMaterial("Copper");

    // Envelope box
    const auto envelope =
        make_intrusive<GeoBox>(gm(s_proxEnvHalfX), gm(s_proxEnvHalfY), gm(s_proxEnvHalfZ));
    // Inner cutout box
    const auto inner =
        make_intrusive<GeoBox>(gm(s_proxInnerHalfX), gm(s_proxInnerHalfY), gm(s_proxInnerHalfZ));
    // Beam hole
    const auto hole = make_intrusive<GeoTube>(0.0, gm(s_proxHoleRadius), gm(s_proxHoleHalfZ));

    // First subtraction: envelope - inner
    const auto innerTrf = GeoTrf::Translate3D(0.0, 0.0, gm(s_proxInnerOffsetZ));
    const GeoIntrusivePtr<const GeoShape> shape1{&envelope->subtract((*inner) << innerTrf)};

    // Second subtraction: shape1 - hole
    const auto holeTrf = GeoTrf::Translate3D(0.0, gm(s_proxHoleOffsetY), gm(s_proxHoleOffsetZ));
    const GeoIntrusivePtr<const GeoShape> proxShape{&shape1->subtract((*hole) << holeTrf)};

    const auto proxLog =
        make_intrusive<GeoLogVol>("/SHiP/target/proximity_shielding", proxShape, copper);
    return make_intrusive<GeoPhysVol>(proxLog);
}

GeoIntrusivePtr<GeoPhysVol> TargetFactory::createTopShielding() {
    const auto copper = m_materials.requireMaterial("Copper");

    const auto topBox =
        make_intrusive<GeoBox>(gm(s_topShieldHalfX), gm(s_topShieldHalfY), gm(s_topShieldHalfZ));
    const auto topLog = make_intrusive<GeoLogVol>("/SHiP/target/top_shielding", topBox, copper);
    return make_intrusive<GeoPhysVol>(topLog);
}

GeoIntrusivePtr<GeoPhysVol> TargetFactory::createBottomShielding() {
    const auto copper = m_materials.requireMaterial("Copper");

    const auto bottomBox = make_intrusive<GeoBox>(gm(s_bottomShieldHalfX), gm(s_bottomShieldHalfY),
                                                  gm(s_bottomShieldHalfZ));
    const auto bottomLog =
        make_intrusive<GeoLogVol>("/SHiP/target/bottom_shielding", bottomBox, copper);
    return make_intrusive<GeoPhysVol>(bottomLog);
}

GeoIntrusivePtr<GeoPhysVol> TargetFactory::createShieldingPedestal() {
    const auto iron = m_materials.requireMaterial("Iron");

    const auto pedestalBox =
        make_intrusive<GeoBox>(gm(s_pedestalHalfX), gm(s_pedestalHalfY), gm(s_pedestalHalfZ));
    const auto pedestalLog =
        make_intrusive<GeoLogVol>("/SHiP/target/shielding_pedestal", pedestalBox, iron);
    return make_intrusive<GeoPhysVol>(pedestalLog);
}

GeoIntrusivePtr<const GeoShape> TargetFactory::createSteelCoreShape() {
    // The core is a polycone in the target frame (z = 0 at disk-1 front
    // face): bore r 125 -> 157 at the rear block, outer r 195 (front step,
    // inside the flange) -> 207 -> 190 (rear step, inside the rear flange).
    const auto corePcon = make_intrusive<GeoPcon>(gm(0.0 * deg), gm(360.0 * deg));
    corePcon->addPlane(gm(s_coreZMin), gm(s_coreBoreR1), gm(s_coreFrontOuterR));
    corePcon->addPlane(gm(s_coreFrontZMax), gm(s_coreBoreR1), gm(s_coreFrontOuterR));
    corePcon->addPlane(gm(s_coreFrontZMax), gm(s_coreBoreR1), gm(s_coreOuterR));
    corePcon->addPlane(gm(s_coreBoreStepZ), gm(s_coreBoreR1), gm(s_coreOuterR));
    corePcon->addPlane(gm(s_coreBoreStepZ), gm(s_coreBoreR2), gm(s_coreOuterR));
    corePcon->addPlane(gm(s_coreRearZMin), gm(s_coreBoreR2), gm(s_coreOuterR));
    corePcon->addPlane(gm(s_coreRearZMin), gm(s_coreBoreR2), gm(s_coreRearOuterR));
    corePcon->addPlane(gm(s_coreZMax), gm(s_coreBoreR2), gm(s_coreRearOuterR));

    // Subtract the He cooling grooves (tube segments centred on the vertical
    // axis; the removed volume fills with the parent helium)
    GeoIntrusivePtr<const GeoShape> coreShape{corePcon};
    const auto subtractGroove = [&coreShape](double rmin, double rmax, double z0, double z1,
                                             double phiStart, double phiWidth) {
        const auto tubs = make_intrusive<GeoTubs>(rmin, rmax, 0.5 * (z1 - z0), phiStart, phiWidth);
        coreShape = GeoIntrusivePtr<const GeoShape>{
            &coreShape->subtract((*tubs) << GeoTrf::Translate3D(0.0, 0.0, 0.5 * (z0 + z1)))};
    };
    for (const auto& seg : s_groovesTop) {
        subtractGroove(gm(s_grooveRmin), gm(s_grooveRmax), gm(seg[0]), gm(seg[1]),
                       gm(90.0 * deg) - (0.5 * gm(s_groovePhiWidth)), gm(s_groovePhiWidth));
    }
    for (const auto& seg : s_groovesBottom) {
        subtractGroove(gm(s_grooveRmin), gm(s_grooveRmax), gm(seg[0]), gm(seg[1]),
                       gm(270.0 * deg) - (0.5 * gm(s_groovePhiWidth)), gm(s_groovePhiWidth));
    }
    subtractGroove(gm(s_rearGrooveRmin), gm(s_rearGrooveRmax), gm(s_rearGrooveZMin),
                   gm(s_rearGrooveZMax), gm(90.0 * deg) - (0.5 * gm(s_rearGroovePhiWidth)),
                   gm(s_rearGroovePhiWidth));

    return coreShape;
}

// A flat sequence of placements in the He volume; splitting it would scatter the layout.
// NOLINTNEXTLINE(readability-function-size)
GeoIntrusivePtr<GeoPhysVol> TargetFactory::createHeVolume() {
    const auto pressurisedHe90 = m_materials.requireMaterial("PressurisedHe90");
    const auto tungsten = m_materials.requireMaterial("Tungsten");
    const auto steel316L = m_materials.requireMaterial("Steel316L");

    // Create HeVolume container
    const auto heVolumeTube =
        make_intrusive<GeoTube>(0.0, gm(s_heRadius), 0.5 * gm(s_heZMax - s_heZMin));
    const auto heVolumeLog =
        make_intrusive<GeoLogVol>("/SHiP/target/he_volume", heVolumeTube, pressurisedHe90);
    const auto heVolumePhys = make_intrusive<GeoPhysVol>(heVolumeLog);

    // The HeVolume tube is centred on the target-frame He centre; this
    // translation converts a target-frame z centre into the local frame
    const auto spanTrf = [](double z0, double z1) {
        return GeoTrf::Translate3D(0.0, 0.0, (0.5 * (z0 + z1)) - gm(s_heCentreZ));
    };
    int nextId = 0;
    const auto place = [&](const GeoIntrusivePtr<GeoPhysVol>& child, const std::string& name,
                           const GeoTrf::Transform3D& trf) {
        heVolumePhys->add(make_intrusive<GeoNameTag>(name));
        heVolumePhys->add(make_intrusive<GeoIdentifierTag>(nextId++));
        heVolumePhys->add(make_intrusive<GeoTransform>(trf));
        heVolumePhys->add(child);
    };

    // Tungsten disks (no cladding); the last disk (rear block) is larger
    for (int i = 0; i < s_numDisks; ++i) {
        const double z0 = gm(s_diskZ.at(i)[0]);
        const double z1 = gm(s_diskZ.at(i)[1]);
        const double radius = (i == s_numDisks - 1) ? gm(s_lastDiskRadius) : gm(s_diskRadius);
        const auto diskTube = make_intrusive<GeoTube>(0.0, radius, 0.5 * (z1 - z0));
        const std::string diskName = "/SHiP/target/core_" + std::to_string(i + 1);
        const auto diskLog = make_intrusive<GeoLogVol>(diskName, diskTube, tungsten);
        place(make_intrusive<GeoPhysVol>(diskLog), diskName, spanTrf(z0, z1));
    }

    // Steel core with the He grooves subtracted; the shape is defined in the
    // target frame, so shift it by the He centre only
    const auto coreLog =
        make_intrusive<GeoLogVol>("/SHiP/target/core_steel", createSteelCoreShape(), steel316L);
    place(make_intrusive<GeoPhysVol>(coreLog), "/SHiP/target/core_steel",
          GeoTrf::Translate3D(0.0, 0.0, -gm(s_heCentreZ)));

    // Jacket tube and flanges
    const auto jacketTube = make_intrusive<GeoTube>(gm(s_jacketRmin), gm(s_jacketRmax),
                                                    0.5 * gm(s_jacketZMax - s_jacketZMin));
    const auto jacketLog = make_intrusive<GeoLogVol>("/SHiP/target/jacket", jacketTube, steel316L);
    place(make_intrusive<GeoPhysVol>(jacketLog), "/SHiP/target/jacket",
          spanTrf(gm(s_jacketZMin), gm(s_jacketZMax)));

    const auto flangeFrontTube = make_intrusive<GeoTube>(
        gm(s_flangeFrontRmin), gm(s_jacketRmax), 0.5 * gm(s_jacketZMin - s_flangeFrontZMin));
    const auto flangeFrontLog =
        make_intrusive<GeoLogVol>("/SHiP/target/flange_front", flangeFrontTube, steel316L);
    place(make_intrusive<GeoPhysVol>(flangeFrontLog), "/SHiP/target/flange_front",
          spanTrf(gm(s_flangeFrontZMin), gm(s_jacketZMin)));

    // Beam window and its nose ring closing the vessel upstream
    const auto windowTube =
        make_intrusive<GeoTube>(0.0, gm(s_windowRmax), 0.5 * gm(s_windowZMax - s_windowZMin));
    const auto windowLog =
        make_intrusive<GeoLogVol>("/SHiP/target/front_window", windowTube, steel316L);
    place(make_intrusive<GeoPhysVol>(windowLog), "/SHiP/target/front_window",
          spanTrf(gm(s_windowZMin), gm(s_windowZMax)));

    const auto noseTube = make_intrusive<GeoTube>(gm(s_windowRmax), gm(s_flangeFrontRmin),
                                                  0.5 * gm(s_flangeFrontZMin - s_noseZMin));
    const auto noseLog = make_intrusive<GeoLogVol>("/SHiP/target/front_nose", noseTube, steel316L);
    place(make_intrusive<GeoPhysVol>(noseLog), "/SHiP/target/front_nose",
          spanTrf(gm(s_noseZMin), gm(s_flangeFrontZMin)));

    // Cover plate bore rings (the part of the plate within the He container)
    const auto coverRing1Tube = make_intrusive<GeoTube>(gm(s_coverRing1Rmin), gm(s_heRadius),
                                                        0.5 * gm(s_flangeFrontZMin - s_heZMin));
    const auto coverRing1Log =
        make_intrusive<GeoLogVol>("/SHiP/target/cover_ring1", coverRing1Tube, steel316L);
    place(make_intrusive<GeoPhysVol>(coverRing1Log), "/SHiP/target/cover_ring1",
          spanTrf(gm(s_heZMin), gm(s_flangeFrontZMin)));

    const auto coverRing2Tube = make_intrusive<GeoTube>(gm(s_coverRing2Rmin), gm(s_heRadius),
                                                        0.5 * gm(s_coverZMax - s_flangeFrontZMin));
    const auto coverRing2Log =
        make_intrusive<GeoLogVol>("/SHiP/target/cover_ring2", coverRing2Tube, steel316L);
    place(make_intrusive<GeoPhysVol>(coverRing2Log), "/SHiP/target/cover_ring2",
          spanTrf(gm(s_flangeFrontZMin), gm(s_coverZMax)));

    const auto flangeRearTube = make_intrusive<GeoTube>(gm(s_jacketRmax), gm(s_flangeRearRmax),
                                                        0.5 * gm(s_flangeRearZMax - s_jacketZMax));
    const auto flangeRearLog =
        make_intrusive<GeoLogVol>("/SHiP/target/flange_back", flangeRearTube, steel316L);
    place(make_intrusive<GeoPhysVol>(flangeRearLog), "/SHiP/target/flange_back",
          spanTrf(gm(s_jacketZMax), gm(s_flangeRearZMax)));

    // Rear endcap as a single polycone in the target frame
    const auto endcapPcon = make_intrusive<GeoPcon>(gm(0.0 * deg), gm(360.0 * deg));
    for (const auto& plane : s_endcapPlanes) {
        endcapPcon->addPlane(gm(plane[0]), gm(plane[1]), gm(plane[2]));
    }
    const auto endcapLog = make_intrusive<GeoLogVol>("/SHiP/target/endcap", endcapPcon, steel316L);
    place(make_intrusive<GeoPhysVol>(endcapLog), "/SHiP/target/endcap",
          GeoTrf::Translate3D(0.0, 0.0, -gm(s_heCentreZ)));

    return heVolumePhys;
}

REGISTER_SUBSYSTEM(TargetFactory)

}  // namespace SHiP::geometry
