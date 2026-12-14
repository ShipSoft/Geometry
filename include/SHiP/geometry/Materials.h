// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <GeoModelKernel/GeoElement.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoMaterial.h>

#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace SHiP::geometry {

/**
 * @brief Central material manager for the SHiP detector
 *
 * This class provides access to all materials and elements used in the SHiP detector geometry.
 * Materials are created once and shared across all subsystem factories.
 *
 * Every material and element is held by a GeoIntrusivePtr, so this object
 * keeps them alive, and each volume that uses one keeps its own reference.
 * Those that no volume uses are freed with this object.
 */
class Materials {
   public:
    Materials();
    ~Materials() = default;

    // Prevent copying and moving (materials should be shared)
    Materials(const Materials&) = delete;
    Materials& operator=(const Materials&) = delete;
    Materials(Materials&&) = delete;
    Materials& operator=(Materials&&) = delete;

    /**
     * @brief Get a material by name
     * @param name Material name (e.g., "Air", "Concrete", "Tungsten")
     * @return The material, or null if there is none of that name
     */
    [[nodiscard]] GeoIntrusivePtr<const GeoMaterial> getMaterial(std::string_view name) const;

    /**
     * @brief Get a material by name, throwing if not found
     * @param name Material name (e.g., "Air", "Concrete", "Tungsten")
     * @return The material (never null)
     * @throws std::runtime_error if material not found
     */
    [[nodiscard]] GeoIntrusivePtr<const GeoMaterial> requireMaterial(std::string_view name) const;

   private:
    void createElements();
    void createMaterials();

    std::map<std::string, GeoIntrusivePtr<const GeoElement>> m_elements;
    std::map<std::string, GeoIntrusivePtr<const GeoMaterial>, std::less<>> m_materials;
};

}  // namespace SHiP::geometry
