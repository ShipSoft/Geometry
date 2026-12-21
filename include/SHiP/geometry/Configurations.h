// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

/**
 * @brief The named detector configurations.
 *
 * One commit can hold several versions of a detector, so the commit hash alone
 * does not say which geometry was built. The hash and a configuration name
 * together do, because the names are defined here, in the same commit.
 *
 * Rules for this table:
 * - A name never changes meaning on purpose. A new version of a detector gets
 *   a new name (`...-v2`); the old entry stays, or is deleted for good.
 * - A deleted name goes into kRetiredConfigurations, so it is never reused.
 *   Its last commit can still rebuild it.
 * - Every configuration here is checked in Layout.h and built by the tests.
 */
namespace SHiP::geometry {

/// A complete detector: the subsystems placed in the world.
struct Configuration {
    std::string_view name;         ///< as given to `build_geometry --config`
    std::string_view description;  ///< one line for `--list-configs`
    /// Registry names of the subsystems; the world is always built.
    std::span<const std::string_view> subsystems;
};

namespace detail {
inline constexpr auto kHcalShipV1 = std::to_array<std::string_view>({
    "Target",
    "MuonShield",
    "NeutrinoDetector",
    "UpstreamTagger",
    "DecayVolume",
    "TrackersUpstream",
    "Magnet",
    "TrackersDownstream",
    "TimingDetector",
    "Calorimeter",
});

inline constexpr auto kHcalLhcbV1 = std::to_array<std::string_view>({
    "Target",
    "MuonShield",
    "NeutrinoDetector",
    "UpstreamTagger",
    "DecayVolume",
    "TrackersUpstream",
    "Magnet",
    "TrackersDownstream",
    "TimingDetector",
    "CalorimeterLhcb",
});
}  // namespace detail

/// Every configuration that can be built, the default first.
inline constexpr std::array kConfigurations{
    Configuration{.name = "hcal-ship-v1",
                  .description = "SplitCal ECAL with the SHiP iron/PVT HCAL",
                  .subsystems = detail::kHcalShipV1},
    Configuration{.name = "hcal-lhcb-v1",
                  .description = "SplitCal ECAL, absorbers, SPD, LHCb-type HCAL and PS",
                  .subsystems = detail::kHcalLhcbV1},
};

/// Names that were used once and must not be used again.
inline constexpr std::array<std::string_view, 0> kRetiredConfigurations{};

/// What is built when no configuration and no subsystem is named.
inline constexpr const Configuration& kDefaultConfiguration = kConfigurations.front();

/// The configuration called @p name, or nullptr if there is none.
[[nodiscard]] constexpr const Configuration* findConfiguration(std::string_view name) {
    for (const auto& configuration : kConfigurations) {
        if (configuration.name == name) {
            return &configuration;
        }
    }
    return nullptr;
}

/// Whether two subsystems exclude each other: both are used in configurations,
/// but never in the same one. They are then versions of one detector that stand
/// in the same place, or at least Layout.h has not checked them together.
[[nodiscard]] constexpr bool areAlternatives(std::string_view a, std::string_view b) {
    bool usesA = false;
    bool usesB = false;
    for (const auto& configuration : kConfigurations) {
        const auto& listed = configuration.subsystems;
        const bool hasA = std::ranges::find(listed, a) != listed.end();
        const bool hasB = std::ranges::find(listed, b) != listed.end();
        if (hasA && hasB) {
            return false;
        }
        usesA = usesA || hasA;
        usesB = usesB || hasB;
    }
    return usesA && usesB;
}

namespace detail {
[[nodiscard]] constexpr bool configurationNamesAreUnique() {
    for (const auto& configuration : kConfigurations) {
        // findConfiguration() returns the first match, so looking up a name
        // that is listed twice does not find the second entry.
        if (findConfiguration(configuration.name) != &configuration) {
            return false;
        }
        for (const auto& retired : kRetiredConfigurations) {
            if (configuration.name == retired) {
                return false;
            }
        }
    }
    return true;
}
}  // namespace detail

static_assert(detail::configurationNamesAreUnique(),
              "a configuration name is used twice, or is a retired one");

}  // namespace SHiP::geometry
