// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Publishing.h"

#include <GeoModelKernel/GeoPublisher.h>
#include <GeoModelWrite/WriteGeoModel.h>

#include <vector>

namespace SHiP::geometry {

/**
 * @brief Finish writing a .db: save the tree that @p writer has visited, with
 * every publisher in @p publishers, in system-name order.
 *
 * Kept apart from Publishing.h because subsystems, which include that, do not
 * link GeoModelWrite.
 */
inline void savePublished(GeoModelIO::WriteGeoModel& writer, Publishers& publishers) {
    // WriteGeoModel::saveToDB takes the publishers as a vector of raw pointers.
    // They are non-owning views into @p publishers, used only during this call.
    std::vector<GeoPublisher*> stores;
    stores.reserve(publishers.systems().size());
    for (auto& [name, publisher] : publishers.systems()) {
        stores.push_back(&publisher);
    }
    writer.saveToDB(stores);
}

}  // namespace SHiP::geometry
