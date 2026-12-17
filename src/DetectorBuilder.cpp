// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration
//
// The assembler. It contains NO subsystem names: every subsystem registers
// itself (see REGISTER_SUBSYSTEM in each subsystem's .cpp) and this file only
// iterates whatever registered. Each entry point calls linkSubsystems() only so
// that the subsystem libraries stay linked; see src/CMakeLists.txt.
#include "SHiP/geometry/DetectorBuilder.h"

// Layout.h is not used here: included so the library build runs the layout
// static_asserts against the descriptors the registry places from.
#include "LinkSubsystems.h"
#include "SHiP/geometry/Configurations.h"
#include "SHiP/geometry/Layout.h"
#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Placement.h"
#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoPhysVol.h>

#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>
namespace SHiP::geometry {
std::map<std::string, SubsystemInfo, std::less<>>& registry() {
    static std::map<std::string, SubsystemInfo, std::less<>> instance;
    return instance;
}

namespace {

using Registry = std::map<std::string, SubsystemInfo, std::less<>>;

// The one world (isWorld) subsystem. Two isWorld entries would otherwise be
// silently resolved to whichever comes first, so fail with the offending
// names instead.
const SubsystemInfo& findWorld(const Registry& reg) {
    std::optional<std::reference_wrapper<const SubsystemInfo>> world;
    for (const auto& [regName, info] : reg) {
        if (!info.desc.isWorld) {
            continue;
        }
        if (world) {
            throw std::runtime_error("More than one world (isWorld) subsystem registered: '" +
                                     std::string(world->get().desc.name) + "' and '" +
                                     std::string(info.desc.name) + "'.");
        }
        world = info;
    }
    if (!world) {
        throw std::runtime_error("No world (isWorld) subsystem is registered");
    }
    return *world;
}

// Throws if two of the named subsystems exclude each other. Placed together,
// two versions of one detector would overlap.
void requireNoAlternatives(std::span<const std::string_view> names) {
    for (auto it = names.begin(); it != names.end(); ++it) {
        const auto other = std::find_if(std::next(it), names.end(), [&it](std::string_view name) {
            return areAlternatives(*it, name);
        });
        if (other != names.end()) {
            throw std::invalid_argument("Subsystems '" + std::string(*it) + "' and '" +
                                        std::string(*other) +
                                        "' exclude each other: no configuration has both.");
        }
    }
}

// The selected non-world subsystems, ordered deterministically by (z, id),
// independent of registration order. Requested names are validated up front, so
// a typo fails clearly rather than silently producing a partial geometry.
std::vector<std::reference_wrapper<const SubsystemInfo>> selectPlaced(
    const Registry& reg, std::span<const std::string_view> only) {
    for (const auto name : only) {
        if (!reg.contains(name)) {
            throw UnknownSubsystem(name);
        }
    }
    std::vector<std::reference_wrapper<const SubsystemInfo>> placed;
    for (const auto& [regName, info] : reg) {
        if (info.desc.isWorld) {
            continue;
        }
        if (std::ranges::find(only, regName) != only.end()) {
            placed.emplace_back(info);
        }
    }
    std::ranges::sort(placed, [](const SubsystemInfo& a, const SubsystemInfo& b) {
        return std::tie(a.desc.z_mm, a.desc.id) < std::tie(b.desc.z_mm, b.desc.id);
    });
    return placed;
}

// The world with exactly the subsystems named in `only` placed in it.
GeoIntrusivePtr<GeoPhysVol> assembleSelection(Publishers& publishers,
                                              std::span<const std::string_view> only) {
    detail::linkSubsystems();
    const auto& reg = registry();
    // Validate before building anything. The world must also build a
    // GeoPhysVol (needed to hold child volumes), which is checked below.
    const auto placed = selectPlaced(reg, only);
    requireNoAlternatives(only);
    const SubsystemInfo& worldInfo = findWorld(reg);
    // Everything that can be checked without building has passed, so only now
    // define the materials and build. Volumes are published into `staged` and
    // reach the caller's publishers only once the whole world is built, so a
    // failed build leaves them unchanged. Whatever was built is freed with the
    // last GeoIntrusivePtr to it if anything throws.
    Materials materials;
    Publishers staged;
    const auto world = dynamic_pointer_cast<GeoPhysVol>(worldInfo.build(materials, staged));
    if (!world) {
        throw std::runtime_error("World subsystem '" + std::string(worldInfo.desc.name) +
                                 "' did not build a GeoPhysVol (needed to hold children).");
    }
    for (const SubsystemInfo& info : placed) {
        const SubsystemDescriptor& d = info.desc;
        const PVLink volume = info.build(materials, staged);
        if (!volume) {
            throw std::runtime_error("Subsystem '" + std::string(d.name) +
                                     "' built a null volume.");
        }
        placeChild(*world, volume, d.node, d.id, GeoTrf::Translate3D(d.x_mm, d.y_mm, d.z_mm));
    }
    publishers.merge(std::move(staged));
    return world;
}

}  // namespace

GeoIntrusivePtr<GeoPhysVol> assembleGeometry(Publishers& publishers,
                                             const SubsystemSelection& only) {
    // Nothing named: not every registered subsystem, since two versions of one
    // detector can be registered side by side, but the default configuration.
    return only.names().empty() ? assembleConfiguration(publishers, kDefaultConfiguration.name)
                                : assembleSelection(publishers, only.names());
}
GeoIntrusivePtr<GeoPhysVol> assembleGeometry(const SubsystemSelection& only) {
    Publishers discarded;
    return assembleGeometry(discarded, only);
}
GeoIntrusivePtr<GeoPhysVol> assembleConfiguration(Publishers& publishers, std::string_view name) {
    const Configuration* configuration = findConfiguration(name);
    if (configuration == nullptr) {
        throw std::invalid_argument("Unknown configuration: '" + std::string(name) + "'");
    }
    return assembleSelection(publishers, configuration->subsystems);
}
GeoIntrusivePtr<GeoPhysVol> assembleConfiguration(std::string_view name) {
    Publishers discarded;
    return assembleConfiguration(discarded, name);
}
PVLink buildSubsystem(std::string_view name, Publishers& publishers) {
    detail::linkSubsystems();
    const auto& reg = registry();
    const auto it = reg.find(name);
    if (it == reg.end()) {
        throw UnknownSubsystem(name);
    }
    const auto& [regName, info] = *it;
    Materials materials;
    // Published into `staged` first, as in assembleGeometry().
    Publishers staged;
    PVLink built = info.build(materials, staged);
    if (built) {
        publishers.merge(std::move(staged));
    }
    return built;
}
PVLink buildSubsystem(std::string_view name) {
    Publishers discarded;
    return buildSubsystem(name, discarded);
}
std::vector<std::string> subsystemNames() {
    detail::linkSubsystems();
    std::vector<std::string> names;
    for (const auto& [name, info] : registry()) {
        names.push_back(name);
    }
    return names;
}
// ── Backwards-compatible builder: unchanged interface, delegates to registry ──
DetectorBuilder::DetectorBuilder() = default;
DetectorBuilder::~DetectorBuilder() = default;
// A member, not static, to keep the interface its callers already use.
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
GeoIntrusivePtr<GeoPhysVol> DetectorBuilder::build() {
    return assembleGeometry();
}
}  // namespace SHiP::geometry
