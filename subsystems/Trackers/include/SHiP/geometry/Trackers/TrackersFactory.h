// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemDescriptor.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoPhysVol.h>

#include <array>
#include <string>

namespace SHiP::geometry {

class Materials;

/**
 * @brief Factory for the Trackers (straw tube tracking stations) geometry.
 *
 * Builds 4 straw tracking stations for the SHiP spectrometer. Station
 * z-positions follow the GDML reference / subsystem_envelopes.csv:
 * - Station 1: Z 83.72-84.72 m → centre 84.22 m
 * - Station 2: Z 85.72-86.72 m → centre 86.22 m
 * - Station 3: Z 92.72-93.72 m → centre 93.22 m
 * - Station 4: Z 94.72-95.72 m → centre 95.22 m
 *   (integration layout 2026-2, EDMS 3287817 v2)
 * Station envelope (integration CAD model ST1967028_01, layout 2026-0.1):
 * half 2607 × 3480.5 × 500 mm, centred 120.5 mm above the beam axis.
 *
 * Each station envelope is filled with 4 stereo views. A view is a material
 * frame (FairShip-style hollow rectangle) enclosing a staggered double
 * sub-layer of straw tubes:
 * - Straw: 20 mm outer diameter, 4 m long, horizontal (along X).
 * - Wall:  30 µm Mylar; fill: Ar/CO₂ 70/30 by mass.
 * - View stereo angles about the beam axis Z: +2.3°, -2.3°, +2.3°, -2.3°.
 *
 * The spectrometer dipole between stations 2 and 3 is a separate subsystem
 * (see subsystems/Magnet) and is intentionally not described here.
 */
class TrackersFactory {
   public:
    explicit TrackersFactory(Materials& materials);
    ~TrackersFactory() = default;

    /**
     * @brief This subsystem's self-description (name, node, id, placement).
     *
     * The factory positions the four stations inside the container itself, so
     * the container is placed at its centre: the average of the station 1 and
     * station 4 centres, (84.22 + 95.22) / 2 m = 89.72 m. s_containerCentreZ is
     * a quantity of mm; gm() turns it into the raw-mm double that
     * SubsystemDescriptor uses.
     */
    static constexpr SubsystemDescriptor descriptor() {
        return {.name = "Trackers",
                .node = "/SHiP/trackers",
                .id = 5,
                .x_mm = 0.0,
                .y_mm = units::gm(s_stationYOffset),
                .z_mm = units::gm(s_containerCentreZ),
                .isWorld = false};
    }
    /**
     * @brief Build the Trackers geometry and publish the stations.
     *
     * Each station is published in @p publishers under its name
     * ("/SHiP/trackers/station_<n>"), in the "Trackers" system.
     *
     * @return The container volume holding all 4 stations.
     * @throws std::invalid_argument if a station key is already taken in
     *         @p publishers, which is then left unchanged.
     */
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build(Publishers& publishers);

    /**
     * @brief Build the Trackers geometry without publishing anything.
     * @return The container volume holding all 4 stations.
     */
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build();

    // ── Straw / view geometry constants ─────────────────────────────────

    static constexpr int s_nStations = 4;
    static constexpr int s_nViews = 4;      ///< stereo views per station
    static constexpr int s_nSubLayers = 2;  ///< staggered straw layers per view

    static constexpr auto s_strawRadius = 10.0 * units::mm;     ///< 1 cm radius (2 cm diam)
    static constexpr auto s_strawLength = 4000.0 * units::mm;   ///< 4 m, along X
    static constexpr auto s_wallThickness = 0.030 * units::mm;  ///< 30 µm Mylar wall

    /// Active aperture inside a view frame (X = straw length region, Y = pitch).
    static constexpr auto s_apertureX = 4000.0 * units::mm;
    static constexpr auto s_apertureY = 6000.0 * units::mm;

    /// Straws per sub-layer (aperture height / straw diameter).
    static constexpr int s_nStraws =
        static_cast<int>(units::ratio(s_apertureY / (2.0 * s_strawRadius)));

    static constexpr auto s_stereoAngleDeg = 2.3 * units::deg;  ///< |stereo angle| per view

    // View frame (FairShip-style hollow rectangle).
    static constexpr auto s_frameBarX = 100.0 * units::mm;  ///< frame bar width in X
    static constexpr auto s_frameBarY = 100.0 * units::mm;  ///< frame bar width in Y
    static constexpr auto s_frameHalfZ = 22.0 * units::mm;  ///< frame half-thickness in Z

    // ── Tracker magnet ──────────────────────────────────────────────────
    // An inert, air-filled marker volume named "TrackerMagnet", placed in
    // the clear gap between station 2 and the spectrometer-magnet yoke.
    //
    // NOTE: this is NOT a physically-scaled dipole. The spectrometer dipole
    // proper is the separate Magnet subsystem (iron yoke + coils) occupying
    // z = 87.22-92.22 m. The only free space inside the trackers container
    // and clear of that yoke is a ~0.5 m gap, so this marker is sized to fit
    // there. It exists so the tracker magnet has a named placeholder in the
    // geometry; simulation/field code can locate it by the name
    // "/SHiP/trackers/tracker_magnet".
    static constexpr auto s_trackerMagnetZ = 86970.0 * units::mm;    ///< centre
    static constexpr auto s_trackerMagnetHalfZ = 230.0 * units::mm;  ///< half-depth

    // ── Station envelope from the integration CAD model ST1967028_01 ────
    // Each station is 5.214 m wide and 1 m long; it stands on the ECN3
    // floor (3.36 m below the beam) and reaches 3.601 m above it, so the
    // box is centred s_stationYOffset above the beam axis. The container is
    // the station box itself, placed s_stationYOffset up (descriptor()), so
    // it stands on the floor too. The views inside the stations are shifted
    // back down by the same amount to stay centred on the beam.
    static constexpr auto s_halfX = 2607.0 * units::mm;
    static constexpr auto s_halfY = 3480.5 * units::mm;
    static constexpr auto s_halfZ = 500.0 * units::mm;
    static constexpr auto s_stationYOffset = 120.5 * units::mm;

    // Station Z positions (centres, from origin).
    static constexpr auto s_station1Z = 84220.0 * units::mm;  // 84.22 m
    static constexpr auto s_station2Z = 86220.0 * units::mm;  // 86.22 m
    static constexpr auto s_station3Z = 93220.0 * units::mm;  // 93.22 m
    static constexpr auto s_station4Z = 95220.0 * units::mm;  // 95.22 m

    // Container dimensions (spans all stations).
    static constexpr auto s_containerHalfZ = (s_station4Z - s_station1Z) / 2.0 + s_halfZ;
    static constexpr auto s_containerCentreZ = (s_station1Z + s_station4Z) / 2.0;

    static_assert(s_nStraws * 2.0 * s_strawRadius == s_apertureY,
                  "the aperture must hold a whole number of straws");
    static_assert(s_station1Z + s_halfZ <= s_station2Z - s_halfZ &&
                      s_station2Z + s_halfZ <= s_station3Z - s_halfZ &&
                      s_station3Z + s_halfZ <= s_station4Z - s_halfZ,
                  "tracker stations must be ordered along z without overlapping");

   private:
    Materials& m_materials;

    /// Frame material name in the central Materials catalogue.
    std::string m_frameMaterialName = "Aluminium";

    // ── Internal builders ───────────────────────────────────────────────

    /**
     * @brief Build one station envelope and place its 4 stereo views.
     * @param stationIndex 0-based station index (0..3).
     * @return The station envelope physical volume.
     */
    GeoIntrusivePtr<GeoFullPhysVol> buildStation(int stationIndex);

    /**
     * @brief Build one stereo view: a frame plus two staggered sub-layers.
     * @param stationIndex 0-based parent station index, used for unique names.
     * @param viewIndex    0-based view index within the station (0..3).
     * @return The (unrotated) view physical volume.
     */
    GeoIntrusivePtr<GeoPhysVol> buildView(int stationIndex, int viewIndex);

    /**
     * @brief Build the FairShip-style hollow-rectangle frame for one view.
     * @param stationIndex 0-based parent station index, used for unique names.
     * @param viewIndex    0-based view index within the station.
     */
    GeoIntrusivePtr<GeoPhysVol> buildFrame(int stationIndex, int viewIndex);

    /**
     * @brief Build one sub-layer of s_nStraws parallel straws.
     * @param stationIndex 0-based parent station index, used for unique names.
     * @param viewIndex    0-based parent view index.
     * @param shifted      true for the half-pitch-staggered sub-layer.
     */
    GeoIntrusivePtr<GeoPhysVol> buildSubLayer(int stationIndex, int viewIndex, bool shifted);

    /**
     * @brief Return the shared straw subtree: a Mylar wall cylinder with a gas
     *        core. Built once and reused, since every straw is identical; the
     *        sub-layers place it many times via GeoSerialTransformer.
     */
    GeoIntrusivePtr<GeoPhysVol> buildStraw();

    /// Lazily-built shared straw subtree (see buildStraw()).
    /// Owning, so that it outlives the trees built with it.
    GeoIntrusivePtr<GeoPhysVol> m_strawPhys;

    /**
     * @brief Build the inert TrackerMagnet marker volume (air-filled box).
     *
     * Placed in the gap between station 2 and the spectrometer-magnet yoke.
     * See the note on s_trackerMagnetZ for why this is a marker rather than
     * a physically-scaled dipole.
     */
    GeoIntrusivePtr<GeoPhysVol> buildTrackerMagnet();
};

}  // namespace SHiP::geometry
