// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Trackers/TrackersFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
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
static_assert(kViewHalfY <= TF::s_halfY, "a view sticks out of the station in Y");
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

// ── build ────────────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::build() {
    const GeoMaterial* air = m_materials.requireMaterial("Air");

    // Container volume spanning all 4 stations.
    auto const* containerBox = new GeoBox(gm(s_halfX), gm(s_halfY), gm(s_containerHalfZ));
    const auto* containerLog = new GeoLogVol("/SHiP/trackers", containerBox, air);
    auto* containerPhys = new GeoPhysVol(containerLog);

    const std::array<units::LengthMm, s_nStations> stationZ = {s_station1Z, s_station2Z,
                                                               s_station3Z, s_station4Z};

    for (int i = 0; i < s_nStations; ++i) {
        GeoPhysVol* stationPhys = buildStation(i);

        // Place the station relative to the container centre.
        const double relativeZ = gm(stationZ[i] - s_containerCentreZ);
        const GeoTrf::Transform3D stationTrf = GeoTrf::Translate3D(0.0, 0.0, relativeZ);

        // Name kept as "/SHiP/trackers/station_<n>" for downstream lookups.
        const std::string stationName = "/SHiP/trackers/station_" + std::to_string(i + 1);
        containerPhys->add(new GeoNameTag(stationName));
        containerPhys->add(new GeoIdentifierTag(i));
        containerPhys->add(new GeoTransform(stationTrf));
        containerPhys->add(stationPhys);
    }

    // Inert tracker-magnet marker, in the gap between station 2 and the
    // spectrometer-magnet yoke (see buildTrackerMagnet / s_trackerMagnetZ).
    {
        GeoPhysVol* trackerMagnet = buildTrackerMagnet();
        const double relativeZ = gm(s_trackerMagnetZ - s_containerCentreZ);
        containerPhys->add(new GeoNameTag("/SHiP/trackers/tracker_magnet"));
        containerPhys->add(new GeoIdentifierTag(s_nStations));
        containerPhys->add(new GeoTransform(GeoTrf::Translate3D(0.0, 0.0, relativeZ)));
        containerPhys->add(trackerMagnet);
    }

    return containerPhys;
}

// ── buildStation ─────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildStation(int stationIndex) {
    const GeoMaterial* air = m_materials.requireMaterial("Air");

    // Station envelope: fixed GDML statbox size. Kept exactly so the geometry
    // consistency test (station box <= 3000 x 3500 x 500 mm) still passes.
    const std::string stationName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1);
    auto const* stationBox = new GeoBox(gm(s_halfX), gm(s_halfY), gm(s_halfZ));
    const auto* stationLog = new GeoLogVol(stationName, stationBox, air);
    auto* stationPhys = new GeoPhysVol(stationLog);

    // Four views, y, u, v, y, stacked along Z within the station. The stereo
    // tilt is applied per module inside the sub-layers, not to the view.
    for (int v = 0; v < s_nViews; ++v) {
        GeoPhysVol* viewPhys = buildView(stationIndex, v);
        const GeoTrf::Translate3D viewTrf(0.0, 0.0, gm(s_viewZ.at(v)));

        const std::string viewName = stationName + "/view_" + std::to_string(v);
        stationPhys->add(new GeoNameTag(viewName));
        stationPhys->add(new GeoIdentifierTag(v));
        stationPhys->add(new GeoTransform(viewTrf));
        stationPhys->add(viewPhys);
    }

    return stationPhys;
}

// ── buildView ────────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildView(int stationIndex, int viewIndex) {
    // A view holds a material frame plus two staggered sub-layers.
    const GeoMaterial* air = m_materials.requireMaterial("Air");

    const std::string viewName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                 "/view_" + std::to_string(viewIndex);

    auto const* viewBox = new GeoBox(gm(kViewHalfX), gm(kViewHalfY), gm(kViewHalfZ));
    const auto* viewLog = new GeoLogVol(viewName + "/envelope", viewBox, air);
    auto* viewPhys = new GeoPhysVol(viewLog);

    // Material frame.
    {
        GeoPhysVol* framePhys = buildFrame(stationIndex, viewIndex);
        viewPhys->add(new GeoNameTag(viewName + "/frame"));
        viewPhys->add(new GeoIdentifierTag(0));
        viewPhys->add(new GeoTransform(GeoTrf::Transform3D::Identity()));
        viewPhys->add(framePhys);
    }

    // Two sub-layers of straws at z = ±kSubLayerOffsetZ.

    {
        GeoPhysVol* sub0 = buildSubLayer(stationIndex, viewIndex, false);
        viewPhys->add(new GeoNameTag(viewName + "/sublayer_0"));
        viewPhys->add(new GeoIdentifierTag(0));
        viewPhys->add(new GeoTransform(GeoTrf::Translate3D(0.0, 0.0, gm(-kSubLayerOffsetZ))));
        viewPhys->add(sub0);
    }
    {
        GeoPhysVol* sub1 = buildSubLayer(stationIndex, viewIndex, true);
        viewPhys->add(new GeoNameTag(viewName + "/sublayer_1"));
        viewPhys->add(new GeoIdentifierTag(1));
        viewPhys->add(new GeoTransform(GeoTrf::Translate3D(0.0, 0.0, gm(+kSubLayerOffsetZ))));
        viewPhys->add(sub1);
    }

    return viewPhys;
}

// ── buildFrame ───────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildFrame(int stationIndex, int viewIndex) {
    const GeoMaterial* frameMat = m_materials.requireMaterial(m_frameMaterialName);

    // Hollow rectangle = outer box minus aperture box. The inner box is made
    // slightly thicker in Z so the subtraction punches cleanly through.
    auto const* outerBox = new GeoBox(gm(kFrameHalfX), gm(kFrameHalfY), gm(s_frameHalfZ));
    auto const* innerBox =
        new GeoBox(gm(kApertureHalfX), gm(kApertureHalfY), gm(s_frameHalfZ + 1.0 * mm));
    const auto* frameShape = new GeoShapeSubtraction(outerBox, innerBox);

    const std::string frameName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                  "/view_" + std::to_string(viewIndex) + "/frame_body";
    const auto* frameLog = new GeoLogVol(frameName, frameShape, frameMat);
    auto* framePhys = new GeoPhysVol(frameLog);

    return framePhys;
}

// ── buildSubLayer ────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildSubLayer(int stationIndex, int viewIndex, bool shifted) {
    // A sub-layer is a thin air slab holding s_modulesPerSubLayer modules,
    // stacked in Y. In the y views the modules are horizontal and touch. In the
    // stereo views each module is tilted about its centre by the stereo angle,
    // and the modules are stacked h/cos(a) apart vertically, so neighbouring
    // modules touch along their long sides and the sub-layer forms a staircase.
    const GeoMaterial* air = m_materials.requireMaterial("Air");

    const std::string subName = "/SHiP/trackers/station_" + std::to_string(stationIndex + 1) +
                                "/view_" + std::to_string(viewIndex) + "/sublayer_" +
                                (shifted ? "1" : "0") + "_body";
    auto const* subBox = new GeoBox(gm(kSubLayerHalfX), gm(kSubLayerHalfY), gm(kSubLayerHalfZ));
    const auto* subLog = new GeoLogVol(subName, subBox, air);
    auto* subPhys = new GeoPhysVol(subLog);

    const int sign = s_viewStereoSign.at(viewIndex);
    const double angle = sign * std::atan(s_stereoTan);
    const double pitch = gm(s_moduleHeight) * std::hypot(1.0, sign * s_stereoTan);
    const GeoTrf::RotateZ3D tilt(angle);
    // The stagger moves the straws along the module's own Y axis.
    const GeoTrf::Translate3D stagger(0.0, shifted ? gm(kStagger) : 0.0, 0.0);

    GeoPhysVol* module = buildModule();
    const double half = (s_modulesPerSubLayer - 1) / 2.0;
    for (int m = 0; m < s_modulesPerSubLayer; ++m) {
        const double y = (m - half) * pitch;
        subPhys->add(new GeoNameTag(subName + "/module_" + std::to_string(m)));
        subPhys->add(new GeoIdentifierTag(m));
        subPhys->add(new GeoTransform(GeoTrf::Translate3D(0.0, y, 0.0) * tilt * stagger));
        subPhys->add(module);
    }

    return subPhys;
}

// ── buildModule ──────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildModule() {
    // A module is an air box holding s_strawsPerModule straws side by side in
    // Y, one diameter apart. Every module is identical, so the subtree is built
    // once and placed by every sub-layer.
    if (m_modulePhys) {
        return m_modulePhys;
    }

    const GeoMaterial* air = m_materials.requireMaterial("Air");
    auto const* moduleBox = new GeoBox(gm(kModuleHalfX), gm(kModuleHalfY), gm(kModuleHalfZ));
    const auto* moduleLog = new GeoLogVol("/SHiP/trackers/module", moduleBox, air);
    auto* modulePhys = new GeoPhysVol(moduleLog);

    const auto pitch = 2.0 * s_strawRadius;  // 20 mm
    const auto yStart = -(s_strawsPerModule - 1) * 0.5 * pitch;

    // One shared straw subtree placed s_strawsPerModule times along Y by a
    // GeoSerialTransformer. Pow(TranslateY(1 mm), yStraw) advances each copy
    // in Y; RotateY(90°) lays the GeoTube (local Z) axis along X. The straws
    // are numbered 0..s_strawsPerModule-1 within the module; the station,
    // view, sub-layer and module come from the parents' identifier tags.
    const GeoGenfun::Variable i;
    GeoGenfun::GENFUNCTION yStraw = gm(yStart) + gm(pitch) * i;
    GeoXF::TRANSFUNCTION strawXF =
        GeoXF::Pow(GeoTrf::Transform3D(GeoTrf::Translate3D(0.0, gm(1.0 * mm), 0.0)), yStraw) *
        GeoTrf::Transform3D(GeoTrf::RotateY3D(gm(90.0 * units::deg)));

    modulePhys->add(new GeoSerialDenominator("/SHiP/trackers/module/straw_"));
    modulePhys->add(new GeoSerialIdentifier(0));
    modulePhys->add(new GeoSerialTransformer(buildStraw(), &strawXF, s_strawsPerModule));

    m_modulePhys = modulePhys;
    return modulePhys;
}

// ── buildStraw ───────────────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildStraw() {
    // A straw is a solid Mylar cylinder (the wall) with a gas daughter that
    // fills the interior. Modelling the wall as a solid cylinder rather than a
    // hollow tube keeps the gas fully contained, with no mother-daughter
    // overlap. GeoTube axis is local Z; the parent module rotates it to X.
    //
    // Every straw in every sub-layer is identical, so the subtree (with its two
    // shared log volumes and shapes) is built once and reused; the module places
    // it via GeoSerialTransformer.
    if (m_strawPhys) {
        return m_strawPhys;
    }

    const GeoMaterial* mylar = m_materials.requireMaterial("Mylar");
    const GeoMaterial* gas = m_materials.requireMaterial("ArCO2_70_30");

    const auto rGas = s_strawRadius - s_wallThickness;
    const auto rWall = s_strawRadius;
    const auto halfLength = s_strawLength / 2.0;

    auto const* wallTube = new GeoTube(0.0, gm(rWall), gm(halfLength));
    const auto* wallLog = new GeoLogVol("/SHiP/trackers/straw_wall", wallTube, mylar);
    auto* wallPhys = new GeoPhysVol(wallLog);

    auto const* gasTube = new GeoTube(0.0, gm(rGas), gm(halfLength));
    const auto* gasLog = new GeoLogVol("/SHiP/trackers/straw_gas", gasTube, gas);
    auto* gasPhys = new GeoPhysVol(gasLog);

    wallPhys->add(new GeoNameTag("/SHiP/trackers/straw_gas"));
    wallPhys->add(new GeoIdentifierTag(0));
    wallPhys->add(new GeoTransform(GeoTrf::Transform3D::Identity()));
    wallPhys->add(gasPhys);

    m_strawPhys = wallPhys;
    return wallPhys;
}

// ── buildTrackerMagnet ───────────────────────────────────────────────────────

GeoPhysVol* TrackersFactory::buildTrackerMagnet() {
    // Inert, air-filled marker for the tracker magnet. It is deliberately
    // sized to fit the ~0.5 m gap between station 2 and the spectrometer
    // magnet yoke, so it does not overlap the separate Magnet subsystem.
    // It is NOT a physically-scaled dipole — it gives the tracker magnet a
    // named placeholder volume that simulation/field code can locate by the
    // log-volume name "/SHiP/trackers/tracker_magnet".
    const GeoMaterial* air = m_materials.requireMaterial("Air");

    auto const* box = new GeoBox(gm(s_halfX), gm(s_halfY), gm(s_trackerMagnetHalfZ));
    const auto* log = new GeoLogVol("/SHiP/trackers/tracker_magnet", box, air);
    auto* phys = new GeoPhysVol(log);

    return phys;
}

REGISTER_SUBSYSTEM(TrackersFactory)

}  // namespace SHiP::geometry
