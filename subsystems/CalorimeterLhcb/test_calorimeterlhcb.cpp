// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbChannels.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbConstants.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbFactory.h"
#include "SHiP/geometry/Materials.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <unordered_set>

namespace cl = SHiP::geometry::calo_lhcb;
namespace calo = SHiP::geometry::calo;
using SHiP::geometry::CalorimeterLhcbFactory;
using SHiP::geometry::Materials;
using SHiP::geometry::units::gm;

namespace {

// The calorimeter, built once and shared by the tests: they only read it.
const GeoPhysVol& calorimeter() {
    static Materials materials;
    static const GeoIntrusivePtr<GeoPhysVol> volume{CalorimeterLhcbFactory(materials).build()};
    return *volume;
}

// What a walk over every sensitive volume finds. Problems are collected rather
// than CHECKed one by one, as there are about 260,000 volumes.
struct Findings {
    std::map<cl::Element, std::size_t> count;
    std::unordered_set<int> ids;
    std::size_t problems = 0;
    std::string firstProblem;

    void problem(const std::string& what, int id) {
        if (problems++ == 0) {
            firstProblem = what + ", id " + std::to_string(id);
        }
    }
};

// Where CalorimeterLhcbChannels.h says the element with this id is.
cl::Point expectedCentre(int id) {
    switch (cl::elementOf(id)) {
        case cl::Element::EcalBar:
            return cl::centre(cl::ecalBar(id));
        case cl::Element::EcalFibre:
            return cl::centre(cl::ecalFibre(id));
        case cl::Element::SpdPad:
            return cl::spdCentre(cl::pad(id));
        case cl::Element::HcalTile:
            return cl::centre(cl::hcalTile(id));
        case cl::Element::PsPad:
            return cl::psCentre(cl::pad(id));
    }
    return {};
}

// Checks one sensitive volume: its id is new, and it is where the id says.
void checkSensitive(const GeoVPhysVol& volume, const GeoTrf::Transform3D& toWorld, int id,
                    Findings& findings) {
    if (id < 0) {
        findings.problem(volume.getLogVol()->getName() + " has no id", id);
        return;
    }
    ++findings.count[cl::elementOf(id)];
    if (!findings.ids.insert(id).second) {
        findings.problem("id given twice", id);
    }
    const cl::Point expected = expectedCentre(id);
    const GeoTrf::Vector3D found = toWorld.translation();
    constexpr double kTolerance = 1e-6;  // mm
    if (std::abs(found.x() - gm(expected.x)) > kTolerance ||
        std::abs(found.y() - gm(expected.y)) > kTolerance ||
        std::abs(found.z() - gm(expected.z)) > kTolerance) {
        findings.problem("not at the position its id gives", id);
    }

    // The long side of a bar, and the axis of a fibre, point along X or Y.
    if (cl::elementOf(id) == cl::Element::EcalBar) {
        const auto layer = static_cast<std::size_t>(cl::ecalBar(id).layer);
        const bool alongX = cl::runsAlongX(cl::kEcalReadout.at(layer).code);
        const auto* box = dynamic_cast<const GeoBox*>(volume.getLogVol()->getShape());
        if (box == nullptr || (box->getXHalfLength() > box->getYHalfLength()) != alongX) {
            findings.problem("bar in the wrong direction", id);
        }
    } else if (cl::elementOf(id) == cl::Element::EcalFibre) {
        const auto layer = static_cast<std::size_t>(cl::ecalFibre(id).layer);
        const bool alongX = cl::runsAlongX(cl::kEcalReadout.at(layer).code);
        // The z axis of the fibre's own frame, in the world.
        const GeoTrf::Vector3D axis = toWorld.linear() * GeoTrf::Vector3D(0.0, 0.0, 1.0);
        if (std::abs(alongX ? axis.x() : axis.y()) < 1.0 - 1e-9) {
            findings.problem("fibre in the wrong direction", id);
        }
    }
}

// Visits every sensitive volume below `mother`. The names and the level that
// carries the id are those of the sensitive_volumes in the README: the bar or
// pad itself, and the mother of the tile or fibre core.
void walk(const GeoVPhysVol& mother, const GeoTrf::Transform3D& toWorld, int motherId,
          Findings& findings) {
    const std::string base = "/SHiP/calorimeter_lhcb";
    for (unsigned int i = 0; i < mother.getNChildVols(); ++i) {
        const PVConstLink child = mother.getChildVol(i);
        const GeoTrf::Transform3D childToWorld = toWorld * mother.getXToChildVol(i);
        const int id = mother.getIdOfChildVol(i).value_or(-1);
        const std::string& name = child->getLogVol()->getName();
        if (name.starts_with(base + "/bar") || name.starts_with(base + "/pad")) {
            checkSensitive(*child, childToWorld, id, findings);
        } else if (name.starts_with(base + "/tile") || name.starts_with(base + "/fibre_core")) {
            checkSensitive(*child, childToWorld, motherId, findings);
        }
        walk(*child, childToWorld, id, findings);
    }
}

// The log volumes below `mother`, by name. A shared volume is visited once.
struct LogVolsByName {
    std::map<std::string, std::set<const GeoLogVol*>> byName;
    std::set<const GeoVPhysVol*> visited;

    void collect(const GeoVPhysVol& mother) {
        for (unsigned int i = 0; i < mother.getNChildVols(); ++i) {
            const PVConstLink child = mother.getChildVol(i);
            if (visited.insert(&*child).second) {
                byName[child->getLogVol()->getName()].insert(child->getLogVol());
                collect(*child);
            }
        }
    }
};

}  // namespace

TEST_CASE("CalorimeterLhcbContainer", "[calorimeterlhcb]") {
    const auto* box = dynamic_cast<const GeoBox*>(calorimeter().getLogVol()->getShape());
    REQUIRE(box != nullptr);
    CHECK(box->getXHalfLength() == gm(cl::kContainerHalfX));
    CHECK(box->getYHalfLength() == gm(cl::kContainerHalfY));
    CHECK(box->getZHalfLength() == gm(cl::kContainerHalfZ));
    // The ECAL modules, then lead, iron, SPD, HCAL, iron and PS.
    CHECK(calorimeter().getNChildVols() == (calo::kModuleNX * calo::kModuleNY) + 6u);
}

TEST_CASE("CalorimeterLhcbSensitiveVolumes", "[calorimeterlhcb]") {
    const GeoTrf::Translate3D toWorld(0.0, 0.0, CalorimeterLhcbFactory::descriptor().z_mm);
    Findings findings;
    walk(calorimeter(), toWorld, -1, findings);

    INFO(findings.problems << " problems, the first: " << findings.firstProblem);
    CHECK(findings.problems == 0u);

    // 20 wide and 20 thin bar layers and 6 HPLs in each of the 6 modules.
    CHECK(findings.count[cl::Element::EcalBar] == 6u * 20u * (36u + 216u));
    CHECK(findings.count[cl::Element::EcalFibre] == 6u * 6u * 5398u);
    CHECK(findings.count[cl::Element::SpdPad] == 40u * 52u);
    CHECK(findings.count[cl::Element::HcalTile] == 16u * 24u * 26u * 3u);
    CHECK(findings.count[cl::Element::PsPad] == 40u * 52u);
}

// Two log volumes with one name become two Geant4 logical volumes that GDML
// export has to rename. Volumes that are the same are shared instead.
TEST_CASE("CalorimeterLhcbLogVolNamesAreUnique", "[calorimeterlhcb]") {
    LogVolsByName found;
    found.collect(calorimeter());
    for (const auto& [name, logVols] : found.byName) {
        INFO(name);
        CHECK(logVols.size() == 1u);
    }
}
