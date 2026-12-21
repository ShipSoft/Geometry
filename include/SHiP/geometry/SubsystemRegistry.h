// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemDescriptor.h"

#include <GeoModelKernel/GeoPhysVol.h>  // complete GeoPhysVol/GeoVPhysVol for the macro's upcast

#include <concepts>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <map>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace SHiP::geometry {

class Materials;

/**
 * @brief A registered subsystem: its descriptor plus how to build it.
 *
 * One entry per subsystem in the global registry(). The callback builds the
 * subsystem in its own local frame; the descriptor says where that frame goes
 * in the world.
 */
struct SubsystemInfo {
    SubsystemDescriptor desc;  ///< name, tree node, id and placement
    /// Builds it in its local frame, publishing into the Publishers it is given.
    std::function<PVLink(Materials&, Publishers&)> build;
};

/**
 * @brief The global subsystem registry.
 *
 * A Meyers singleton, so it exists before any static registration runs. No
 * file names any subsystem; subsystems add themselves via REGISTER_SUBSYSTEM.
 *
 * Defined once in the ship_geometry library rather than inline here: each
 * subsystem is its own shared library, and an inline function's static would
 * only be one instance if every library exported it. Built with
 * -fvisibility-inlines-hidden, as conda-forge does, macOS keeps a private copy
 * in each library, so the subsystems registered into copies that
 * assembleGeometry() never saw.
 */
std::map<std::string, SubsystemInfo, std::less<>>& registry();

/**
 * @brief Add a subsystem to the registry.
 *
 * A duplicate name is a programming error (two subsystems declaring the same
 * descriptor name) and aborts with a diagnostic, rather than being silently
 * dropped by emplace(). This runs during static initialisation, before main()
 * and before any handler could catch it, so it reports to stderr and calls
 * std::abort() instead of throwing. That also keeps this header free of any
 * logging dependency, which would otherwise become public to every consumer.
 *
 * @param desc  The subsystem's self-description; desc.name must be unique.
 * @param build Callback building the subsystem in its own local frame and
 *              publishing into the Publishers it is passed.
 * @return Always true, so the call is usable as a static initialiser.
 */
inline bool registerSubsystem(const SubsystemDescriptor& desc,
                              std::function<PVLink(Materials&, Publishers&)> build) {
    const auto result =
        registry().emplace(desc.name, SubsystemInfo{.desc = desc, .build = std::move(build)});
    if (!result.second) {
        std::fprintf(stderr,
                     "SHiP::geometry: duplicate subsystem name '%s' registered; "
                     "each subsystem's descriptor() must return a unique name.\n",
                     desc.name);
        std::abort();
    }
    return true;
}

/**
 * @brief Thrown when a subsystem name is not in the registry.
 *
 * A distinct type so that callers can tell a mis-spelled name, for which the
 * list of subsystemNames() is useful advice, from a failure inside a build.
 */
class UnknownSubsystem : public std::runtime_error {
   public:
    /// @param name The name that was looked up.
    explicit UnknownSubsystem(std::string_view name)
        : std::runtime_error("Unknown subsystem: '" + std::string{name} + "'"), m_name(name) {}

    /// @return The name that was looked up.
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }

   private:
    std::string m_name;
};

namespace detail {

/// The registry's build callback for @p Factory (see REGISTER_SUBSYSTEM): calls
/// build(publishers) if the factory publishes, and build() otherwise. The
/// fresh volume the factory returns is owned from here on.
template <class Factory>
PVLink buildWith(Materials& materials, [[maybe_unused]] Publishers& publishers) {
    Factory factory(materials);
    if constexpr (requires { factory.build(publishers); }) {
        return PVLink{factory.build(publishers)};
    } else {
        return PVLink{factory.build()};
    }
}

}  // namespace detail

// ── Generic consumers — these name no subsystem ─────────────────────────────

/**
 * @brief The names of the subsystems to place, for assembleGeometry().
 *
 * Converts implicitly from a braced list of names or from any range whose
 * elements convert to std::string_view, such as a std::vector<std::string>.
 * It only views the names, so it must not outlive them; as a parameter that
 * is the case for the length of the call.
 */
class SubsystemSelection {
   public:
    /// No names: place the default configuration (Configurations.h).
    SubsystemSelection() = default;

    /// @param names The names, e.g. `{"Target", "Magnet"}`.
    SubsystemSelection(std::initializer_list<std::string_view> names) : m_names(names) {}

    /// @param names A range of names, e.g. a std::vector<std::string>. Each
    ///        element must have storage of its own that outlives the
    ///        selection, so a single-pass range (which may reuse one buffer,
    ///        like std::ranges::istream_view) and a range that makes each name
    ///        as a temporary std::string are rejected.
    template <std::ranges::forward_range R>
        requires std::convertible_to<std::ranges::range_reference_t<R>, std::string_view> &&
                 (std::is_lvalue_reference_v<std::ranges::range_reference_t<R>> ||
                  std::same_as<std::ranges::range_reference_t<R>, std::string_view>)
    // Implicit, so that callers can pass their own container of names.
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor,cppcoreguidelines-missing-std-forward)
    SubsystemSelection(R&& names) : m_names(std::from_range, names) {}

    /// The names, in the order given.
    [[nodiscard]] std::span<const std::string_view> names() const noexcept { return m_names; }

   private:
    std::vector<std::string_view> m_names;
};

/**
 * @brief Assemble the world plus a selection of registered subsystems.
 *
 * The world (the registered subsystem whose descriptor sets isWorld) is always
 * built. Every selected subsystem is placed into it at the translation its own
 * descriptor declares, in a deterministic order sorted by (z, id) so the result
 * does not depend on registration order.
 *
 * @param publishers Receives the volumes the subsystems publish.
 * @param only Subsystem names to place; an empty selection places the default
 *             configuration (Configurations.h), not everything registered:
 *             the registry can hold alternative versions of one detector.
 * @return The world physical volume, owning the placed subsystems. Keep the
 *         returned pointer (or another GeoIntrusivePtr to the world) for as
 *         long as the world is used: the world is freed with the last one.
 * @throws UnknownSubsystem if a name is not registered.
 * @throws std::invalid_argument if two of the subsystems exclude each other, see
 *         areAlternatives() in Configurations.h.
 * @throws std::runtime_error if no world is registered, if more than one is,
 *         or if a factory builds nothing.
 */
[[nodiscard]] GeoIntrusivePtr<GeoPhysVol> assembleGeometry(Publishers& publishers,
                                                           const SubsystemSelection& only = {});

/**
 * @brief As above, discarding whatever the subsystems publish.
 *
 * For building the geometry for simulation, where nothing reads the published
 * volumes.
 */
[[nodiscard]] GeoIntrusivePtr<GeoPhysVol> assembleGeometry(const SubsystemSelection& only = {});

/**
 * @brief Assemble one of the named configurations of Configurations.h.
 *
 * @param publishers Receives the volumes the subsystems publish.
 * @param name The configuration name, e.g. "hcal-ship-v1".
 * @return The world physical volume, owned as for assembleGeometry().
 * @throws std::invalid_argument if there is no such configuration.
 * @throws UnknownSubsystem if it lists a subsystem that is not registered.
 * @throws std::runtime_error as assembleGeometry().
 */
[[nodiscard]] GeoIntrusivePtr<GeoPhysVol> assembleConfiguration(Publishers& publishers,
                                                                std::string_view name);

/// @brief As above, discarding whatever the subsystems publish.
[[nodiscard]] GeoIntrusivePtr<GeoPhysVol> assembleConfiguration(std::string_view name);

/**
 * @brief Build a single subsystem on its own, in its local frame.
 *
 * No world is created and no placement is applied, so the result sits at the
 * origin rather than at its position in the detector.
 *
 * @param name The subsystem name, as returned by subsystemNames().
 * @param publishers Receives the volumes the subsystem publishes.
 * @return The subsystem's volume in its local frame, freed with the last
 *         GeoIntrusivePtr to it.
 * @throws UnknownSubsystem if the name is not registered.
 */
[[nodiscard]] PVLink buildSubsystem(std::string_view name, Publishers& publishers);

/// @brief As above, discarding whatever the subsystem publishes.
[[nodiscard]] PVLink buildSubsystem(std::string_view name);

/**
 * @brief The names of every registered subsystem, sorted.
 *
 * Includes the world, so the result is the full set of names accepted by
 * buildSubsystem() and assembleGeometry().
 *
 * @return Sorted subsystem names.
 */
std::vector<std::string> subsystemNames();

}  // namespace SHiP::geometry

/**
 * @brief Register a subsystem factory with the global registry.
 *
 * Placed once per subsystem in its own .cpp (inside namespace SHiP::geometry).
 * The factory must expose `static SubsystemDescriptor descriptor()` and be
 * constructible from `Materials&` with a `build()` returning a volume, either as
 * a GeoIntrusivePtr or as a fresh plain pointer that nothing else holds yet
 * (the registry takes ownership of it). A factory that publishes volumes
 * provides `build(Publishers&)` instead (or as well), and that is the one the
 * registry calls.
 *
 * It also defines `FACTORY_linkAnchor()`, an empty function. Nothing else
 * references the registration, so without it the linker would drop the
 * subsystem library (under --as-needed, or from a static archive) and the
 * initialiser would never run. src/CMakeLists.txt generates a call to the
 * anchor of every subsystem in SHIP_REGISTERED_SUBSYSTEMS, assuming the factory
 * of subsystem <Name> is called <Name>Factory.
 */
#define REGISTER_SUBSYSTEM(FACTORY)                                                         \
    namespace {                                                                             \
    [[maybe_unused]] const bool FACTORY##_registered = ::SHiP::geometry::registerSubsystem( \
        FACTORY::descriptor(), &::SHiP::geometry::detail::buildWith<FACTORY>);              \
    }                                                                                       \
    void FACTORY##_linkAnchor();                                                            \
    void FACTORY##_linkAnchor() {}
