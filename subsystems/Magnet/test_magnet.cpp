// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Magnet/MagnetFactory.h"
#include "SHiP/geometry/Materials.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <string>

using SHiP::geometry::Materials;

TEST_CASE("MagnetBuilds", "[magnet]") {
    Materials materials;
    SHiP::geometry::MagnetFactory factory(materials);
    GeoPhysVol* magnet = factory.build();
    REQUIRE(magnet != nullptr);
    const auto* box = dynamic_cast<const GeoBox*>(magnet->getLogVol()->getShape());
    REQUIRE(box != nullptr);
    CHECK(box->getXHalfLength() == 4000.0);
    CHECK(box->getYHalfLength() == 4250.0);
    CHECK(box->getZHalfLength() == 2500.0);
}

TEST_CASE("MagnetHasYokeAndTwoCoilsInTheAperture", "[magnet]") {
    Materials materials;
    SHiP::geometry::MagnetFactory factory(materials);
    GeoPhysVol* magnet = factory.build();
    REQUIRE(magnet != nullptr);
    REQUIRE(magnet->getNChildVols() == 3);

    // The yoke: an iron box with the aperture cut out, centred.
    CHECK(magnet->getNameOfChildVol(0) == "/SHiP/magnet/yoke");
    const auto* yokeLog = magnet->getChildVol(0)->getLogVol();
    CHECK(yokeLog->getMaterial()->getName() == "Iron");
    CHECK(magnet->getXToChildVol(0).translation().norm() == 0.0);
    const auto* yokeShape = dynamic_cast<const GeoShapeSubtraction*>(yokeLog->getShape());
    REQUIRE(yokeShape != nullptr);
    const auto* outer = dynamic_cast<const GeoBox*>(yokeShape->getOpA());
    const auto* aperture = dynamic_cast<const GeoBox*>(yokeShape->getOpB());
    REQUIRE(outer != nullptr);
    REQUIRE(aperture != nullptr);
    CHECK(outer->getXHalfLength() == 4000.0);
    CHECK(outer->getYHalfLength() == 4250.0);
    CHECK(outer->getZHalfLength() == 1755.5);
    CHECK(aperture->getXHalfLength() == 2300.0);
    CHECK(aperture->getYHalfLength() == 3500.0);

    // The coil packs: coil_1 at +x, coil_2 at -x, both on the beam axis in y
    // and z, each wholly inside the aperture in x and y.
    for (unsigned i = 1; i <= 2; ++i) {
        INFO("child " << i);
        CHECK(magnet->getNameOfChildVol(i) == "/SHiP/magnet/coil_" + std::to_string(i));
        const auto* coilLog = magnet->getChildVol(i)->getLogVol();
        CHECK(coilLog->getMaterial()->getName() == "Aluminium");
        const auto* coil = dynamic_cast<const GeoBox*>(coilLog->getShape());
        REQUIRE(coil != nullptr);
        CHECK(coil->getXHalfLength() == 65.0);
        CHECK(coil->getYHalfLength() == 3375.0);
        CHECK(coil->getZHalfLength() == 2343.5);
        const GeoTrf::Vector3D at = magnet->getXToChildVol(i).translation();
        CHECK(at.x() == (i == 1 ? 2221.0 : -2221.0));
        CHECK(at.y() == 0.0);
        CHECK(at.z() == 0.0);
        CHECK(std::abs(at.x()) + coil->getXHalfLength() < aperture->getXHalfLength());
        CHECK(coil->getYHalfLength() < aperture->getYHalfLength());
    }
}
