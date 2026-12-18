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

GeoIntrusivePtr<GeoFullPhysVol> makeVolume(const Materials& materials, const std::string& name) {
    const auto box = make_intrusive<GeoBox>(1.0, 1.0, 1.0);
    const auto log = make_intrusive<GeoLogVol>(name, box, materials.requireMaterial("Air"));
    return make_intrusive<GeoFullPhysVol>(log);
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
    GeoIntrusivePtr<GeoVPhysVol> build(Publishers& publishers) {
        auto volume = makeVolume(m_materials.get(), descriptor().node);
        publishers.publish(descriptor().name, descriptor().node, volume);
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
    GeoIntrusivePtr<GeoVPhysVol> build() {
        return makeVolume(m_materials.get(), descriptor().node);
    }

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

// A key holds one volume: the same volume again is a no-op, another throws.
TEST_CASE("PublishRejectsReusedKey", "[publishing]") {
    const Materials materials;
    const auto first = makeVolume(materials, "first");
    const auto second = makeVolume(materials, "second");

    Publishers publishers;
    publishers.publish("Test", "key", first);

    // The same volume under the same key again is accepted and not duplicated.
    CHECK_NOTHROW(publishers.publish("Test", "key", first));
    // A different volume under a taken key is an error.
    CHECK_THROWS_AS(publishers.publish("Test", "key", second), std::invalid_argument);
    // So is a null one.
    CHECK_THROWS_AS(publishers.publish("Test", "other", nullptr), std::invalid_argument);

    const auto& published = publishers.systems().at("Test");
    REQUIRE(published.size() == 1);
    CHECK(published.at("key") == first);
}

// Each system has its own volumes, in name order.
TEST_CASE("PublishersPerSystem", "[publishing]") {
    const Materials materials;
    const auto a = makeVolume(materials, "a");
    const auto b = makeVolume(materials, "b");

    Publishers publishers;
    publishers.publish("Zeta", "a", a);
    publishers.publish("Alpha", "b", b);

    const auto& systems = publishers.systems();
    REQUIRE(systems.size() == 2);
    const auto& [firstName, firstVolumes] = *systems.begin();
    CHECK(firstName == "Alpha");
    CHECK(firstVolumes.at("b") == b);
    const auto& [lastName, lastVolumes] = *systems.rbegin();
    CHECK(lastName == "Zeta");
    CHECK(lastVolumes.at("a") == a);
}

// A published volume stays alive for as long as the Publishers holding it,
// even once nothing else refers to it.
TEST_CASE("PublishersKeepVolumesAlive", "[publishing]") {
    Publishers publishers;
    {
        const auto volume = SHiP::geometry::buildSubsystem("PublishingStub", publishers);
        REQUIRE(volume);
    }
    const auto& published = publishers.systems().at("PublishingStub");
    REQUIRE(published.size() == 1);
    const auto& [key, volume] = *published.begin();
    CHECK(volume->refCount() == 1);
    CHECK(volume->getLogVol()->getName() == key);
}

// The registry hands the caller's Publishers to a factory that takes one, and
// still builds a factory that does not.
TEST_CASE("RegistryPassesPublishers", "[publishing]") {
    Publishers publishers;
    const auto volume = SHiP::geometry::buildSubsystem("PublishingStub", publishers);
    REQUIRE(volume);
    const auto& published = publishers.systems().at("PublishingStub");
    REQUIRE(published.size() == 1);
    CHECK(published.begin()->second.get() == volume.get());

    const auto plain = SHiP::geometry::buildSubsystem("PlainStub", publishers);
    CHECK(plain);
    CHECK(publishers.systems().size() == 1);

    // Without a Publishers, the build still works and publishes nowhere.
    const auto discarded = SHiP::geometry::buildSubsystem("PublishingStub");
    CHECK(discarded);
}

// merge() adds everything or, on a key taken by another volume, nothing.
TEST_CASE("MergeIsAllOrNothing", "[publishing]") {
    const Materials materials;
    const auto a = makeVolume(materials, "a");
    const auto b = makeVolume(materials, "b");
    const auto c = makeVolume(materials, "c");

    Publishers target;
    target.publish("Test", "a", a);

    Publishers conflicting;
    conflicting.publish("Other", "c", c);
    conflicting.publish("Test", "a", b);
    CHECK_THROWS_AS(target.merge(std::move(conflicting)), std::invalid_argument);
    CHECK(target.systems().size() == 1);
    REQUIRE(target.systems().at("Test").size() == 1);
    CHECK(target.systems().at("Test").at("a") == a);

    Publishers compatible;
    compatible.publish("Test", "a", a);
    compatible.publish("Test", "b", b);
    CHECK_NOTHROW(target.merge(std::move(compatible)));
    CHECK(target.systems().at("Test").size() == 2);
}

// A build whose key is already taken throws and leaves the caller's
// publishers holding the volume that was there before.
TEST_CASE("RegistryKeepsPublishersOnConflict", "[publishing]") {
    Publishers publishers;
    const auto first = SHiP::geometry::buildSubsystem("PublishingStub", publishers);
    CHECK_THROWS_AS(SHiP::geometry::buildSubsystem("PublishingStub", publishers),
                    std::invalid_argument);
    const auto& published = publishers.systems().at("PublishingStub");
    REQUIRE(published.size() == 1);
    CHECK(published.begin()->second.get() == first.get());
}
