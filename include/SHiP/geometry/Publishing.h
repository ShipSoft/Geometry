// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <GeoModelKernel/GeoPublisher.h>
#include <GeoModelKernel/GeoVFullPhysVol.h>

#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>

namespace SHiP::geometry {

/**
 * @brief Full physical volumes that subsystems publish, one GeoPublisher per
 * system.
 *
 * Publishing gives a volume a stable key that readers can look up without
 * walking the tree. build_geometry passes one Publishers to the build and then
 * writes it into the .db next to the tree (see WritePublished.h), as GeoModel's
 * PublishedFullPhysVols_<system> tables, where ACTS's GeoModel plugin finds
 * them (GeoModelTree::VolumePublisher).
 *
 * The publishers are ordered by system name so that the tables are written in
 * the same order every time.
 */
class Publishers {
   public:
    Publishers() = default;
    Publishers(const Publishers&) = delete;
    Publishers& operator=(const Publishers&) = delete;
    Publishers(Publishers&&) = default;
    Publishers& operator=(Publishers&&) = default;
    ~Publishers() = default;

    /**
     * @brief Publish @p volume under @p key in @p system.
     *
     * The volume is not owned: it must stay alive, normally by being placed in
     * the geometry tree, for as long as this object is read. Throws (from
     * GeoPublisher, GeoModel >= 6.31) if @p key is already taken by another
     * volume; publishing the same volume under the same key again is a no-op.
     */
    void publish(std::string_view system, std::string_view key, GeoVFullPhysVol& volume) {
        this->system(system).publishNode(&volume, std::string{key});
    }

    /**
     * @brief Move everything published in @p staged into this object.
     *
     * Either every volume in @p staged is added or, if one of its keys is
     * already taken here by another volume, nothing is and this throws
     * std::invalid_argument. Builders publish into a fresh Publishers and
     * merge it once the build has succeeded, so a failed build leaves the
     * caller's publishers as they were, with no pointers into a freed tree.
     */
    void merge(Publishers&& staged) {
        // Check every key first, so that a conflict changes nothing.
        for (const auto& [name, publisher] : staged.m_publishers) {
            const auto existing = m_publishers.find(name);
            if (existing == m_publishers.end()) {
                continue;
            }
            const auto taken = existing->second.getPublishedFPV();
            for (const auto& [key, volume] : publisher.getPublishedFPV()) {
                const auto found = taken.find(key);
                if (found != taken.end() && found->second != volume) {
                    throw std::invalid_argument("A different volume is already published in '" +
                                                name + "' under this key");
                }
            }
        }
        for (const auto& [name, publisher] : staged.m_publishers) {
            GeoPublisher& target = system(name);
            for (const auto& [key, volume] : publisher.getPublishedFPV()) {
                target.publishNode(volume, key);
            }
        }
        staged.m_publishers.clear();
    }

    /// The publisher for @p name, created on first use.
    GeoPublisher& system(std::string_view name) {
        auto [it, inserted] = m_publishers.try_emplace(std::string{name});
        if (inserted) {
            it->second.setName(it->first);
        }
        return it->second;
    }

    /// The publishers, keyed and ordered by system name.
    [[nodiscard]] const std::map<std::string, GeoPublisher, std::less<>>& systems() const noexcept {
        return m_publishers;
    }
    /// @copydoc systems() const
    [[nodiscard]] std::map<std::string, GeoPublisher, std::less<>>& systems() noexcept {
        return m_publishers;
    }

   private:
    // Node-based, so a GeoPublisher stays where it is as systems are added.
    std::map<std::string, GeoPublisher, std::less<>> m_publishers;
};

}  // namespace SHiP::geometry
