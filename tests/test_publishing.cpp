// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Publishing.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>

#include <catch2/catch_test_macros.hpp>

using SHiP::geometry::Materials;
using SHiP::geometry::publish;
using SHiP::geometry::Publishers;
using SHiP::geometry::PublishingScope;

namespace {

GeoIntrusivePtr<GeoFullPhysVol> makeVolume(const Materials& materials, const std::string& name) {
    const auto* box = new GeoBox(1.0, 1.0, 1.0);
    const auto* log = new GeoLogVol(name, box, materials.requireMaterial("Air"));
    return make_intrusive<GeoFullPhysVol>(log);
}

}  // namespace

// The duplicate-key guarantee documented on publish() comes from GeoPublisher,
// which only keys its map by name (and so throws on a reused key) from
// GeoModel 6.31; older versions keyed by node and kept both volumes silently.
TEST_CASE("PublishRejectsReusedKey", "[publishing]") {
    const Materials materials;
    const auto first = makeVolume(materials, "first");
    const auto second = makeVolume(materials, "second");

    Publishers publishers;
    const PublishingScope scope{publishers};
    publish("Test", "key", first);

    // The same volume under the same key again is accepted and not duplicated.
    CHECK_NOTHROW(publish("Test", "key", first));
    // A different volume under a taken key is an error.
    CHECK_THROWS(publish("Test", "key", second));

    const auto published = publishers.system("Test").getPublishedFPV();
    REQUIRE(published.size() == 1);
    CHECK(published.begin()->second == first.get());
}

// Without a scope publish() records nothing; nested scopes route to the
// innermost one and restore the outer one when they close.
TEST_CASE("PublishingScopeRouting", "[publishing]") {
    const Materials materials;
    const auto a = makeVolume(materials, "a");
    const auto b = makeVolume(materials, "b");
    const auto c = makeVolume(materials, "c");

    Publishers outer;
    Publishers inner;
    publish("Test", "unscoped", a);
    {
        const PublishingScope outerScope{outer};
        {
            const PublishingScope innerScope{inner};
            publish("Test", "inner", b);
        }
        publish("Test", "outer", c);
    }

    CHECK(outer.all().size() == 1);
    CHECK(inner.all().size() == 1);
    const auto outerPublished = outer.system("Test").getPublishedFPV();
    const auto innerPublished = inner.system("Test").getPublishedFPV();
    REQUIRE(outerPublished.size() == 1);
    REQUIRE(innerPublished.size() == 1);
    CHECK(outerPublished.begin()->second == c.get());
    CHECK(innerPublished.begin()->second == b.get());
}
