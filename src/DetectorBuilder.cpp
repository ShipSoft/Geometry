// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration
//
// The assembler. It contains NO subsystem names: every subsystem registers
// itself (see REGISTER_SUBSYSTEM in each subsystem's .cpp) and this file only
// iterates whatever registered. Each entry point calls linkSubsystems() only so
// that the subsystem libraries stay linked; see src/CMakeLists.txt.
#include "SHiP/geometry/DetectorBuilder.h"

// Not used here: included so the library build runs the layout static_asserts
// against the descriptors the registry places from.
#include "LinkSubsystems.h"
#include "SHiP/geometry/Layout.h"
#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Placement.h"
#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoPhysVol.h>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
namespace SHiP::geometry {
namespace {

using Registry = std::map<std::string, SubsystemInfo>;

// The one world (isWorld) subsystem. Two isWorld entries would otherwise be
// silently resolved to whichever comes first, so fail with the offending
// names instead.
const SubsystemInfo& findWorld(const Registry& reg) {
    const SubsystemInfo* world = nullptr;
    for (const auto& [regName, info] : reg) {
        if (!info.desc.isWorld) {
            continue;
        }
        if (world) {
            throw std::runtime_error("More than one world (isWorld) subsystem registered: '" +
                                     std::string(world->desc.name) + "' and '" +
                                     std::string(info.desc.name) + "'.");
        }
        world = &info;
    }
    if (!world) {
        throw std::runtime_error("No world (isWorld) subsystem is registered");
    }
    return *world;
}

// The selected non-world subsystems (all, if none requested), ordered
// deterministically by (z, id), independent of registration order. Requested
// names are validated up front, so a typo fails clearly rather than silently
// producing a partial geometry.
std::vector<const SubsystemInfo*> selectPlaced(const Registry& reg,
                                               const std::vector<std::string>& only) {
    for (const auto& name : only) {
        if (!reg.contains(name)) {
            throw UnknownSubsystem(name);
        }
    }
    std::vector<const SubsystemInfo*> placed;
    for (const auto& [regName, info] : reg) {
        if (info.desc.isWorld) {
            continue;
        }
        if (only.empty() || std::ranges::find(only, regName) != only.end()) {
            placed.push_back(&info);
        }
    }
    std::ranges::sort(placed, [](const SubsystemInfo* a, const SubsystemInfo* b) {
        if (a->desc.z_mm != b->desc.z_mm) {
            return a->desc.z_mm < b->desc.z_mm;
        }
        return a->desc.id < b->desc.id;
    });
    return placed;
}

}  // namespace

GeoPhysVol* assembleGeometry(Publishers& publishers, const std::vector<std::string>& only) {
    detail::linkSubsystems();
    const auto& reg = registry();
    // Validate before building anything. The world must also build a
    // GeoPhysVol (needed to hold child volumes), which is checked below.
    const std::vector<const SubsystemInfo*> placed = selectPlaced(reg, only);
    const SubsystemInfo& worldInfo = findWorld(reg);
    // Everything that can be checked without building has passed, so only now
    // define the materials and build. Volumes are published into `staged` and
    // reach the caller's publishers only once the whole world is built, so a
    // failure never leaves the caller with pointers into the freed world.
    Materials materials;
    Publishers staged;
    GeoVPhysVol* built = worldInfo.build(materials, staged);
    auto* world = dynamic_cast<GeoPhysVol*>(built);
    if (!world) {
        // unref() on a fresh volume (refcount 0) deletes it.
        if (built) {
            built->unref();
        }
        throw std::runtime_error("World subsystem '" + std::string(worldInfo.desc.name) +
                                 "' did not build a GeoPhysVol (needed to hold children).");
    }
    try {
        for (const SubsystemInfo* info : placed) {
            const SubsystemDescriptor& d = info->desc;
            GeoVPhysVol* volume = info->build(materials, staged);
            if (!volume) {
                throw std::runtime_error("Subsystem '" + std::string(d.name) +
                                         "' built a null volume.");
            }
            placeChild(world, volume, d.node, d.id, GeoTrf::Translate3D(d.x_mm, d.y_mm, d.z_mm));
        }
        publishers.merge(std::move(staged));
    } catch (...) {
        // Nobody holds the world yet, so this deletes it with everything
        // placed so far.
        world->unref();
        throw;
    }
    return world;
}
GeoPhysVol* assembleGeometry(const std::vector<std::string>& only) {
    Publishers discarded;
    return assembleGeometry(discarded, only);
}
GeoVPhysVol* buildSubsystem(const std::string& name, Publishers& publishers) {
    detail::linkSubsystems();
    auto& reg = registry();
    const auto it = reg.find(name);
    if (it == reg.end()) {
        throw UnknownSubsystem(name);
    }
    Materials materials;
    // Published into `staged` first, as in assembleGeometry().
    Publishers staged;
    GeoVPhysVol* built = it->second.build(materials, staged);
    if (built) {
        try {
            publishers.merge(std::move(staged));
        } catch (...) {
            // Nobody holds the volume yet, so this deletes it.
            built->unref();
            throw;
        }
    }
    return built;
}
GeoVPhysVol* buildSubsystem(const std::string& name) {
    Publishers discarded;
    return buildSubsystem(name, discarded);
}
std::vector<std::string> subsystemNames() {
    detail::linkSubsystems();
    std::vector<std::string> names;
    for (const auto& entry : registry()) {
        names.push_back(entry.first);
    }
    return names;
}
// ── Backwards-compatible builder: unchanged interface, delegates to registry ──
DetectorBuilder::DetectorBuilder() = default;
DetectorBuilder::~DetectorBuilder() = default;
GeoPhysVol* DetectorBuilder::build() {
    return assembleGeometry();
}
}  // namespace SHiP::geometry
