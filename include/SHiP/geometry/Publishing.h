// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoVFullPhysVol.h>

#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace SHiP::geometry {

/**
 * @brief Full physical volumes that subsystems publish, by system and key.
 *
 * Publishing gives a volume a stable key that readers can look up without
 * walking the tree. build_geometry passes one Publishers to the build and then
 * writes it into the .db next to the tree (see WritePublished.h), as GeoModel's
 * PublishedFullPhysVols_<system> tables, where ACTS's GeoModel plugin finds
 * them (GeoModelTree::VolumePublisher).
 *
 * Each published volume is held by a GeoIntrusivePtr, so it stays alive for
 * as long as this object does, whatever happens to the tree it was placed in.
 *
 * Systems and keys are kept in std::map so that they are always written in
 * the same (sorted) order.
 */
class Publishers {
   public:
    /// A published volume; holding one keeps the volume alive.
    using Volume = GeoIntrusivePtr<GeoVFullPhysVol>;
    /// The volumes of one system, by key.
    using System = std::map<std::string, Volume>;

    /**
     * @brief Publish @p volume under @p key in @p system.
     *
     * Publishing the same volume under the same key again is a no-op.
     *
     * @throws std::invalid_argument if @p volume is null, or if @p key is
     *         already taken in @p system by another volume. Nothing is
     *         changed in either case.
     */
    void publish(std::string_view system, std::string_view key, Volume volume) {
        add(m_systems, system, key, std::move(volume));
    }

    /**
     * @brief Add everything published in @p staged to this object.
     *
     * Either every volume in @p staged is added or, if one of its keys is
     * already taken here by another volume, nothing is and this throws
     * std::invalid_argument. Builders publish into a fresh Publishers and
     * merge it once the build has succeeded, so a failed build leaves the
     * caller's publishers as they were.
     */
    void merge(Publishers staged) {
        // Merged into a copy (copying only adds references), which replaces
        // ours once every volume has been added.
        auto merged = m_systems;
        for (auto& [system, volumes] : staged.m_systems) {
            for (auto& [key, volume] : volumes) {
                add(merged, system, key, std::move(volume));
            }
        }
        m_systems = std::move(merged);
    }

    /// The published volumes, by system name and then by key.
    [[nodiscard]] const std::map<std::string, System>& systems() const noexcept {
        return m_systems;
    }

   private:
    static void add(std::map<std::string, System>& systems, std::string_view system,
                    std::string_view key, Volume volume) {
        if (!volume) {
            throw std::invalid_argument("Cannot publish a null volume in '" + std::string{system} +
                                        "' under '" + std::string{key} + "'");
        }
        auto& volumes = systems[std::string{system}];
        const auto [it, inserted] = volumes.try_emplace(std::string{key}, volume);
        const auto& [existingKey, existing] = *it;
        if (!inserted && existing != volume) {
            throw std::invalid_argument("A different volume is already published in '" +
                                        std::string{system} + "' under '" + existingKey + "'");
        }
    }

    std::map<std::string, System> m_systems;
};

}  // namespace SHiP::geometry
