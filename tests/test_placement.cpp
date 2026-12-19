// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Placement.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoElement.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoMaterial.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/Units.h>

#include <catch2/catch_test_macros.hpp>
#include <optional>
#include <string>

using SHiP::geometry::makeVolume;
using SHiP::geometry::Placer;

namespace {

GeoIntrusivePtr<const GeoMaterial> testMaterial() {
    namespace gu = GeoModelKernelUnits;
    const auto iron = make_intrusive<GeoElement>("Iron", "Fe", 26, 55.845 * gu::g / gu::mole);
    auto material = make_intrusive<GeoMaterial>("TestIron", 7.874 * gu::g / gu::cm3);
    material->add(iron, 1.0);
    material->lock();
    return material;
}

GeoIntrusivePtr<GeoPhysVol> box(const std::string& name) {
    return makeVolume(name, make_intrusive<GeoBox>(1.0, 1.0, 1.0), testMaterial());
}

}  // namespace

TEST_CASE("makeVolume names the logical volume", "[placement]") {
    const auto volume = box("/test/box");
    REQUIRE(volume->getLogVol() != nullptr);
    CHECK(volume->getLogVol()->getName() == "/test/box");
    CHECK(volume->getLogVol()->getMaterial()->getName() == "TestIron");
}

TEST_CASE("Placer numbers children consecutively from zero", "[placement]") {
    const auto mother = box("/test/mother");
    Placer placer{*mother};
    placer.place(box("/test/a"), "/placed/a", GeoTrf::Translate3D(0.0, 0.0, 1.0));
    placer.place(box("/test/b"), "/placed/b", GeoTrf::Translate3D(0.0, 0.0, 2.0));
    placer.place(box("/test/c"), "/placed/c", GeoTrf::Translate3D(0.0, 0.0, 3.0));

    REQUIRE(mother->getNChildVols() == 3);
    for (unsigned int i = 0; i < 3; ++i) {
        CHECK(mother->getIdOfChildVol(i) == std::optional<int>{static_cast<int>(i)});
    }
    CHECK(mother->getNameOfChildVol(0) == "/placed/a");
    CHECK(mother->getNameOfChildVol(2) == "/placed/c");
    CHECK(mother->getXToChildVol(1).translation().z() == 2.0);
}

TEST_CASE("Placer starts at the given identifier", "[placement]") {
    const auto mother = box("/test/mother");
    Placer placer{*mother, 10};
    placer.place(box("/test/a"), "/placed/a", GeoTrf::Transform3D::Identity());
    placer.place(box("/test/b"), "/placed/b", GeoTrf::Transform3D::Identity());

    CHECK(mother->getIdOfChildVol(0) == std::optional<int>{10});
    CHECK(mother->getIdOfChildVol(1) == std::optional<int>{11});
}

TEST_CASE("Placer takes the name from the logical volume", "[placement]") {
    const auto mother = box("/test/mother");
    Placer placer{*mother};
    placer.place(box("/test/named_by_logvol"), GeoTrf::Transform3D::Identity());

    REQUIRE(mother->getNChildVols() == 1);
    CHECK(mother->getNameOfChildVol(0) == "/test/named_by_logvol");
    CHECK(mother->getIdOfChildVol(0) == std::optional<int>{0});
}
