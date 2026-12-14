// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Trackers/TrackersFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoSerialDenominator.h>
#include <GeoModelKernel/GeoSerialIdentifier.h>
#include <GeoModelKernel/GeoSerialTransformer.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoTube.h>
#include <GeoModelKernel/GeoXF.h>

#include <GeoGenericFunctions/Variable.h>
#include <cmath>
#include <string>
#include <utility>

namespace SHiP::geometry {

using units::gm;
using units::mm;

// ── file-scope geometry helpers ──────────────────────────────────────────────
namespace {

// Clearances. The view aperture is a little larger than the nominal
// straw pattern so the staggered sub-layer and the straw outer radius fit
// inside; the view envelope is a little larger than the frame outer box.
constexpr auto kApertureClearX = 5.0 * mm;
constexpr auto kApertureClearY = 15.0 * mm;
constexpr auto kEnvClearance = 5.0 * mm;

// View aperture (inner frame hole) half-sizes.
constexpr auto kApertureHalfX = TrackersFactory::s_apertureX / 2.0 + kApertureClearX;  // 2005
constexpr auto kApertureHalfY = TrackersFactory::s_apertureY / 2.0 + kApertureClearY;  // 3015

// Frame outer half-sizes.
constexpr auto kFrameHalfX = kApertureHalfX + TrackersFactory::s_frameBarX;  // 2105
constexpr auto kFrameHalfY = kApertureHalfY + TrackersFactory::s_frameBarY;  // 3115

// View envelope half-sizes.
constexpr auto kViewHalfX = kFrameHalfX + kEnvClearance;                    // 2110
constexpr auto kViewHalfY = kFrameHalfY + kEnvClearance;                    // 3120
constexpr auto kViewHalfZ = TrackersFactory::s_frameHalfZ + kEnvClearance;  // 27

// Small gap between the frame aperture and the sub-layer envelope.
constexpr auto kFrameClearance = 0.5 * mm;

// Views are stacked along Z within the station, kViewGap apart.
constexpr auto kViewGap = 5.0 * mm;
constexpr auto kViewPitch = 2.0 * kViewHalfZ + kViewGap;

// Sub-layer envelope: an air slab one straw thick, inside the frame aperture.
// The two sub-layers sit at z = ±kSubLayerOffsetZ, just clear of each other.
constexpr auto kSubLayerHalfX = kApertureHalfX - kFrameClearance;
constexpr auto kSubLayerHalfY = kApertureHalfY - kFrameClearance;
constexpr auto kSubLayerHalfZ = TrackersFactory::s_strawRadius + 0.5 * mm;
constexpr auto kSubLayerOffsetZ = TrackersFactory::s_strawRadius + 0.55 * mm;

// ── Compile-time validation ──────────────────────────────────────────────
using TF = TrackersFactory;

// Rotating a view by the stereo angle a grows its half-extents to
// hx·cos(a) + hy·sin(a) and hy·cos(a) + hx·sin(a). Bounded with cos(a) <= 1
// and sin(a) <= a, so no trigonometry is needed at compile time.
constexpr double kStereoBound = units::gm(TF::s_stereoAngleDeg);
static_assert(kViewHalfX + kViewHalfY * kStereoBound <= TF::s_halfX,
              "a rotated view sticks out of the station in X");
// The views sit s_stationYOffset below the station centre (on the beam axis),
// so their lower edge is the one that can reach the station box.
static_assert(kViewHalfY + kViewHalfX * kStereoBound + TF::s_stationYOffset <= TF::s_halfY,
              "a rotated view sticks out of the station in Y");
static_assert((TF::s_nViews - 1) * 0.5 * kViewPitch + kViewHalfZ <= TF::s_halfZ,
              "the view stack is thicker than the station");
static_assert(kSubLayerOffsetZ >= kSubLayerHalfZ, "the two sub-layers overlap at z = 0");
static_assert(kSubLayerOffsetZ + kSubLayerHalfZ <= kViewHalfZ,
              "the sub-layers stick out of the view envelope in Z");
static_assert(kSubLayerHalfZ >= TF::s_strawRadius, "a straw is thicker than its sub-layer");
static_assert(TF::s_strawLength / 2.0 <= kSubLayerHalfX,
              "the straws are longer than the sub-layer");
// Outermost straw edge: half the pattern, plus the half-pitch stagger of the
// shifted sub-layer, plus one radius.
static_assert((TF::s_nStraws - 1) * TF::s_strawRadius + 2.0 * TF::s_strawRadius <= kSubLayerHalfY,
              "the staggered straw pattern does not fit the sub-layer in Y");

// Signed stereo angle for a view: views 0,2 → +, views 1,3 → -.
units::AngleDeg stereoSignedDeg(int viewIndex) {
    const double sign = (viewIndex % 2 == 0) ? +1.0 : -1.0;
    return sign * TrackersFactory::s_stereoAngleDeg;
}

}  // namespace

// ── constructor ──────────────────────────────────────────────────────────────

TrackersFactory::TrackersFactory(Materials& materials) : m_materials(materials) {}

// ── build ────────────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::build() {
    Publishers discarded;
    return build(discarded);
}

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::build(Publishers& publishers) {
    const auto air = m_materials.requireMaterial("Air");

    // Container volume spanning all 4 stations.
    const auto containerBox =
        make_intrusive<GeoBox>(gm(s_halfX), gm(s_halfY), gm(s_containerHalfZ));
    const auto containerLog = make_intrusive<GeoLogVol>("/SHiP/trackers", containerBox, air);
    const auto containerPhys = make_intrusive<GeoPhysVol>(containerLog);

    const std::array<units::LengthMm, s_nStations> stationZ = {s_station1Z, s_station2Z,
                                                               s_station3Z, s_station4Z};

    // Published into the caller's publishers only once the tree is complete
    // (see the end of this function).
    Publishers staged;
    for (int i = 0; i < s_nStations; ++i) {
        const auto stationPhys = buildStation(i);

        // Place the station relative to the container centre.
        const double relativeZ = gm(stationZ.at(i) - s_containerCentreZ);
        const GeoTrf::Translate3D stationTrf(0.0, 0.0, relativeZ);

        // Name kept as "/SHiP/trackers/station_<n>" for downstream lookups.
        const std::string stationName = "/SHiP/trackers/station_" + std::to_string(i + 1);
        containerPhys->add(make_intrusive<GeoNameTag>(stationName));
        containerPhys->add(make_intrusive<GeoIdentifierTag>(i));
        containerPhys->add(make_intrusive<GeoTransform>(stationTrf));
        containerPhys->add(stationPhys);
        // Published for tracking. This is a first step that matches Trout's
        // current tracking geometry (ShipSoft/Trout#71), where ACTS's GeoModel
        // plugin turns each station box into one plane surface. Straw-level
        // tracking needs a StrawSurface per tube instead; the plan is to
        // publish the sub-layers under nested keys
        // (<station>/view_<v>/sublayer_<l>) and let the reader walk down to the
        // shared straws, so these station keys stay valid.
        staged.publish(descriptor().name, stationName, stationPhys);
    }

    // Inert tracker-magnet marker, in the gap between station 2 and the
    // spectrometer-magnet yoke (see buildTrackerMagnet / s_trackerMagnetZ).
    {
        const auto trackerMagnet = buildTrackerMagnet();
        const double relativeZ = gm(s_trackerMagnetZ - s_containerCentreZ);
        containerPhys->add(make_intrusive<GeoNameTag>("/SHiP/trackers/tracker_magnet"));
        containerPhys->add(make_intrusive<GeoIdentifierTag>(s_nStations));
        containerPhys->add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, 0.0, relativeZ)));
        containerPhys->add(trackerMagnet);
    }

    // Throws, leaving the caller's publishers unchanged, if a key is already
    // taken there.
    publishers.merge(std::move(staged));
    return containerPhys;
}

// ── buildStation ─────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoFullPhysVol> TrackersFactory::buildStation(int stationIndex) {
    const auto air = m_materials.requireMaterial("Air");

    // Station envelope from the integration CAD model (see the header); Layout.h
    // checks it against the EDMS envelope.
    const std::string stationName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1);
    const auto stationBox = make_intrusive<GeoBox>(gm(s_halfX), gm(s_halfY), gm(s_halfZ));
    const auto stationLog = make_intrusive<GeoLogVol>(stationName, stationBox, air);
    // A full physical volume, so that it can be published (see build()).
    const auto stationPhys = make_intrusive<GeoFullPhysVol>(stationLog);

    // Four stereo views, stacked along Z within the station, each rotated
    // about the beam axis by its signed stereo angle.
    for (int v = 0; v < s_nViews; ++v) {
        const auto viewPhys = buildView(stationIndex, v);

        const auto zView = -0.5 * (s_nViews - 1) * kViewPitch + v * kViewPitch;
        const double angleRad = gm(stereoSignedDeg(v));
        // The station box is centred above the beam; undo that offset so the
        // views (and their straws) stay centred on the beam axis.
        const GeoTrf::Transform3D viewTrf =
            GeoTrf::Translate3D(0.0, gm(-s_stationYOffset), gm(zView)) *
            GeoTrf::RotateZ3D(angleRad);

        const std::string viewName = stationName + "/view_" + std::to_string(v);
        stationPhys->add(make_intrusive<GeoNameTag>(viewName));
        stationPhys->add(make_intrusive<GeoIdentifierTag>(v));
        stationPhys->add(make_intrusive<GeoTransform>(viewTrf));
        stationPhys->add(viewPhys);
    }

    return stationPhys;
}

// ── buildView ────────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildView(int stationIndex, int viewIndex) {
    // The stereo rotation is applied by the parent station; the view is built
    // unrotated here. It holds a material frame plus two staggered sub-layers.
    const auto air = m_materials.requireMaterial("Air");

    const std::string viewName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                 "/view_" + std::to_string(viewIndex);

    const auto viewBox = make_intrusive<GeoBox>(gm(kViewHalfX), gm(kViewHalfY), gm(kViewHalfZ));
    const auto viewLog = make_intrusive<GeoLogVol>(viewName + "/envelope", viewBox, air);
    const auto viewPhys = make_intrusive<GeoPhysVol>(viewLog);

    // Material frame.
    {
        const auto framePhys = buildFrame(stationIndex, viewIndex);
        viewPhys->add(make_intrusive<GeoNameTag>(viewName + "/frame"));
        viewPhys->add(make_intrusive<GeoIdentifierTag>(0));
        viewPhys->add(make_intrusive<GeoTransform>(GeoTrf::Transform3D::Identity()));
        viewPhys->add(framePhys);
    }

    // Two sub-layers of straws at z = ±kSubLayerOffsetZ.

    {
        const auto sub0 = buildSubLayer(stationIndex, viewIndex, false);
        viewPhys->add(make_intrusive<GeoNameTag>(viewName + "/sublayer_0"));
        viewPhys->add(make_intrusive<GeoIdentifierTag>(0));
        viewPhys->add(
            make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, 0.0, gm(-kSubLayerOffsetZ))));
        viewPhys->add(sub0);
    }
    {
        const auto sub1 = buildSubLayer(stationIndex, viewIndex, true);
        viewPhys->add(make_intrusive<GeoNameTag>(viewName + "/sublayer_1"));
        viewPhys->add(make_intrusive<GeoIdentifierTag>(1));
        viewPhys->add(
            make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, 0.0, gm(+kSubLayerOffsetZ))));
        viewPhys->add(sub1);
    }

    return viewPhys;
}

// ── buildFrame ───────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildFrame(int stationIndex, int viewIndex) {
    const auto frameMat = m_materials.requireMaterial(m_frameMaterialName);

    // Hollow rectangle = outer box minus aperture box. The inner box is made
    // slightly thicker in Z so the subtraction punches cleanly through.
    const auto outerBox =
        make_intrusive<GeoBox>(gm(kFrameHalfX), gm(kFrameHalfY), gm(s_frameHalfZ));
    const auto innerBox =
        make_intrusive<GeoBox>(gm(kApertureHalfX), gm(kApertureHalfY), gm(s_frameHalfZ + 1.0 * mm));
    const auto frameShape = make_intrusive<GeoShapeSubtraction>(outerBox, innerBox);

    const std::string frameName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                  "/view_" + std::to_string(viewIndex) + "/frame_body";
    const auto frameLog = make_intrusive<GeoLogVol>(frameName, frameShape, frameMat);
    const auto framePhys = make_intrusive<GeoPhysVol>(frameLog);

    return framePhys;
}

// ── buildSubLayer ────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildSubLayer(int stationIndex, int viewIndex,
                                                           bool shifted) {
    // A sub-layer is a thin air slab holding s_nStraws straws. Both the
    // nominal and the shifted sub-layer share the same symmetric XY footprint;
    // the half-pitch Y stagger is applied here, per straw, via `shifted`.
    const auto air = m_materials.requireMaterial("Air");

    const auto pitch = 2.0 * s_strawRadius;                    // 20 mm
    const auto yStagger = shifted ? s_strawRadius : 0.0 * mm;  // +10 mm if shifted

    const std::string subName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                "/view_" + std::to_string(viewIndex) + "/sublayer_" +
                                (shifted ? "1" : "0") + "_body";
    const auto subBox =
        make_intrusive<GeoBox>(gm(kSubLayerHalfX), gm(kSubLayerHalfY), gm(kSubLayerHalfZ));
    const auto subLog = make_intrusive<GeoLogVol>(subName, subBox, air);
    const auto subPhys = make_intrusive<GeoPhysVol>(subLog);

    // Globally-unique straw id seed: the GeoSerialIdentifier base so every
    // straw keeps a unique id across the whole subsystem (station, view,
    // sub-layer, straw).
    const int subLayerOrdinal =
        (((stationIndex * s_nViews) + viewIndex) * s_nSubLayers) + (shifted ? 1 : 0);
    const int strawUid = subLayerOrdinal * s_nStraws;

    const auto yStart = -(s_nStraws - 1) * 0.5 * pitch;

    // Every straw is geometrically identical, so one shared straw subtree is
    // placed s_nStraws times along Y by a GeoSerialTransformer: O(s_nStraws)
    // tree nodes and per-straw log volumes collapse to one straw and one node.
    // Pow(TranslateY(1 mm), yStraw) advances each copy in Y; RotateY(90°) lays
    // the GeoTube (local Z) axis along X. GeoSerialIdentifier reproduces the
    // per-straw ids (base = subLayerOrdinal · s_nStraws); GeoSerialDenominator
    // reproduces the "<subName>/straw_<i>" names.
    const GeoGenfun::Variable i;
    GeoGenfun::GENFUNCTION yStraw = gm(yStart + yStagger) + gm(pitch) * i;
    GeoXF::TRANSFUNCTION strawXF = GeoXF::Pow(GeoTrf::Translate3D(0.0, gm(1.0 * mm), 0.0), yStraw) *
                                   GeoTrf::RotateY3D(gm(90.0 * units::deg));

    subPhys->add(make_intrusive<GeoSerialDenominator>(subName + "/straw_"));
    subPhys->add(make_intrusive<GeoSerialIdentifier>(strawUid));
    subPhys->add(make_intrusive<GeoSerialTransformer>(buildStraw(), &strawXF, s_nStraws));

    return subPhys;
}

// ── buildStraw ───────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildStraw() {
    // A straw is a solid Mylar cylinder (the wall) with a gas daughter that
    // fills the interior. Modelling the wall as a solid cylinder rather than a
    // hollow tube keeps the gas fully contained, with no mother-daughter
    // overlap. GeoTube axis is local Z; the parent sub-layer rotates it to X.
    //
    // Every straw in every sub-layer is identical, so the subtree (with its two
    // shared log volumes and shapes) is built once and reused; sub-layers place
    // it via GeoSerialTransformer.
    if (m_strawPhys) {
        return m_strawPhys.get();
    }

    const auto mylar = m_materials.requireMaterial("Mylar");
    const auto gas = m_materials.requireMaterial("ArCO2_70_30");

    const auto rGas = s_strawRadius - s_wallThickness;
    const auto rWall = s_strawRadius;
    const auto halfLength = s_strawLength / 2.0;

    const auto wallTube = make_intrusive<GeoTube>(0.0, gm(rWall), gm(halfLength));
    const auto wallLog = make_intrusive<GeoLogVol>("/SHiP/trackers/straw_wall", wallTube, mylar);
    const auto wallPhys = make_intrusive<GeoPhysVol>(wallLog);

    const auto gasTube = make_intrusive<GeoTube>(0.0, gm(rGas), gm(halfLength));
    const auto gasLog = make_intrusive<GeoLogVol>("/SHiP/trackers/straw_gas", gasTube, gas);
    const auto gasPhys = make_intrusive<GeoPhysVol>(gasLog);

    wallPhys->add(make_intrusive<GeoNameTag>("/SHiP/trackers/straw_gas"));
    wallPhys->add(make_intrusive<GeoIdentifierTag>(0));
    wallPhys->add(make_intrusive<GeoTransform>(GeoTrf::Transform3D::Identity()));
    wallPhys->add(gasPhys);

    m_strawPhys = wallPhys;
    return wallPhys;
}

// ── buildTrackerMagnet ───────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildTrackerMagnet() {
    // Inert, air-filled marker for the tracker magnet. It is deliberately
    // sized to fit the ~0.5 m gap between station 2 and the spectrometer
    // magnet yoke, so it does not overlap the separate Magnet subsystem.
    // It is NOT a physically-scaled dipole — it gives the tracker magnet a
    // named placeholder volume that simulation/field code can locate by the
    // log-volume name "/SHiP/trackers/tracker_magnet".
    const auto air = m_materials.requireMaterial("Air");

    const auto box = make_intrusive<GeoBox>(gm(s_halfX), gm(s_halfY), gm(s_trackerMagnetHalfZ));
    const auto log = make_intrusive<GeoLogVol>("/SHiP/trackers/tracker_magnet", box, air);
    const auto phys = make_intrusive<GeoPhysVol>(log);

    return phys;
}

REGISTER_SUBSYSTEM(TrackersFactory)

}  // namespace SHiP::geometry
