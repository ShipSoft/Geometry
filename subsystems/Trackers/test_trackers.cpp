// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Trackers/TrackersFactory.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>

using Catch::Matchers::WithinAbs;
using SHiP::geometry::Materials;
using SHiP::geometry::TrackersFactory;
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

// Station sizes and positions are checked against the EDMS envelopes at
// compile time (Layout.h); this checks the factory builds what those
// constants describe.
TEST_CASE("TrackersStationsMatchConstants", "[trackers]") {
    Materials materials;
    TrackersFactory factory(materials);
    GeoPhysVol* tc = factory.build();
    REQUIRE(tc != nullptr);
    const std::array stationZ = {TrackersFactory::s_station1Z, TrackersFactory::s_station2Z,
                                 TrackersFactory::s_station3Z, TrackersFactory::s_station4Z};
    for (std::size_t s = 0; s < stationZ.size(); ++s) {
        const std::string name = "/SHiP/trackers/station_" + std::to_string(s + 1);
        INFO("station " << name);
        const auto index = findChildIndex(tc, name);
        REQUIRE(index.has_value());
        const GeoVPhysVol* station = &*tc->getChildVol(*index);
        const auto* box = dynamic_cast<const GeoBox*>(station->getLogVol()->getShape());
        REQUIRE(box != nullptr);
        CHECK(box->getXHalfLength() == gm(TrackersFactory::s_halfX));
        CHECK(box->getYHalfLength() == gm(TrackersFactory::s_halfY));
        CHECK(box->getZHalfLength() == gm(TrackersFactory::s_halfZ));
        CHECK(tc->getXToChildVol(*index).translation().z() ==
              gm(stationZ[s] - TrackersFactory::s_containerCentreZ));
    }
}

// The container holds all 4 stations.
TEST_CASE("TrackersHasFourStations", "[trackers]") {
    Materials materials;
    TrackersFactory factory(materials);
    GeoPhysVol* tc = factory.build();
    REQUIRE(tc != nullptr);
    for (int i = 1; i <= 4; ++i) {
        const std::string name = "/SHiP/trackers/station_" + std::to_string(i);
        INFO("missing station: " << name);
        CHECK(findChild(tc, name) != nullptr);
    }
}

// Each station holds 4 views, y, u, v, y, at the design positions along the
// beam and not rotated: the stereo tilt is applied per module.
TEST_CASE("TrackersStationHasViews", "[trackers]") {
    Materials materials;
    TrackersFactory factory(materials);
    GeoPhysVol* tc = factory.build();
    REQUIRE(tc != nullptr);
    const GeoVPhysVol* st1 = findChild(tc, "/SHiP/trackers/station_1");
    REQUIRE(st1 != nullptr);
    REQUIRE(st1->getNChildVols() == static_cast<unsigned>(TrackersFactory::s_nViews));
    for (int v = 0; v < TrackersFactory::s_nViews; ++v) {
        INFO("view " << v);
        const auto index =
            findChildIndex(st1, "/SHiP/trackers/station_1/view_" + std::to_string(v) + "/envelope");
        REQUIRE(index.has_value());
        const GeoTrf::Transform3D x = st1->getXToChildVol(index.value_or(0));
        CHECK(x.translation().z() == gm(TrackersFactory::s_viewZ.at(v)));
        CHECK(x.linear().isIdentity());
    }
}

// A view contains a frame plus two sub-layers of 19 modules of 16 straws.
TEST_CASE("TrackersViewHasFrameAndSubLayers", "[trackers]") {
    Materials materials;
    TrackersFactory factory(materials);
    GeoPhysVol* tc = factory.build();
    REQUIRE(tc != nullptr);
    const GeoVPhysVol* st1 = findChild(tc, "/SHiP/trackers/station_1");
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
    TrackersFactory factory(materials);
    GeoPhysVol* tc = factory.build();
    REQUIRE(tc != nullptr);
    const GeoVPhysVol* st1 = findChild(tc, "/SHiP/trackers/station_1");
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

// The inert TrackerMagnet marker is built where s_trackerMagnetZ puts it;
// Layout.h checks at compile time that this is in the gap between station 2
// and the spectrometer-magnet yoke.
TEST_CASE("TrackersHasTrackerMagnet", "[trackers]") {
    Materials materials;
    TrackersFactory factory(materials);
    GeoPhysVol* tc = factory.build();
    REQUIRE(tc != nullptr);
    const auto index = findChildIndex(tc, "/SHiP/trackers/tracker_magnet");
    INFO("tracker_magnet not found");
    REQUIRE(index.has_value());
    const GeoVPhysVol* tm = &*tc->getChildVol(*index);
    const auto* box = dynamic_cast<const GeoBox*>(tm->getLogVol()->getShape());
    REQUIRE(box != nullptr);
    CHECK(box->getZHalfLength() == gm(TrackersFactory::s_trackerMagnetHalfZ));
    CHECK(tc->getXToChildVol(*index).translation().z() ==
          gm(TrackersFactory::s_trackerMagnetZ - TrackersFactory::s_containerCentreZ));
}
