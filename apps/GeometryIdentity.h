// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <string>

/**
 * @brief Records in a geometry database which geometry it holds.
 *
 * The table SHiPGeometryIdentity has the columns `key` and `value` and these
 * rows:
 *
 * | key             | value                                                  |
 * |-----------------|--------------------------------------------------------|
 * | `id`            | short form, e.g. `6fcbc802d738/hcal-ship-v1`           |
 * | `commit`        | full commit hash, or `unknown`                         |
 * | `modified`      | `yes`, `no` or `unknown`: uncommitted changes          |
 * | `configuration` | configuration name, `custom` or `standalone`           |
 * | `subsystems`    | what was asked for, comma separated                    |
 * | `version`       | version of the package                                 |
 *
 * GeoModel reads its own tables by name and does not look at this one.
 */
namespace SHiP::geometry::identity {

/// The `configuration` of a selection of subsystems, placed in the world.
inline constexpr const char* kCustom = "custom";

/// The `configuration` of one subsystem on its own, in its local frame.
inline constexpr const char* kStandalone = "standalone";

/**
 * @brief The short form: `<commit>[-modified]/<configuration>`.
 * @param configuration Configuration name, kCustom or kStandalone.
 */
[[nodiscard]] std::string shortId(const std::string& configuration);

/**
 * @brief Add the identity table to a finished geometry database.
 *
 * Call it after GeoModel has closed the file.
 *
 * @param dbFile        The database to add it to.
 * @param configuration Configuration name, kCustom or kStandalone.
 * @param subsystems    What was built, comma separated.
 * @throws std::runtime_error if the database cannot be written.
 */
void write(const std::string& dbFile, const std::string& configuration,
           const std::string& subsystems);

}  // namespace SHiP::geometry::identity
