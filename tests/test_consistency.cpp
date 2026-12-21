// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Configurations.h"
#include "SHiP/geometry/Layout.h"
#include "SHiP/geometry/StaticChecks.h"
#include "SHiP/geometry/SubsystemRegistry.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>
#include <GeoModelKernel/GeoTube.h>
#include <GeoModelKernel/GeoVPhysVol.h>
#include <GeoModelKernel/GeoVolumeCursor.h>

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

using SHiP::geometry::assembleConfiguration;
using SHiP::geometry::kConfigurations;
namespace layout = SHiP::geometry::layout;
namespace units = SHiP::geometry::units;
using units::gm;

namespace {

// The slots Layout.h checks for each configuration of Configurations.h, so that
// the tests below can compare what is built with what was checked.
struct ConfigurationSlots {
    std::string_view name;
    std::span<const layout::Slot> slots;
};
constexpr std::array kConfigurationSlots{
    ConfigurationSlots{.name = "hcal-ship-v1", .slots = layout::kSlots},
    ConfigurationSlots{.name = "hcal-lhcb-v1", .slots = layout::kSlotsHcalLhcb},
};

// The slots of a configuration, empty if the table above does not list it.
std::span<const layout::Slot> slotsOf(std::string_view configuration) {
    for (const auto& entry : kConfigurationSlots) {
        if (entry.name == configuration) {
            return entry.slots;
        }
    }
    return {};
}

// Names of the world's subsystem children (the Cavern rock is skipped).
std::vector<std::string> collectSubsystems(const GeoPhysVol* world) {
    std::vector<std::string> names;
    for (unsigned int i = 0; i < world->getNChildVols(); ++i) {
        std::string name = world->getChildVol(i)->getLogVol()->getName();
        if (name != "/SHiP/cavern") {
            names.push_back(std::move(name));
        }
    }
    return names;
}

struct FoundChild {
    const GeoVPhysVol* vol;
    unsigned int index;
};

std::optional<FoundChild> findChild(const GeoPhysVol* parent, std::string_view name) {
    for (unsigned int i = 0; i < parent->getNChildVols(); ++i) {
        const GeoVPhysVol* child = &*parent->getChildVol(i);
        if (child->getLogVol()->getName() == name) {
            return FoundChild{.vol = child, .index = i};
        }
    }
    return std::nullopt;
}

// Recursively assert every placement transform is a pure rotation (no
// reflection): the linear part of getXToChildVol must have positive
// determinant. Guards against left-handed frames like the one fixed in PR #70
// (SBTStructureBuilder), which Geant4 rejects as improper rotations.
//
// A volume places its children the same way wherever it is placed itself, so
// each volume is checked once: the calorimeter of hcal-lhcb-v1 alone has about
// 260,000 placements of far fewer distinct volumes. The children are walked
// with a cursor, as getXToChildVol(i) walks the children up to i on each call.
void checkRightHanded(const GeoVPhysVol* vol, const std::string& path,
                      std::unordered_set<const GeoVPhysVol*>& checked) {
    checked.insert(vol);
    unsigned int i = 0;
    for (GeoVolumeCursor cursor(vol); !cursor.atEnd(); cursor.next(), ++i) {
        const PVConstLink childLink = cursor.getVolume();
        const GeoVPhysVol* child = &*childLink;
        const double det = cursor.getTransform().linear().determinant();
        const bool rightHanded = det > 0.0;
        const bool unchecked = !checked.contains(child);
        if (rightHanded && !unchecked) {
            continue;
        }
        const std::string childPath =
            path + "/[" + std::to_string(i) + "]" + child->getLogVol()->getName();
        if (!rightHanded) {
            FAIL_CHECK("Placement " << childPath << " has determinant " << det);
        }
        if (unchecked) {
            checkRightHanded(child, childPath, checked);
        }
    }
}

}  // namespace

TEST_CASE("ConsistencyTest.EveryConfigurationHasSlots", "[consistency]") {
    CHECK(kConfigurationSlots.size() == kConfigurations.size());
    for (const auto& configuration : kConfigurations) {
        INFO("Configuration " << configuration.name);
        CHECK(!slotsOf(configuration.name).empty());
    }
}

TEST_CASE("ConsistencyTest.AllRotationsRightHanded", "[consistency]") {
    for (const auto& configuration : kConfigurations) {
        INFO("Configuration " << configuration.name);
        const auto world = assembleConfiguration(configuration.name);
        REQUIRE(world != nullptr);

        std::unordered_set<const GeoVPhysVol*> checked;
        checkRightHanded(world, world->getLogVol()->getName(), checked);
    }
}

TEST_CASE("ConsistencyTest.ExpectedSubsystemCount", "[consistency]") {
    for (const auto& configuration : kConfigurations) {
        INFO("Configuration " << configuration.name);
        const auto world = assembleConfiguration(configuration.name);
        REQUIRE(world != nullptr);

        const auto subsystems = collectSubsystems(world);
        const auto expected = slotsOf(configuration.name).size();
        CHECK(subsystems.size() == expected);  // NOLINT(readability/check)
    }
}

// Ordering, overlaps and envelope fits are static_asserts in Layout.h; this
// checks that the builder actually places each container at its slot with the
// extents the layout assumed.
TEST_CASE("ConsistencyTest.SubsystemsPlacedAsInLayout", "[consistency]") {
    for (const auto& configuration : kConfigurations) {
        INFO("Configuration " << configuration.name);
        const auto world = assembleConfiguration(configuration.name);
        REQUIRE(world != nullptr);

        for (const auto& slot : slotsOf(configuration.name)) {
            INFO("Subsystem " << slot.path);
            const auto child = findChild(world, slot.path);
            if (!child) {
                FAIL("not placed in the world");
                continue;
            }
            const auto& placed = *child;
            const GeoTrf::Vector3D t = world->getXToChildVol(placed.index).translation();
            CHECK(t.x() == gm(slot.x));
            CHECK(t.y() == gm(slot.y));
            CHECK(t.z() == gm(slot.z));

            // Every container is a box except the SND's, a stepped union of
            // boxes whose bounding box is its slot, and the muon shield's, a box
            // with the SND's sections cut out of it.
            const GeoShape* shape = placed.vol->getLogVol()->getShape();
            if (slot.path == layout::kMuonShield.path) {
                std::size_t nCuts = 0;
                while (const auto* cut = dynamic_cast<const GeoShapeSubtraction*>(shape)) {
                    shape = cut->getOpA();
                    ++nCuts;
                }
                CHECK(nCuts == SHiP::geometry::MuonShieldFactory::k_sndCavity.size());
            }
            if (slot.path == layout::kNeutrinoDetector.path) {
                double xmin = 0;
                double ymin = 0;
                double zmin = 0;
                double xmax = 0;
                double ymax = 0;
                double zmax = 0;
                shape->extent(xmin, ymin, zmin, xmax, ymax, zmax);
                CHECK(xmin == -gm(slot.halfX));
                CHECK(xmax == gm(slot.halfX));
                CHECK(ymin == -gm(slot.halfY));
                CHECK(ymax == gm(slot.halfY));
                CHECK(zmin == -gm(slot.halfZ));
                CHECK(zmax == gm(slot.halfZ));
                continue;
            }
            const auto* box = dynamic_cast<const GeoBox*>(shape);
            REQUIRE(box != nullptr);
            CHECK(box->getXHalfLength() == gm(slot.halfX));
            CHECK(box->getYHalfLength() == gm(slot.halfY));
            CHECK(box->getZHalfLength() == gm(slot.halfZ));
        }
    }
}

// Negative controls for the Layout.h predicates: each must reject a layout
// that is broken in the way it is meant to catch.
namespace {
using layout::Slot;
constexpr auto kSwapped = [] {
    auto slots = layout::kSlots;
    std::swap(slots[3], slots[4]);
    return slots;
}();
constexpr auto kMagnetOnTiming = [] {
    auto slots = layout::kSlots;
    slots[6].z = layout::kTimingDetector.z;
    return slots;
}();
// The SND moved 1 m upstream, deeper into the muon shield.
constexpr auto kSndUpstream = [] {
    auto slots = layout::kSlots;
    slots[2].z = slots[2].z - 1000.0 * units::mm;
    return slots;
}();
// The upstream trackers container 100 mm further downstream, into the magnet.
constexpr auto kTrackersInMagnet = [] {
    auto slots = layout::kSlots;
    slots[5].z = slots[5].z + 100.0 * units::mm;
    return slots;
}();
constexpr std::array kTrackersMagnetOverlap{layout::KnownOverlap{
    .a = layout::kTrackersUpstream.path,
    .b = layout::kMagnet.path,
    .region = SHiP::geometry::checks::bounds(-2607, 2607, -3360, 3601, 87220, 87300)}};
constexpr std::array<layout::CutOut, 0> kNoCutOuts{};
}  // namespace

static_assert(layout::firstOutOfOrder(kSwapped) == 3);
static_assert(layout::firstUnexpectedOverlap(kMagnetOnTiming) != SHiP::geometry::checks::npos);
// The trackers must stay clear of the magnet: Geant4 would otherwise look up
// particles in the magnet gap in the trackers instead of the magnet (#118).
static_assert(layout::firstUnexpectedOverlap(kTrackersInMagnet) == 5,
              "a trackers container that reaches into the magnet is found");
static_assert(layout::firstUnexpectedOverlap(kTrackersInMagnet, kTrackersMagnetOverlap) ==
                  SHiP::geometry::checks::npos,
              "an overlap listed as known is accepted");
static_assert(layout::firstUnexpectedOverlap(layout::kSlots, layout::kKnownOverlaps, kNoCutOuts) ==
                  1,
              "without its cavity, the muon shield overlaps the SND");
static_assert(layout::firstUnexpectedOverlap(kSndUpstream) == 1,
              "an SND that leaves its cavity in the muon shield overlaps it");
static_assert(!layout::fitsEnvelopeZ(Slot{.z = layout::kDecayVolume.z + 1.0 * units::mm,
                                          .halfZ = layout::kDecayVolume.halfZ},
                                     SHiP::geometry::envelopes::kDecayVolume));
static_assert(!SHiP::geometry::checks::overlaps(
                  SHiP::geometry::checks::Span{.lo = 0.0 * units::mm, .hi = 1.0 * units::mm},
                  SHiP::geometry::checks::Span{.lo = 1.0 * units::mm, .hi = 2.0 * units::mm}),
              "touching spans do not overlap");

namespace {
using SHiP::geometry::checks::bounds;
// An L in x-y: the corner x > 1, y > 1 is rock.
constexpr std::array kL{bounds(0, 2, 0, 1, 0, 1), bounds(0, 1, 1, 2, 0, 1)};
}  // namespace

static_assert(SHiP::geometry::checks::coveredBy(bounds(0, 1, 0, 2, 0, 1), kL),
              "a box spanning two halls is covered");
static_assert(!SHiP::geometry::checks::coveredBy(bounds(0, 2, 0, 2, 0, 1), kL),
              "the missing corner of the L is found");
static_assert(!SHiP::geometry::checks::coveredBy(bounds(0, 1, 0, 1, 0, 2), kL),
              "a box poking out along z is not covered");
// The calorimeter used to end 442 mm past the experiment hall.
static_assert(layout::kCalorimeter.box().z.hi <= layout::kCavities[1].z.hi,
              "the calorimeter ends inside the experiment hall");

namespace {
constexpr auto kUnit = bounds(0, 1, 0, 1, 0, 1);
}  // namespace

static_assert(SHiP::geometry::checks::overlapsWithin(kUnit, bounds(0.5, 2, 0, 1, 0, 1),
                                                     bounds(0.5, 1, 0, 1, 0, 1)),
              "an overlap inside its region is accepted");
static_assert(!SHiP::geometry::checks::overlapsWithin(kUnit, bounds(0.4, 2, 0, 1, 0, 1),
                                                      bounds(0.5, 1, 0, 1, 0, 1)),
              "an overlap that grows past its region is rejected");
static_assert(!SHiP::geometry::checks::overlapsWithin(kUnit, bounds(1, 2, 0, 1, 0, 1),
                                                      bounds(0.5, 1, 0, 1, 0, 1)),
              "boxes that only touch are not a known overlap");
static_assert(SHiP::geometry::checks::coveredBy(
                  SHiP::geometry::checks::shrunk(bounds(0, 4, 0, 4, -1, 4), 1.0 * units::mm),
                  std::array{bounds(0, 4, 0, 4, 0, 4)}),
              "a box sticking out by 1 is within 1 of the region");
static_assert(!SHiP::geometry::checks::coveredBy(
                  SHiP::geometry::checks::shrunk(bounds(0, 4, 0, 4, -1.5, 4), 1.0 * units::mm),
                  std::array{bounds(0, 4, 0, 4, 0, 4)}),
              "a box sticking out by 1.5 is not");
