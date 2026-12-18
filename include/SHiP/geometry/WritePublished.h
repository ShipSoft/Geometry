// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Publishing.h"

#include <GeoModelKernel/GeoPublisher.h>
#include <GeoModelWrite/WriteGeoModel.h>

#include <deque>
#include <vector>

namespace SHiP::geometry {

/**
 * @brief Finish writing a .db: save the tree that @p writer has visited, with
 * every system in @p publishers, in system-name order.
 *
 * Kept apart from Publishing.h because subsystems, which include that, do not
 * link GeoModelWrite.
 */
inline void savePublished(GeoModelIO::WriteGeoModel& writer, const Publishers& publishers) {
    // One GeoPublisher per system, in a deque so that each stays where it is
    // as the next is added. They hold plain pointers to the volumes, which
    // @p publishers keeps alive; all of them live only for this call.
    std::deque<GeoPublisher> systems;
    // WriteGeoModel::saveToDB takes the publishers as plain pointers.
    std::vector<GeoPublisher*> stores;
    for (const auto& [name, volumes] : publishers.systems()) {
        GeoPublisher& publisher = systems.emplace_back();
        publisher.setName(name);
        for (const auto& [key, volume] : volumes) {
            publisher.publishNode(volume.get(), key);
        }
        stores.push_back(&publisher);
    }
    writer.saveToDB(stores);
}

}  // namespace SHiP::geometry
