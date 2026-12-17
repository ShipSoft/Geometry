// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/UpstreamTagger/UpstreamTaggerFactory.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoVFullPhysVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>
#include <GeoModelKernel/GeoVolumeCursor.h>

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>
#include <string_view>

using SHiP::geometry::Materials;

// UpstreamTagger container must be a GeoVFullPhysVol (sensitive tree-top)
TEST_CASE("UBTHasSensitiveVolume", "[upstreamtagger]") {
    Materials materials;
    SHiP::geometry::UpstreamTaggerFactory factory(materials);
    const auto ubt = factory.build();
    REQUIRE(ubt != nullptr);
    CHECK(dynamic_cast<const GeoVFullPhysVol*>(ubt.get()) != nullptr);
}

// The tile plane is built from seven abutting tile regions.
TEST_CASE("UBTHasSevenRegions", "[upstreamtagger]") {
    Materials materials;
    SHiP::geometry::UpstreamTaggerFactory factory(materials);
    const auto ubt = factory.build();
    REQUIRE(ubt != nullptr);
    CHECK(ubt->getNChildVols() == 7u);  // NOLINT(readability/check)
}

// Every region is fully tiled; the totals are fixed by the region geometry:
//   fine blocks  2 × (20×20)      =   800
//   coarse central  30×10          =   300
//   coarse bands 2 × (50×75)       =  7500
//   extensions   2 × (60×320)      = 38400
//                                   ------
//                                    47000 tiles
TEST_CASE("UBTTileCount", "[upstreamtagger]") {
    Materials materials;
    SHiP::geometry::UpstreamTaggerFactory factory(materials);
    const auto ubt = factory.build();
    REQUIRE(ubt != nullptr);

    unsigned int totalTiles = 0;
    for (unsigned int i = 0; i < ubt->getNChildVols(); ++i) {
        totalTiles += ubt->getChildVol(i)->getNChildVols();
    }
    CHECK(totalTiles == 47000u);  // NOLINT(readability/check)
}

// Every tile sits on its region's grid, with copy number
// tileCopyNumber(region, ix·nY + iy). The expected grids are written out here
// rather than read from the built geometry, so that a changed region or tile
// size fails the test; and building the grid differently (one placement per
// tile or one serial transformer per region) cannot move or renumber a tile.
TEST_CASE("UBTTileGridAndCopyNumbers", "[upstreamtagger]") {
    using SHiP::geometry::UpstreamTaggerFactory;
    struct Expected {
        std::string_view name;
        double pitch;  // mm
        unsigned nX, nY;
    };
    // The README's region table, in placement order.
    constexpr std::array kExpected = std::to_array<Expected>({
        {.name = "/SHiP/upstream_tagger/fine_left", .pitch = 20.0, .nX = 20, .nY = 20},
        {.name = "/SHiP/upstream_tagger/fine_right", .pitch = 20.0, .nX = 20, .nY = 20},
        {.name = "/SHiP/upstream_tagger/coarse_central", .pitch = 40.0, .nX = 30, .nY = 10},
        {.name = "/SHiP/upstream_tagger/coarse_top", .pitch = 40.0, .nX = 50, .nY = 75},
        {.name = "/SHiP/upstream_tagger/coarse_bottom", .pitch = 40.0, .nX = 50, .nY = 75},
        {.name = "/SHiP/upstream_tagger/ext_left", .pitch = 20.0, .nX = 60, .nY = 320},
        {.name = "/SHiP/upstream_tagger/ext_right", .pitch = 20.0, .nX = 60, .nY = 320},
    });

    Materials materials;
    UpstreamTaggerFactory factory(materials);
    const auto ubt = factory.build();
    REQUIRE(ubt);
    REQUIRE(ubt->getNChildVols() == kExpected.size());

    constexpr double kTol = 1e-9;  // mm
    std::set<const GeoVPhysVol*> tileVolumes;
    for (unsigned int r = 0; r < ubt->getNChildVols(); ++r) {
        const auto& expected = kExpected.at(r);
        INFO("region " << expected.name);
        CHECK(ubt->getNameOfChildVol(r) == expected.name);
        CHECK(ubt->getIdOfChildVol(r).value_or(-1) == static_cast<int>(r));
        const PVConstLink env = ubt->getChildVol(r);
        REQUIRE(env->getNChildVols() == expected.nX * expected.nY);
        const auto* tileBox =
            dynamic_cast<const GeoBox*>(env->getChildVol(0)->getLogVol()->getShape());
        REQUIRE(tileBox != nullptr);
        CHECK(2.0 * tileBox->getXHalfLength() == expected.pitch);
        CHECK(2.0 * tileBox->getYHalfLength() == expected.pitch);
        tileVolumes.insert(env->getChildVol(0).get());

        const unsigned nX = expected.nX;
        const unsigned nY = expected.nY;
        const double pitch = expected.pitch;
        const double x0 = -0.5 * (nX - 1) * pitch;
        const double y0 = -0.5 * (nY - 1) * pitch;
        // A cursor walks the children once; getXToChildVol(k) would rescan
        // them for every k.
        unsigned int k = 0;
        for (GeoVolumeCursor tile(env); !tile.atEnd(); tile.next(), ++k) {
            const unsigned ix = k / nY;
            const unsigned iy = k % nY;
            const GeoTrf::Vector3D t = tile.getTransform().translation();
            const int id = tile.getId().value_or(-1);
            if (std::abs(t.x() - (x0 + (ix * pitch))) > kTol ||
                std::abs(t.y() - (y0 + (iy * pitch))) > kTol || std::abs(t.z()) > kTol ||
                id != UpstreamTaggerFactory::tileCopyNumber(static_cast<int>(r),
                                                            static_cast<int>(k)) ||
                UpstreamTaggerFactory::regionOfTileCopyNumber(id) != static_cast<int>(r) ||
                UpstreamTaggerFactory::tileOfTileCopyNumber(id) != static_cast<int>(k)) {
                FAIL(env->getLogVol()->getName() << " tile " << k << " at (" << t.x() << ", "
                                                 << t.y() << ", " << t.z() << "), id " << id);
            }
        }
        CHECK(k == nX * nY);
    }
    // One tile volume per granularity, shared by all regions of it.
    CHECK(tileVolumes.size() == 2);
}
