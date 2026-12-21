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

// The view envelope is a little larger than the frame outer box.
constexpr auto kEnvClearance = 5.0 * mm;

// View aperture (inner frame hole) half-sizes.
constexpr auto kApertureHalfX = TrackersFactory::s_apertureX / 2.0;  // 2015
constexpr auto kApertureHalfY = TrackersFactory::s_apertureY / 2.0;  // 3225

// Frame outer half-sizes.
constexpr auto kFrameHalfX = kApertureHalfX + TrackersFactory::s_frameBarX;  // 2115
constexpr auto kFrameHalfY = kApertureHalfY + TrackersFactory::s_frameBarY;  // 3325

// View envelope half-sizes.
constexpr auto kViewHalfX = kFrameHalfX + kEnvClearance;                    // 2120
constexpr auto kViewHalfY = kFrameHalfY + kEnvClearance;                    // 3330
constexpr auto kViewHalfZ = TrackersFactory::s_frameHalfZ + kEnvClearance;  // 27

// Small gap between the frame aperture and the sub-layer envelope.
constexpr auto kFrameClearance = 0.5 * mm;

// Sub-layer envelope: an air slab one straw thick, inside the frame aperture.
// The two sub-layers sit at z = ±kSubLayerOffsetZ, just clear of each other.
constexpr auto kSubLayerHalfX = kApertureHalfX - kFrameClearance;
constexpr auto kSubLayerHalfY = kApertureHalfY - kFrameClearance;
constexpr auto kSubLayerHalfZ = TrackersFactory::s_strawRadius + 0.5 * mm;
constexpr auto kSubLayerOffsetZ = TrackersFactory::s_strawRadius + 0.55 * mm;

// Module box: its straws side by side, one straw thick.
constexpr auto kModuleHalfX = TrackersFactory::s_strawLength / 2.0;
constexpr auto kModuleHalfY = TrackersFactory::s_moduleHeight / 2.0;
constexpr auto kModuleHalfZ = TrackersFactory::s_strawRadius;

// The staggered sub-layer is shifted by half a straw pitch along the module's
// own Y axis.
constexpr auto kStagger = TrackersFactory::s_strawRadius;

// ── Compile-time validation ──────────────────────────────────────────────
using TF = TrackersFactory;

// A module tilted by the stereo angle a, tan(a) = t, has half-extents
// hx·cos(a) + hy·sin(a) and hx·sin(a) + hy·cos(a), and the stereo modules are
// stacked hy·2/cos(a) apart. Bounded with cos(a) <= 1, sin(a) <= t and
// 1/cos(a) = sqrt(1 + t²) <= 1 + t²/2, so no trigonometry is needed here.
constexpr double kT = TF::s_stereoTan;
constexpr auto kStereoPitchBound = TF::s_moduleHeight * (1.0 + (kT * kT / 2.0));
constexpr auto kTiltedHalfXBound = kModuleHalfX + (kModuleHalfY * kT);
constexpr auto kTiltedHalfYBound = (kModuleHalfX * kT) + kModuleHalfY;
constexpr double kOuterModule = (TF::s_modulesPerSubLayer - 1) / 2.0;

static_assert(TF::s_modulesPerSubLayer % 2 == 1, "the middle module must sit on the beam axis");
static_assert(kModuleHalfY == TF::s_strawsPerModule * TF::s_strawRadius,
              "the module box must hold its straws side by side");
static_assert(kTiltedHalfXBound + kStagger * kT <= kSubLayerHalfX,
              "a tilted module sticks out of the sub-layer in X");
static_assert((kOuterModule * kStereoPitchBound) + kTiltedHalfYBound + kStagger <= kSubLayerHalfY,
              "the stereo staircase sticks out of the sub-layer in Y");
static_assert((kOuterModule * TF::s_moduleHeight) + kModuleHalfY + kStagger <= kSubLayerHalfY,
              "the y-view modules stick out of the sub-layer in Y");
static_assert(kViewHalfX <= TF::s_halfX, "a view sticks out of the station in X");
// The views sit s_stationYOffset below the station centre (on the beam axis),
// so their lower edge is the one that can reach the station box.
static_assert(kViewHalfY + TF::s_stationYOffset <= TF::s_halfY,
              "a view sticks out of the station in Y");
static_assert(-TF::s_viewZ.front() + kViewHalfZ <= TF::s_halfZ &&
                  TF::s_viewZ.back() + kViewHalfZ <= TF::s_halfZ,
              "the view stack is thicker than the station");
static_assert(TF::s_viewZ[1] - TF::s_viewZ[0] >= 2.0 * kViewHalfZ &&
                  TF::s_viewZ[2] - TF::s_viewZ[1] >= 2.0 * kViewHalfZ &&
                  TF::s_viewZ[3] - TF::s_viewZ[2] >= 2.0 * kViewHalfZ,
              "the views overlap along the beam");
static_assert(kSubLayerOffsetZ >= kSubLayerHalfZ, "the two sub-layers overlap at z = 0");
static_assert(kSubLayerOffsetZ + kSubLayerHalfZ <= kViewHalfZ,
              "the sub-layers stick out of the view envelope in Z");
static_assert(kModuleHalfZ <= kSubLayerHalfZ, "a module is thicker than its sub-layer");

}  // namespace

// ── constructor ──────────────────────────────────────────────────────────────

TrackersFactory::TrackersFactory(Materials& materials) : m_materials(materials) {}

// ── buildContainer ───────────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildContainer(const Container& container,
                                                            Publishers& publishers) {
    const auto air = m_materials.requireMaterial("Air");

    const auto containerBox = make_intrusive<GeoBox>(gm(s_halfX), gm(s_halfY), gm(container.halfZ));
    const auto containerLog = make_intrusive<GeoLogVol>(container.node, containerBox, air);
    const auto containerPhys = make_intrusive<GeoPhysVol>(containerLog);

    // Published into the caller's publishers only once the tree is complete
    // (see the end of this function).
    Publishers staged;
    for (int i = container.firstStation; i < container.firstStation + container.nStations; ++i) {
        const auto stationPhys = buildStation(i);

        // Place the station relative to the container centre.
        const double relativeZ = gm(s_stationZ.at(i) - container.centreZ);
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
        staged.publish(s_publishSystem, stationName, stationPhys);
    }

    // Inert tracker-magnet marker, in the gap between station 2 and the
    // spectrometer-magnet yoke (see buildTrackerMagnet / s_trackerMagnetZ).
    if (container.holdsTrackerMagnet) {
        const auto trackerMagnet = buildTrackerMagnet();
        const double relativeZ = gm(s_trackerMagnetZ - container.centreZ);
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

    // Four views, y, u, v, y, stacked along Z within the station. The stereo
    // tilt is applied per module inside the sub-layers, not to the view.
    for (int v = 0; v < s_nViews; ++v) {
        const auto viewPhys = buildView(stationIndex, v);
        // The station box is centred above the beam; undo that offset so the
        // views (and their straws) stay centred on the beam axis.
        const GeoTrf::Translate3D viewTrf(0.0, gm(-s_stationYOffset), gm(s_viewZ.at(v)));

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
    // A view holds a material frame plus two staggered sub-layers.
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
    // A sub-layer is a thin air slab holding s_modulesPerSubLayer modules,
    // stacked in Y. In the y views the modules are horizontal and touch. In the
    // stereo views each module is tilted about its centre by the stereo angle,
    // and the modules are stacked h/cos(a) apart vertically, so neighbouring
    // modules touch along their long sides and the sub-layer forms a staircase.
    const auto air = m_materials.requireMaterial("Air");

    const int subLayerIndex = shifted ? 1 : 0;
    const std::string subName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                "/view_" + std::to_string(viewIndex) + "/sublayer_" +
                                std::to_string(subLayerIndex) + "_body";
    const auto subBox =
        make_intrusive<GeoBox>(gm(kSubLayerHalfX), gm(kSubLayerHalfY), gm(kSubLayerHalfZ));
    const auto subLog = make_intrusive<GeoLogVol>(subName, subBox, air);
    const auto subPhys = make_intrusive<GeoPhysVol>(subLog);

    const int sign = s_viewStereoSign.at(viewIndex);
    const double angle = sign * std::atan(s_stereoTan);
    const double pitch = gm(s_moduleHeight) * std::hypot(1.0, sign * s_stereoTan);
    const GeoTrf::RotateZ3D tilt(angle);
    // The stagger moves the straws along the module's own Y axis.
    const GeoTrf::Translate3D stagger(0.0, shifted ? gm(kStagger) : 0.0, 0.0);

    const double half = (s_modulesPerSubLayer - 1) / 2.0;
    for (int m = 0; m < s_modulesPerSubLayer; ++m) {
        const double y = (m - half) * pitch;
        subPhys->add(make_intrusive<GeoNameTag>(subName + "/module_" + std::to_string(m)));
        subPhys->add(make_intrusive<GeoIdentifierTag>(m));
        subPhys->add(
            make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, y, 0.0) * tilt * stagger));
        subPhys->add(buildModule(strawCopyNumber(stationIndex, viewIndex, subLayerIndex, m, 0)));
    }

    return subPhys;
}

// ── buildModule ──────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildModule(int firstStrawCopyNumber) {
    // A module is an air box holding s_strawsPerModule straws side by side in
    // Y, one diameter apart. Every module shares the logical volume and the
    // straw, but has a physical volume of its own, because the straws in it are
    // numbered across the whole subsystem: a hit's straw is then identified by
    // the copy number of its wall alone.
    if (!m_moduleLog) {
        const auto air = m_materials.requireMaterial("Air");
        const auto moduleBox =
            make_intrusive<GeoBox>(gm(kModuleHalfX), gm(kModuleHalfY), gm(kModuleHalfZ));
        m_moduleLog = make_intrusive<GeoLogVol>("/SHiP/trackers/module", moduleBox, air);
    }
    const auto modulePhys = make_intrusive<GeoPhysVol>(m_moduleLog);

    const auto pitch = 2.0 * s_strawRadius;  // 20 mm
    const auto yStart = -(s_strawsPerModule - 1) * 0.5 * pitch;

    // One shared straw subtree placed s_strawsPerModule times along Y by a
    // GeoSerialTransformer. Pow(TranslateY(1 mm), yStraw) advances each copy
    // in Y; RotateY(90°) lays the GeoTube (local Z) axis along X.
    // GeoSerialIdentifier counts up from the module's first straw.
    const GeoGenfun::Variable i;
    GeoGenfun::GENFUNCTION yStraw = gm(yStart) + gm(pitch) * i;
    GeoXF::TRANSFUNCTION strawXF = GeoXF::Pow(GeoTrf::Translate3D(0.0, gm(1.0 * mm), 0.0), yStraw) *
                                   GeoTrf::RotateY3D(gm(90.0 * units::deg));

    modulePhys->add(make_intrusive<GeoSerialDenominator>("/SHiP/trackers/module/straw_"));
    modulePhys->add(make_intrusive<GeoSerialIdentifier>(firstStrawCopyNumber));
    modulePhys->add(
        make_intrusive<GeoSerialTransformer>(buildStraw(), &strawXF, s_strawsPerModule));

    return modulePhys;
}

// ── buildStraw ───────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> TrackersFactory::buildStraw() {
    // A straw is a solid Mylar cylinder (the wall) with a gas daughter that
    // fills the interior. Modelling the wall as a solid cylinder rather than a
    // hollow tube keeps the gas fully contained, with no mother-daughter
    // overlap. GeoTube axis is local Z; the parent module rotates it to X.
    //
    // Every straw in every sub-layer is identical, so the subtree (with its two
    // shared log volumes and shapes) is built once and reused; the modules place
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

// Static self-registration, and link anchors the generated builder code calls.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization,cert-err58-cpp,misc-use-internal-linkage)
REGISTER_SUBSYSTEM(TrackersUpstreamFactory)
// NOLINTNEXTLINE(bugprone-throwing-static-initialization,cert-err58-cpp,misc-use-internal-linkage)
REGISTER_SUBSYSTEM(TrackersDownstreamFactory)

}  // namespace SHiP::geometry
