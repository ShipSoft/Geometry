// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoMaterial.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoVPhysVol.h>

#include <string>

namespace SHiP::geometry {

/// Place @p child under @p mother using the repo's standard tag sequence: a
/// name tag, an identifier tag, a transform, then the child node. This is the
/// idiom repeated throughout the subsystem factories and the top-level builder.
/// @p mother keeps a reference to @p child.
inline void placeChild(GeoVPhysVol& mother, const PVLink& child, const std::string& name, int id,
                       const GeoTrf::Transform3D& transform) {
    mother.add(make_intrusive<GeoNameTag>(name));
    mother.add(make_intrusive<GeoIdentifierTag>(id));
    mother.add(make_intrusive<GeoTransform>(transform));
    mother.add(child);
}

/// A physical volume around a new logical volume called @p name.
inline GeoIntrusivePtr<GeoPhysVol> makeVolume(const std::string& name,
                                              const GeoIntrusivePtr<const GeoShape>& shape,
                                              const GeoIntrusivePtr<const GeoMaterial>& material) {
    return make_intrusive<GeoPhysVol>(make_intrusive<GeoLogVol>(name, shape, material));
}

/// Places children under one mother with placeChild(), giving them
/// consecutive identifiers in placement order, starting at @p firstId. The
/// mother must outlive the Placer.
class Placer {
   public:
    explicit Placer(GeoVPhysVol& mother, int firstId = 0) : m_mother{&mother}, m_nextId{firstId} {}

    /// Place @p child as @p name.
    void place(const PVLink& child, const std::string& name, const GeoTrf::Transform3D& transform) {
        placeChild(*m_mother, child, name, m_nextId++, transform);
    }

    /// Place @p child under the name of its logical volume.
    void place(const PVLink& child, const GeoTrf::Transform3D& transform) {
        place(child, child->getLogVol()->getName(), transform);
    }

   private:
    GeoVPhysVol* m_mother;  ///< never null; a pointer so that a Placer can be assigned
    int m_nextId;
};

}  // namespace SHiP::geometry
