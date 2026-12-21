// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/Trackers/TrackersFactory.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>

using Catch::Matchers::WithinAbs;
using SHiP::geometry::Materials;
using SHiP::geometry::TrackersDownstreamFactory;
using SHiP::geometry::TrackersFactory;
using SHiP::geometry::TrackersUpstreamFactory;
using SHiP::geometry::units::gm;

static const GeoVPhysVol* findChild(const GeoVPhysVol* parent, const std::string& name) {
    for (unsigned int i = 0; i < parent->getNChildVols(); ++i) {
        const PVConstLink child = parent->getChildVol(i);
        if (child->getLogVol()->getName() == name) {
            return &*child;
        }
    }
    return nullptr;
}

static std::optional<unsigned int> findChildIndex(const GeoVPhysVol* parent,
                                                  const std::string& name) {
    for (unsigned int i = 0; i < parent->getNChildVols(); ++i) {
        if (parent->getChildVol(i)->getLogVol()->getName() == name) {
            return i;
        }
    }
    return std::nullopt;
}

namespace {

// The two containers, built from one materials catalogue.
struct Containers {
    explicit Containers(Materials& materials)
        : upstream(TrackersUpstreamFactory(materials).build()),
          downstream(TrackersDownstreamFactory(materials).build()) {}

    // Station @p s (0-based), or nullptr if its container does not hold it.
    [[nodiscard]] const GeoVPhysVol* station(int s) const {
        return findChild(s < 2 ? upstream : downstream,
                         "/SHiP/trackers/station_" + std::to_string(s + 1));
    }

    GeoIntrusivePtr<GeoPhysVol> upstream;
    GeoIntrusivePtr<GeoPhysVol> downstream;
};

// The station box has the size the constants describe.
void checkStationSize(const GeoVPhysVol& station) {
    const auto* box = dynamic_cast<const GeoBox*>(station.getLogVol()->getShape());
    REQUIRE(box != nullptr);
    CHECK(box->getXHalfLength() == gm(TrackersFactory::s_halfX));
    CHECK(box->getYHalfLength() == gm(TrackersFactory::s_halfY));
    CHECK(box->getZHalfLength() == gm(TrackersFactory::s_halfZ));
}

// Station @p s (0-based) is in @p container and, once that is placed at
// @p centreZ, at the world position the constants describe.
void checkStation(const GeoVPhysVol* container, int s, double centreZ) {
    const std::string name = "/SHiP/trackers/station_" + std::to_string(s + 1);
    INFO("station " << name);
    const auto index = findChildIndex(container, name);
    REQUIRE(index.has_value());
    const unsigned int idx = index.value_or(0);
    checkStationSize(*container->getChildVol(idx));
    const GeoTrf::Vector3D position = container->getXToChildVol(idx).translation();
    CHECK(position.y() == 0.0);
    CHECK(centreZ + position.z() == gm(TrackersFactory::s_stationZ.at(s)));
    CHECK(container->getIdOfChildVol(idx).value_or(-1) == s);
}

}  // namespace

// Station sizes and positions are checked against the EDMS envelopes at
// compile time (Layout.h); this checks the factories build what those
// constants describe.
TEST_CASE("TrackersStationsMatchConstants", "[trackers]") {
    Materials materials;
    const Containers containers(materials);
    REQUIRE(containers.upstream != nullptr);
    REQUIRE(containers.downstream != nullptr);
    for (const int s : {0, 1}) {
        checkStation(containers.upstream, s, TrackersUpstreamFactory::descriptor().z_mm);
    }
    for (const int s : {2, 3}) {
        checkStation(containers.downstream, s, TrackersDownstreamFactory::descriptor().z_mm);
    }
}

// Stations 1 and 2 and the tracker-magnet marker are upstream of the magnet,
// stations 3 and 4 downstream.
TEST_CASE("TrackersContainersHoldTheirStations", "[trackers]") {
    Materials materials;
    const Containers containers(materials);
    REQUIRE(containers.upstream != nullptr);
    REQUIRE(containers.downstream != nullptr);
    CHECK(containers.upstream->getNChildVols() == 3u);    // NOLINT(readability/check)
    CHECK(containers.downstream->getNChildVols() == 2u);  // NOLINT(readability/check)
    for (int s = 0; s < TrackersFactory::s_nStations; ++s) {
        INFO("missing station: " << s + 1);
        CHECK(containers.station(s) != nullptr);
    }
}

// Each station holds 4 views, y, u, v, y, at the design positions along the
// beam, on the beam axis (s_stationYOffset below the station centre) and not
// rotated: the stereo tilt is applied per module.
TEST_CASE("TrackersStationHasViews", "[trackers]") {
    Materials materials;
    const Containers containers(materials);
    const GeoVPhysVol* st1 = containers.station(0);
    REQUIRE(st1 != nullptr);
    REQUIRE(st1->getNChildVols() == static_cast<unsigned>(TrackersFactory::s_nViews));
    for (int v = 0; v < TrackersFactory::s_nViews; ++v) {
        INFO("view " << v);
        const auto index =
            findChildIndex(st1, "/SHiP/trackers/station_1/view_" + std::to_string(v) + "/envelope");
        REQUIRE(index.has_value());
        const GeoTrf::Transform3D x = st1->getXToChildVol(index.value_or(0));
        CHECK(x.translation().y() == -gm(TrackersFactory::s_stationYOffset));
        CHECK(x.translation().z() == gm(TrackersFactory::s_viewZ.at(v)));
        CHECK(x.linear().isIdentity());
    }
}

// A view contains a frame plus two sub-layers of 19 modules of 16 straws.
TEST_CASE("TrackersViewHasFrameAndSubLayers", "[trackers]") {
    Materials materials;
    const Containers containers(materials);
    const GeoVPhysVol* st1 = containers.station(0);
    REQUIRE(st1 != nullptr);
    const GeoVPhysVol* view0 = findChild(st1, "/SHiP/trackers/station_1/view_0/envelope");
    REQUIRE(view0 != nullptr);
    // 1 frame + 2 sub-layers
    CHECK(view0->getNChildVols() == 3u);  // NOLINT(readability/check)
    const GeoVPhysVol* sub0 = findChild(view0, "/SHiP/trackers/station_1/view_0/sublayer_0_body");
    REQUIRE(sub0 != nullptr);
    REQUIRE(sub0->getNChildVols() == static_cast<unsigned>(TrackersFactory::s_modulesPerSubLayer));
    const GeoVPhysVol* module = &*sub0->getChildVol(0);
    CHECK(module->getLogVol()->getName() == "/SHiP/trackers/module");
    CHECK(module->getNChildVols() == static_cast<unsigned>(TrackersFactory::s_strawsPerModule));
    CHECK(TrackersFactory::s_nStraws == 304);
}

// The modules of the y views are horizontal and 320 mm apart; those of the u
// and v views are tilted by +-atan(32/400) and stacked as a staircase,
// h/cos(a) = 321.02 mm apart. Every module corner stays inside its sub-layer.
TEST_CASE("TrackersModulesFollowTheViewStereo", "[trackers]") {
    Materials materials;
    const Containers containers(materials);
    const GeoVPhysVol* st1 = containers.station(0);
    REQUIRE(st1 != nullptr);

    const double stereo = std::atan(32.0 / 400.0);
    for (int v = 0; v < TrackersFactory::s_nViews; ++v) {
        const std::string viewName = "/SHiP/trackers/station_1/view_" + std::to_string(v);
        const GeoVPhysVol* view = findChild(st1, viewName + "/envelope");
        REQUIRE(view != nullptr);
        const double angle = TrackersFactory::s_viewStereoSign.at(v) * stereo;
        const double pitch = gm(TrackersFactory::s_moduleHeight) / std::cos(angle);
        for (int l = 0; l < TrackersFactory::s_nSubLayers; ++l) {
            INFO("view " << v << ", sub-layer " << l);
            const GeoVPhysVol* sub =
                findChild(view, viewName + "/sublayer_" + std::to_string(l) + "_body");
            REQUIRE(sub != nullptr);
            const auto* subBox = dynamic_cast<const GeoBox*>(sub->getLogVol()->getShape());
            REQUIRE(subBox != nullptr);
            const auto* moduleBox =
                dynamic_cast<const GeoBox*>(sub->getChildVol(0)->getLogVol()->getShape());
            REQUIRE(moduleBox != nullptr);
            for (unsigned m = 0; m < sub->getNChildVols(); ++m) {
                const GeoTrf::Transform3D x = sub->getXToChildVol(m);
                const GeoTrf::Vector3D axis = x.linear() * GeoTrf::Vector3D(1.0, 0.0, 0.0);
                CHECK_THAT(std::atan2(axis.y(), axis.x()), WithinAbs(angle, 1e-12));
                if (m > 0) {
                    const double dy =
                        x.translation().y() - sub->getXToChildVol(m - 1).translation().y();
                    CHECK_THAT(dy, WithinAbs(pitch, 1e-9));
                }
                for (const double sx : {-1.0, 1.0}) {
                    for (const double sy : {-1.0, 1.0}) {
                        const GeoTrf::Vector3D corner =
                            x * GeoTrf::Vector3D(sx * moduleBox->getXHalfLength(),
                                                 sy * moduleBox->getYHalfLength(), 0.0);
                        CHECK(std::abs(corner.x()) <= subBox->getXHalfLength());
                        CHECK(std::abs(corner.y()) <= subBox->getYHalfLength());
                    }
                }
            }
        }
    }
}

// aegir records a single copy number per straw hit, that of the straw wall, so
// it must be unique across the subsystem and not only within its module.
TEST_CASE("TrackersStrawCopyNumbersAreUnique", "[trackers]") {
    using TF = TrackersFactory;
    Materials materials;
    const Containers containers(materials);

    std::set<int> seen;
    for (int s = 0; s < TF::s_nStations; ++s) {
        const std::string stationName = "/SHiP/trackers/station_" + std::to_string(s + 1);
        const GeoVPhysVol* station = containers.station(s);
        REQUIRE(station != nullptr);
        for (int v = 0; v < TF::s_nViews; ++v) {
            const std::string viewName = stationName + "/view_" + std::to_string(v);
            const GeoVPhysVol* view = findChild(station, viewName + "/envelope");
            REQUIRE(view != nullptr);
            for (int l = 0; l < TF::s_nSubLayers; ++l) {
                const GeoVPhysVol* sub =
                    findChild(view, viewName + "/sublayer_" + std::to_string(l) + "_body");
                REQUIRE(sub != nullptr);
                for (int m = 0; m < TF::s_modulesPerSubLayer; ++m) {
                    const PVConstLink module = sub->getChildVol(m);
                    for (int i = 0; i < TF::s_strawsPerModule; ++i) {
                        const int id = module->getIdOfChildVol(i).value_or(-1);
                        seen.insert(id);
                        if (id != TF::strawCopyNumber(s, v, l, m, i)) {
                            FAIL(viewName << ", sub-layer " << l << ", module " << m << ", straw "
                                          << i << " has copy number " << id);
                        }
                    }
                }
            }
        }
    }
    CHECK(seen.size() == 9728);
    CHECK(*seen.begin() == 0);
    CHECK(*seen.rbegin() == 9727);
}

// The inert TrackerMagnet marker is built where s_trackerMagnetZ puts it;
// Layout.h checks at compile time that this is in the gap between station 2
// and the spectrometer-magnet yoke.
TEST_CASE("TrackersHasTrackerMagnet", "[trackers]") {
    Materials materials;
    const auto tc = TrackersUpstreamFactory(materials).build();
    REQUIRE(tc != nullptr);
    const auto index = findChildIndex(tc, "/SHiP/trackers/tracker_magnet");
    INFO("tracker_magnet not found");
    REQUIRE(index.has_value());
    // REQUIRE aborts the test case, which clang-tidy cannot see.
    // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
    const unsigned int idx = *index;
    const GeoVPhysVol* tm = &*tc->getChildVol(idx);
    const auto* box = dynamic_cast<const GeoBox*>(tm->getLogVol()->getShape());
    REQUIRE(box != nullptr);
    CHECK(box->getZHalfLength() == gm(TrackersFactory::s_trackerMagnetHalfZ));
    CHECK(tc->getXToChildVol(idx).translation().z() ==
          gm(TrackersFactory::s_trackerMagnetZ - TrackersUpstreamFactory::s_containerCentreZ));
}

// Given a Publishers, the factories publish the four stations, keyed by their
// names, under the "Trackers" system; build() without one publishes nothing.
TEST_CASE("TrackersPublishesStations", "[trackers]") {
    Materials materials;
    SHiP::geometry::Publishers publishers;
    const auto upstream = TrackersUpstreamFactory(materials).build(publishers);
    const auto downstream = TrackersDownstreamFactory(materials).build(publishers);
    REQUIRE(upstream != nullptr);
    REQUIRE(downstream != nullptr);
    const auto& systems = publishers.systems();
    REQUIRE(systems.size() == 1);
    const auto& [name, published] = *systems.begin();
    CHECK(name == "Trackers");
    REQUIRE(published.size() == TrackersFactory::s_nStations);
    for (int i = 1; i <= TrackersFactory::s_nStations; ++i) {
        const std::string station = "/SHiP/trackers/station_" + std::to_string(i);
        INFO("station " << station);
        const auto it = published.find(station);
        REQUIRE(it != published.end());
        const auto& [key, volume] = *it;
        CHECK(volume.get() == findChild(i <= 2 ? upstream : downstream, station));
    }

    // A second build into it is rejected (the keys are taken) and changes
    // nothing: the stations are still the ones in the first tree.
    CHECK_THROWS_AS(TrackersUpstreamFactory(materials).build(publishers), std::invalid_argument);
    REQUIRE(publishers.systems().at("Trackers").size() == TrackersFactory::s_nStations);
    CHECK(publishers.systems().at("Trackers").at("/SHiP/trackers/station_1").get() ==
          findChild(upstream, "/SHiP/trackers/station_1"));

    // A build without the Publishers leaves it alone.
    (void)TrackersDownstreamFactory(materials).build();
    CHECK(publishers.systems().at("Trackers").size() == TrackersFactory::s_nStations);
}
