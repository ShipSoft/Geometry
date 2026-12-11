// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemDescriptor.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

using SHiP::geometry::Materials;
using SHiP::geometry::Publishers;
using SHiP::geometry::SubsystemDescriptor;

namespace {

// A fresh, unowned volume, as a factory's build() returns it.
GeoFullPhysVol* newVolume(const Materials& materials, const std::string& name) {
    const auto* box = new GeoBox(1.0, 1.0, 1.0);
    const auto* log = new GeoLogVol(name, box, materials.requireMaterial("Air"));
    return new GeoFullPhysVol(log);
}

GeoIntrusivePtr<GeoFullPhysVol> makeVolume(const Materials& materials, const std::string& name) {
    return GeoIntrusivePtr<GeoFullPhysVol>{newVolume(materials, name)};
}

// A factory that publishes its volume, for the registry to pass Publishers to.
class PublishingStubFactory {
   public:
    explicit PublishingStubFactory(Materials& materials) : m_materials(materials) {}
    static constexpr SubsystemDescriptor descriptor() {
        return {.name = "PublishingStub",
                .node = "/test/publishing_stub",
                .id = 9001,
                .x_mm = 0.0,
                .y_mm = 0.0,
                .z_mm = 0.0,
                .isWorld = false};
    }
    GeoVPhysVol* build(Publishers& publishers) {
        auto* volume = newVolume(m_materials.get(), descriptor().node);
        publishers.publish(descriptor().name, descriptor().node, *volume);
        return volume;
    }

   private:
    std::reference_wrapper<Materials> m_materials;
};

// A factory with only build(), which the registry must still be able to call.
class PlainStubFactory {
   public:
    explicit PlainStubFactory(Materials& materials) : m_materials(materials) {}
    static constexpr SubsystemDescriptor descriptor() {
        return {.name = "PlainStub",
                .node = "/test/plain_stub",
                .id = 9002,
                .x_mm = 0.0,
                .y_mm = 0.0,
                .z_mm = 0.0,
                .isWorld = false};
    }
    GeoVPhysVol* build() { return newVolume(m_materials.get(), descriptor().node); }

   private:
    std::reference_wrapper<Materials> m_materials;
};

// Registered the way REGISTER_SUBSYSTEM does it, minus the link anchor, which
// a factory in the test itself does not need.
[[maybe_unused]] const bool publishingStubRegistered = SHiP::geometry::registerSubsystem(
    PublishingStubFactory::descriptor(), &SHiP::geometry::detail::buildWith<PublishingStubFactory>);
[[maybe_unused]] const bool plainStubRegistered = SHiP::geometry::registerSubsystem(
    PlainStubFactory::descriptor(), &SHiP::geometry::detail::buildWith<PlainStubFactory>);

}  // namespace

// The duplicate-key guarantee documented on publish() comes from GeoPublisher,
// which only keys its map by name (and so throws on a reused key) from
// GeoModel 6.31; older versions keyed by node and kept both volumes silently.
TEST_CASE("PublishRejectsReusedKey", "[publishing]") {
    const Materials materials;
    const auto first = makeVolume(materials, "first");
    const auto second = makeVolume(materials, "second");

    Publishers publishers;
    publishers.publish("Test", "key", *first);

    // The same volume under the same key again is accepted and not duplicated.
    CHECK_NOTHROW(publishers.publish("Test", "key", *first));
    // A different volume under a taken key is an error.
    CHECK_THROWS(publishers.publish("Test", "key", *second));

    const auto published = publishers.system("Test").getPublishedFPV();
    REQUIRE(published.size() == 1);
    CHECK(published.begin()->second == first.get());
}

// Each system gets its own publisher, named after it, in name order.
TEST_CASE("PublishersPerSystem", "[publishing]") {
    const Materials materials;
    const auto a = makeVolume(materials, "a");
    const auto b = makeVolume(materials, "b");

    Publishers publishers;
    publishers.publish("Zeta", "a", *a);
    publishers.publish("Alpha", "b", *b);

    const auto& systems = publishers.systems();
    REQUIRE(systems.size() == 2);
    CHECK(systems.begin()->first == "Alpha");
    CHECK(systems.begin()->second.getName() == "Alpha");
    CHECK(systems.rbegin()->second.getName() == "Zeta");
}

// The registry hands the caller's Publishers to a factory that takes one, and
// still builds a factory that does not.
TEST_CASE("RegistryPassesPublishers", "[publishing]") {
    Publishers publishers;
    const GeoIntrusivePtr<GeoVPhysVol> volume{
        SHiP::geometry::buildSubsystem("PublishingStub", publishers)};
    REQUIRE(volume);
    const auto published = publishers.system("PublishingStub").getPublishedFPV();
    REQUIRE(published.size() == 1);
    CHECK(published.begin()->second == volume.get());

    const GeoIntrusivePtr<GeoVPhysVol> plain{
        SHiP::geometry::buildSubsystem("PlainStub", publishers)};
    CHECK(plain);
    CHECK(publishers.systems().size() == 1);

    // Without a Publishers, the build still works and publishes nowhere.
    const GeoIntrusivePtr<GeoVPhysVol> discarded{SHiP::geometry::buildSubsystem("PublishingStub")};
    CHECK(discarded);
}

// merge() adds everything or, on a key taken by another volume, nothing.
TEST_CASE("MergeIsAllOrNothing", "[publishing]") {
    const Materials materials;
    const auto a = makeVolume(materials, "a");
    const auto b = makeVolume(materials, "b");
    const auto c = makeVolume(materials, "c");

    Publishers target;
    target.publish("Test", "a", *a);

    Publishers conflicting;
    conflicting.publish("Other", "c", *c);
    conflicting.publish("Test", "a", *b);
    CHECK_THROWS_AS(target.merge(std::move(conflicting)), std::invalid_argument);
    CHECK(target.systems().size() == 1);
    REQUIRE(target.system("Test").getPublishedFPV().size() == 1);
    CHECK(target.system("Test").getPublishedFPV().begin()->second == a.get());

    Publishers compatible;
    compatible.publish("Test", "a", *a);
    compatible.publish("Test", "b", *b);
    CHECK_NOTHROW(target.merge(std::move(compatible)));
    CHECK(target.system("Test").getPublishedFPV().size() == 2);
}

// A build whose key is already taken throws and leaves the caller's
// publishers pointing at the volume that was there before.
TEST_CASE("RegistryKeepsPublishersOnConflict", "[publishing]") {
    Publishers publishers;
    const GeoIntrusivePtr<GeoVPhysVol> first{
        SHiP::geometry::buildSubsystem("PublishingStub", publishers)};
    CHECK_THROWS_AS(SHiP::geometry::buildSubsystem("PublishingStub", publishers),
                    std::invalid_argument);
    const auto published = publishers.system("PublishingStub").getPublishedFPV();
    REQUIRE(published.size() == 1);
    CHECK(published.begin()->second == first.get());
}
