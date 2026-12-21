// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemDescriptor.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoPhysVol.h>

#include <array>
#include <string>
#include <string_view>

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
 * Each station envelope holds 4 views, y, u, v, y, following the DSST design
 * (CERN-SPSC-2026-035, EDMS 3296526). A view is a material frame
 * (FairShip-style hollow rectangle) enclosing a staggered double sub-layer of
 * straw tubes, built from modules of 16 straws:
 * - Straw: 20 mm outer diameter, 4 m long, horizontal (along X).
 * - Wall:  30 µm Mylar; fill: Ar/CO₂ 70/30 by mass.
 * - Sub-layer: 19 modules, 304 straws.
 * - y views: modules horizontal, stacked 320 mm apart.
 * - u, v views: each module tilted by ±atan(32/400) = ±4.57° about the beam
 *   axis (one module height over the straw length) and stacked as a
 *   staircase, 321 mm apart vertically.
 *
 * The spectrometer dipole between stations 2 and 3 is a separate subsystem
 * (see subsystems/Magnet) and is intentionally not described here. The stations
 * therefore come in two containers, one on each side of it, each a registered
 * subsystem of its own: TrackersUpstreamFactory and TrackersDownstreamFactory.
 * One container around all four would overlap the magnet, and Geant4 would then
 * look up particles in the magnet gap in the trackers instead of the magnet.
 *
 * This class holds the dimensions and the builders that the two share.
 */
class TrackersFactory {
   public:
    // ── Straw / view geometry constants ─────────────────────────────────

    static constexpr int s_nStations = 4;
    static constexpr int s_nViews = 4;      ///< views per station: y, u, v, y
    static constexpr int s_nSubLayers = 2;  ///< staggered straw layers per view

    static constexpr auto s_strawRadius = 10.0 * units::mm;     ///< 1 cm radius (2 cm diam)
    static constexpr auto s_strawLength = 4000.0 * units::mm;   ///< 4 m, along X
    static constexpr auto s_wallThickness = 0.030 * units::mm;  ///< 30 µm Mylar wall

    static constexpr int s_strawsPerModule = 16;     ///< straws per module and sub-layer
    static constexpr int s_modulesPerSubLayer = 19;  ///< modules stacked in Y per sub-layer
    static constexpr int s_nStraws = s_strawsPerModule * s_modulesPerSubLayer;  ///< 304

    /// Copy number of a straw's wall, unique across the subsystem: 0..9727.
    /// All indices count from 0.
    static constexpr int strawCopyNumber(int station, int view, int subLayer, int module,
                                         int straw) {
        const int subLayerOrdinal = (((station * s_nViews) + view) * s_nSubLayers) + subLayer;
        return (((subLayerOrdinal * s_modulesPerSubLayer) + module) * s_strawsPerModule) + straw;
    }

    /// Height of a module: its straws side by side, one diameter apart.
    static constexpr auto s_moduleHeight = s_strawsPerModule * 2.0 * s_strawRadius;  // 320 mm

    /// Tangent of the stereo angle: a stereo module rises by one module height
    /// over the straw length, so the angle is atan(32/400) = 4.57°.
    static constexpr double s_stereoTan = units::ratio(s_moduleHeight / s_strawLength);

    /// Stereo sign of each view about the beam axis: y, u (+), v (-), y.
    /// The order and signs follow FairShip's strawtubes.
    static constexpr std::array<int, s_nViews> s_viewStereoSign = {0, +1, -1, 0};

    /// View centres along the beam, relative to the station centre. Proposed
    /// by the DSST design, not final.
    static constexpr std::array<units::LengthMm, s_nViews> s_viewZ = {
        -150.0 * units::mm, -50.0 * units::mm, 50.0 * units::mm, 150.0 * units::mm};

    /// Frame aperture: the straw length plus room for a tilted module in X;
    /// in Y, room for the stereo staircase, which reaches |y| = 3219 mm.
    static constexpr auto s_apertureX = 4030.0 * units::mm;
    static constexpr auto s_apertureY = 6450.0 * units::mm;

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
    // z = 87.22-92.22 m. The only free space between station 2 and that yoke
    // is a ~0.5 m gap, so this marker is sized to fit there, at the end of the
    // upstream container. It exists so the tracker magnet has a named placeholder in the
    // geometry; simulation/field code can locate it by the name
    // "/SHiP/trackers/tracker_magnet".
    static constexpr auto s_trackerMagnetZ = 86970.0 * units::mm;    ///< centre
    static constexpr auto s_trackerMagnetHalfZ = 230.0 * units::mm;  ///< half-depth

    // ── Station envelope from the integration CAD model ST1967028_01 ────
    // Each station is 5.214 m wide and 1 m long; it stands on the ECN3
    // floor (3.36 m below the beam) and reaches 3.601 m above it, so the
    // box is centred s_stationYOffset above the beam axis. The containers
    // have the same cross-section and are placed s_stationYOffset up
    // (descriptor()), so they stand on the floor too. The views inside the stations are shifted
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

    static constexpr std::array<units::LengthMm, s_nStations> s_stationZ = {
        s_station1Z, s_station2Z, s_station3Z, s_station4Z};

    static_assert(s_station1Z + s_halfZ <= s_station2Z - s_halfZ &&
                      s_station2Z + s_halfZ <= s_station3Z - s_halfZ &&
                      s_station3Z + s_halfZ <= s_station4Z - s_halfZ,
                  "tracker stations must be ordered along z without overlapping");

    /// The system the stations are published in, whichever container holds
    /// them, so that a reader finds all four in one place.
    static constexpr std::string_view s_publishSystem = "Trackers";

   protected:
    /// One of the two containers: consecutive stations in an air box.
    struct Container {
        const char* node;         ///< name of its logical volume
        int firstStation;         ///< 0-based
        int nStations;            ///< number of stations
        units::LengthMm centreZ;  ///< in the world
        units::LengthMm halfZ;    ///< half-length along the beam
        bool holdsTrackerMagnet;  ///< whether the tracker-magnet marker is in it
    };

    explicit TrackersFactory(Materials& materials);
    ~TrackersFactory() = default;

    /**
     * @brief Build @p container and publish its stations.
     *
     * Each station is published in @p publishers under its name
     * ("/SHiP/trackers/station_<n>"), in the s_publishSystem system.
     *
     * @throws std::invalid_argument if a station key is already taken in
     *         @p publishers, which is then left unchanged.
     */
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> buildContainer(const Container& container,
                                                             Publishers& publishers);

   private:
    Materials& m_materials;

    /// Frame material name in the central Materials catalogue.
    std::string m_frameMaterialName = "Aluminium";

    // ── Internal builders ───────────────────────────────────────────────

    /**
     * @brief Build one station envelope and place its 4 views.
     * @param stationIndex 0-based station index (0..3).
     * @return The station envelope physical volume.
     */
    GeoIntrusivePtr<GeoFullPhysVol> buildStation(int stationIndex);

    /**
     * @brief Build one view: a frame plus two staggered sub-layers.
     * @param stationIndex 0-based parent station index, used for unique names.
     * @param viewIndex    0-based view index within the station (0..3).
     * @return The view physical volume.
     */
    GeoIntrusivePtr<GeoPhysVol> buildView(int stationIndex, int viewIndex);

    /**
     * @brief Build the FairShip-style hollow-rectangle frame for one view.
     * @param stationIndex 0-based parent station index, used for unique names.
     * @param viewIndex    0-based view index within the station.
     */
    GeoIntrusivePtr<GeoPhysVol> buildFrame(int stationIndex, int viewIndex);

    /**
     * @brief Build one sub-layer of s_modulesPerSubLayer modules, tilted by the
     *        stereo angle of its view.
     * @param stationIndex 0-based parent station index, used for unique names.
     * @param viewIndex    0-based parent view index.
     * @param shifted      true for the half-pitch-staggered sub-layer.
     */
    GeoIntrusivePtr<GeoPhysVol> buildSubLayer(int stationIndex, int viewIndex, bool shifted);

    /**
     * @brief Build one module: s_strawsPerModule straws side by side in an air
     *        box. The modules share their logical volume and the straw, and
     *        differ only in the copy numbers of their straws.
     * @param firstStrawCopyNumber copy number of the module's first straw.
     */
    GeoIntrusivePtr<GeoPhysVol> buildModule(int firstStrawCopyNumber);

    /// Lazily-built logical volume shared by all modules (see buildModule()).
    GeoIntrusivePtr<const GeoLogVol> m_moduleLog;

    /**
     * @brief Return the shared straw subtree: a Mylar wall cylinder with a gas
     *        core. Built once and reused, since every straw is identical; the
     *        modules place it s_strawsPerModule times each via GeoSerialTransformer.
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

/**
 * @brief Stations 1 and 2, upstream of the spectrometer magnet, and the
 *        tracker-magnet marker.
 */
class TrackersUpstreamFactory : public TrackersFactory {
   public:
    explicit TrackersUpstreamFactory(Materials& materials) : TrackersFactory(materials) {}

    /// Container extent along the beam: station 1 to the end of the marker.
    static constexpr auto s_containerStartZ = s_station1Z - s_halfZ;
    static constexpr auto s_containerEndZ = s_trackerMagnetZ + s_trackerMagnetHalfZ;

    static constexpr auto s_containerHalfZ = (s_containerEndZ - s_containerStartZ) / 2.0;
    static constexpr auto s_containerCentreZ = (s_containerStartZ + s_containerEndZ) / 2.0;

    /// This subsystem's self-description (name, node, id, placement).
    static constexpr SubsystemDescriptor descriptor() {
        return {.name = "TrackersUpstream",
                .node = "/SHiP/trackers/upstream",
                .id = 5,
                .x_mm = 0.0,
                .y_mm = units::gm(s_stationYOffset),
                .z_mm = units::gm(s_containerCentreZ),
                .isWorld = false};
    }

    /// Build the container and publish its stations (see buildContainer()).
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build(Publishers& publishers) {
        return buildContainer({.node = descriptor().node,
                               .firstStation = 0,
                               .nStations = 2,
                               .centreZ = s_containerCentreZ,
                               .halfZ = s_containerHalfZ,
                               .holdsTrackerMagnet = true},
                              publishers);
    }

    /// Build the container without publishing anything.
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build() {
        Publishers discarded;
        return build(discarded);
    }
};

/**
 * @brief Stations 3 and 4, downstream of the spectrometer magnet.
 */
class TrackersDownstreamFactory : public TrackersFactory {
   public:
    explicit TrackersDownstreamFactory(Materials& materials) : TrackersFactory(materials) {}

    /// Container extent along the beam: 20 mm behind the magnet to station 4.
    /// It starts at the magnet, like the upstream container ends there, because
    /// the magnet's fringe field reaches into the stations: a field map placed
    /// on both containers and the magnet then covers it without a gap.
    static constexpr auto s_containerStartZ = 92240.0 * units::mm;
    static constexpr auto s_containerEndZ = s_station4Z + s_halfZ;

    static constexpr auto s_containerHalfZ = (s_containerEndZ - s_containerStartZ) / 2.0;
    static constexpr auto s_containerCentreZ = (s_containerStartZ + s_containerEndZ) / 2.0;

    /// This subsystem's self-description (name, node, id, placement).
    static constexpr SubsystemDescriptor descriptor() {
        return {.name = "TrackersDownstream",
                .node = "/SHiP/trackers/downstream",
                .id = 11,
                .x_mm = 0.0,
                .y_mm = units::gm(s_stationYOffset),
                .z_mm = units::gm(s_containerCentreZ),
                .isWorld = false};
    }

    /// Build the container and publish its stations (see buildContainer()).
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build(Publishers& publishers) {
        return buildContainer({.node = descriptor().node,
                               .firstStation = 2,
                               .nStations = 2,
                               .centreZ = s_containerCentreZ,
                               .halfZ = s_containerHalfZ,
                               .holdsTrackerMagnet = false},
                              publishers);
    }

    /// Build the container without publishing anything.
    [[nodiscard]] GeoIntrusivePtr<GeoPhysVol> build() {
        Publishers discarded;
        return build(discarded);
    }
};

}  // namespace SHiP::geometry
