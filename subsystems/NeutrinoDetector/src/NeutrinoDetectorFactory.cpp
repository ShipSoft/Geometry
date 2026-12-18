// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/NeutrinoDetector/NeutrinoDetectorFactory.h"

#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoSerialIdentifier.h>
#include <GeoModelKernel/GeoSerialTransformer.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoShapeShift.h>
#include <GeoModelKernel/GeoShapeUnion.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoTube.h>
#include <GeoModelKernel/GeoXF.h>

#include <GeoGenericFunctions/Variable.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

namespace SHiP::geometry {

using units::gm;
using units::LengthMm;
using units::mm;

// ── file-scope geometry parameters and helpers ───────────────────────────────
namespace {

constexpr const char* kBase = "/SHiP/neutrino_detector";

// Veto: upstream PVT bar station (3 planes × 7 bars).
constexpr auto s_veto_bar_length = 420.0 * mm;
constexpr auto s_veto_bar_width = 60.0 * mm;
constexpr auto s_veto_bar_thickness = 10.0 * mm;
constexpr int s_veto_n_bars = 7;
constexpr auto s_veto_shift_y = 9.0 * mm;    // ±stagger of planes 0/1 in Y
constexpr auto s_veto_plane_gap = 5.0 * mm;  // air gap between plane faces
constexpr auto s_veto_gap_to_target = 20.0 * mm;
constexpr auto s_veto_plane_xy = s_veto_n_bars * s_veto_bar_width;  // 420 mm
constexpr auto s_veto_total_thickness =
    3.0 * s_veto_bar_thickness + 2.0 * s_veto_plane_gap;  // 40 mm

// NuTarget: silicon/tungsten sampling target (120 layers).
constexpr auto s_target_gap_to_mgc = 10.0 * mm;
constexpr auto s_tgt_plate_xy = 400.0 * mm;
constexpr auto s_tgt_w = 3.5 * mm;
constexpr auto s_tgt_si = 0.300 * mm;
constexpr auto s_tgt_timing_si = 10.0 * mm;  // timing station (silicon and structure)
constexpr auto s_tgt_timing_air = 8.0 * mm;  // air around the station
constexpr auto s_tgt_w_si_gap = 0.200 * mm;
constexpr auto s_tgt_si_si_gap = 6.800 * mm;
constexpr int s_tgt_n_layers = 120;
constexpr int s_tgt_n_timing_layers = 3;
constexpr auto s_tgt_pitch =
    s_tgt_w + s_tgt_w_si_gap + s_tgt_si + s_tgt_si_si_gap + s_tgt_si + s_tgt_w_si_gap;  // 11.3 mm

// Medium Granularity Calorimeter: silicon/tungsten (10 layers).
constexpr auto s_mgc_plate_xy = 500.0 * mm;
constexpr auto s_mgc_w = 19.25 * mm;
constexpr auto s_mgc_si = 0.65 * mm;
constexpr auto s_mgc_w_si_gap = 0.050 * mm;
constexpr int s_mgc_n_layers = 10;
constexpr auto s_mgc_pitch = s_mgc_w + s_mgc_w_si_gap + s_mgc_si + s_mgc_w_si_gap;  // 20.0 mm

// HCAL: 3 transverse sections, 14 layers each.
constexpr auto s_mgc_gap_to_hcal = 10.0 * mm;
constexpr auto s_hcal_iron = 50.0 * mm;
constexpr auto s_hcal_fibre_diameter = 0.250 * mm;  // round scintillating fibre
constexpr int s_hcal_fibre_sublayers = 2;           // staggered sub-layers per plane
constexpr auto s_hcal_fibre_plane =
    s_hcal_fibre_sublayers * s_hcal_fibre_diameter;  // 0.5 mm fibre-plane thickness
constexpr auto s_hcal_tile_xy = 50.0 * mm;
constexpr auto s_hcal_tile_thickness = 29.0 * mm;  // 3 cm total gap between iron slabs
constexpr auto s_hcal_layer =
    s_hcal_iron + 2.0 * s_hcal_fibre_plane + s_hcal_tile_thickness;  // 80 mm
constexpr int s_hcal_n_sections = 3;
constexpr int s_hcal_n_layers = 14;
constexpr LengthMm s_hcal_section_xy[s_hcal_n_sections] = {600.0 * mm, 600.0 * mm, 600.0 * mm};
constexpr LengthMm s_hcal_section_iron_x[s_hcal_n_sections] = {400.0 * mm, 500.0 * mm, 600.0 * mm};

// Longitudinal layout (upstream → downstream), laid out back from the
// container's downstream end, so the HCAL ends on it (and on M6's downstream
// face) exactly.
using SND = NeutrinoDetectorFactory;
constexpr auto s_tgt_depth =
    s_tgt_pitch * s_tgt_n_layers + s_tgt_n_timing_layers * (s_tgt_timing_si + s_tgt_timing_air);
constexpr auto s_mgc_depth = s_mgc_pitch * s_mgc_n_layers;
constexpr auto s_hcal_depth = s_hcal_n_sections * (s_hcal_layer * s_hcal_n_layers);
constexpr auto s_hcal_start = SND::s_halfZ - s_hcal_depth;
constexpr auto s_mgc_start = s_hcal_start - s_mgc_gap_to_hcal - s_mgc_depth;
constexpr auto s_tgt_start = s_mgc_start - s_target_gap_to_mgc - s_tgt_depth;
constexpr auto s_veto_downstream_face = s_tgt_start - s_veto_gap_to_target;
constexpr auto s_veto_start = s_veto_downstream_face - s_veto_total_thickness;

// ── Compile-time validation ──────────────────────────────────────────────

/// The part from @p zLo to @p zHi, @p halfX by @p halfY, lies within its
/// container section. The layer pitches are sums of decimals, so z gets a
/// rounding allowance.
constexpr bool fitsSection(const SND::Section& s, LengthMm zLo, LengthMm zHi, LengthMm halfX,
                           LengthMm halfY) {
    constexpr auto tol = 1e-6 * mm;
    return s.zStart - tol <= zLo && zHi <= s.zEnd + tol && halfX <= s.halfX && halfY <= s.halfY;
}

constexpr bool sectionsAreContiguous() {
    for (std::size_t i = 1; i < SND::k_sections.size(); ++i) {
        if (SND::k_sections.at(i).zStart != SND::k_sections.at(i - 1).zEnd) {
            return false;
        }
    }
    return SND::k_sections.front().zStart == -SND::s_halfZ &&
           SND::k_sections.back().zEnd == SND::s_halfZ;
}

constexpr bool sectionsWithinBounds() {
    return std::ranges::all_of(SND::k_sections, [](const SND::Section& s) {
        return s.halfX <= SND::s_halfX && s.halfY <= SND::s_halfY;
    });
}

static_assert(sectionsAreContiguous(),
              "the container sections must run without gaps over the full container length");
static_assert(sectionsWithinBounds(), "a container section is wider than s_halfX/s_halfY");
static_assert(s_veto_start >= -SND::s_halfZ - 1e-6 * mm &&
                  s_veto_start <= -SND::s_halfZ + 1e-6 * mm,
              "the SND container must be exactly as long as veto, target, MGC and HCAL");
static_assert(fitsSection(SND::k_sections[0], s_veto_start, s_veto_downstream_face,
                          0.5 * s_veto_bar_length, 0.5 * s_veto_plane_xy + s_veto_shift_y),
              "the staggered veto planes do not fit their container section");
static_assert(fitsSection(SND::k_sections[1], s_tgt_start, s_tgt_start + s_tgt_depth,
                          0.5 * s_tgt_plate_xy, 0.5 * s_tgt_plate_xy),
              "the target does not fit its container section");
static_assert(fitsSection(SND::k_sections[2], s_mgc_start, s_mgc_start + s_mgc_depth,
                          0.5 * s_mgc_plate_xy, 0.5 * s_mgc_plate_xy),
              "the MGC does not fit its container section");
// A fibre plane's envelope is one fibre diameter wider than its section.
static_assert(fitsSection(SND::k_sections[3], s_hcal_start, s_hcal_start + s_hcal_depth,
                          0.5 * s_hcal_section_xy[s_hcal_n_sections - 1] + s_hcal_fibre_diameter,
                          0.5 * s_hcal_section_xy[s_hcal_n_sections - 1] + s_hcal_fibre_diameter),
              "the HCAL does not fit its container section");
static_assert(SND::k_sections[3].zStart == s_hcal_start,
              "the HCAL container section must start where the HCAL does");
static_assert(s_tgt_n_layers % s_tgt_n_timing_layers == 0,
              "the target timing layers are not evenly spaced");
constexpr bool hcalSectionsTileExactly() {
    for (const auto xy : s_hcal_section_xy) {
        const int nTiles = static_cast<int>(units::ratio(xy / s_hcal_tile_xy));
        const int nFibres = static_cast<int>(units::ratio(xy / s_hcal_fibre_diameter));
        if (nTiles * s_hcal_tile_xy != xy || nFibres * s_hcal_fibre_diameter != xy) {
            return false;
        }
    }
    return true;
}
static_assert(hcalSectionsTileExactly(),
              "every HCAL section must hold a whole number of tiles and of fibres");

constexpr bool hcalIronFitsSections() {
    for (int s = 0; s < s_hcal_n_sections; ++s) {
        if (gsl::at(s_hcal_section_iron_x, s) > gsl::at(s_hcal_section_xy, s)) {
            return false;
        }
    }
    return true;
}
static_assert(hcalIronFitsSections(), "an HCAL iron plate is wider than its section");

/// Place one shared log volume as a child with a per-instance name, copy id,
/// and position.
void placeChild(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoLogVol>& log,
                const std::string& name, int id, LengthMm x, LengthMm y, LengthMm z) {
    mother.add(make_intrusive<GeoNameTag>(name));
    mother.add(make_intrusive<GeoIdentifierTag>(id));
    mother.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(gm(x), gm(y), gm(z))));
    mother.add(make_intrusive<GeoPhysVol>(log));
}

/// Build the upstream PVT veto: three planes of seven bars, laid out working
/// upstream from @p zDownstreamFace (planes 0/1 horizontal and staggered in
/// Y, plane 2 vertical).
void buildVeto(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoMaterial>& pvt,
               LengthMm zDownstreamFace) {
    const double halfL = 0.5 * gm(s_veto_bar_length);
    const double halfW = 0.5 * gm(s_veto_bar_width);
    const double halfT = 0.5 * gm(s_veto_bar_thickness);

    const auto horizLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/veto/bar_h", make_intrusive<GeoBox>(halfL, halfW, halfT), pvt);
    const auto vertLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/veto/bar_v", make_intrusive<GeoBox>(halfW, halfL, halfT), pvt);

    const std::array<LengthMm, 3> zc = {
        zDownstreamFace - 2.5 * s_veto_bar_thickness - 2.0 * s_veto_plane_gap,
        zDownstreamFace - 1.5 * s_veto_bar_thickness - 1.0 * s_veto_plane_gap,
        zDownstreamFace - 0.5 * s_veto_bar_thickness};
    const std::array<LengthMm, 3> yShift = {+s_veto_shift_y, -s_veto_shift_y, 0.0 * mm};

    for (int p = 0; p < 3; ++p) {
        const bool vertical = (p == 2);
        for (int b = 0; b < s_veto_n_bars; ++b) {
            const LengthMm stack =
                -0.5 * s_veto_plane_xy + 0.5 * s_veto_bar_width + b * s_veto_bar_width;
            const LengthMm x = vertical ? stack : 0.0 * mm;
            const LengthMm y = vertical ? 0.0 * mm : stack + yShift.at(p);
            const std::string name =
                std::string(kBase) + "/veto/P" + std::to_string(p) + "_B" + std::to_string(b);
            placeChild(mother, vertical ? vertLog : horizLog, name, (p * 10) + b, x, y, zc.at(p));
        }
    }
}

/// Build the silicon/tungsten target: 120 layers of a tungsten plate followed
/// by an X and a Y silicon plane, placed directly in the container starting at
/// @p zStart. A timing layer (a silicon station and an air gap) follows every
/// 40th layer; the timing planes are numbered 0-2.
void buildTarget(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoMaterial>& tungsten,
                 const GeoIntrusivePtr<const GeoMaterial>& silicon, LengthMm zStart) {
    const double halfXY = 0.5 * gm(s_tgt_plate_xy);
    const auto wLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/target/W_plate",
        make_intrusive<GeoBox>(halfXY, halfXY, 0.5 * gm(s_tgt_w)), tungsten);
    const auto siXLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/target/Si_X",
        make_intrusive<GeoBox>(halfXY, halfXY, 0.5 * gm(s_tgt_si)), silicon);
    const auto siYLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/target/Si_Y",
        make_intrusive<GeoBox>(halfXY, halfXY, 0.5 * gm(s_tgt_si)), silicon);
    const auto timingLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/target/Timing_Si",
        make_intrusive<GeoBox>(halfXY, halfXY, 0.5 * gm(s_tgt_timing_si)), silicon);

    LengthMm z = zStart;
    int timingId = 0;
    for (int l = 0; l < s_tgt_n_layers; ++l) {
        const std::string tag = std::string(kBase) + "/target/L" + std::to_string(l);
        placeChild(mother, wLog, tag + "/W", l, 0.0 * mm, 0.0 * mm, z + 0.5 * s_tgt_w);
        z += s_tgt_w + s_tgt_w_si_gap;
        placeChild(mother, siXLog, tag + "/Si_X", l, 0.0 * mm, 0.0 * mm, z + 0.5 * s_tgt_si);
        z += s_tgt_si + s_tgt_si_si_gap;
        placeChild(mother, siYLog, tag + "/Si_Y", l, 0.0 * mm, 0.0 * mm, z + 0.5 * s_tgt_si);
        z += s_tgt_si + s_tgt_w_si_gap;
        if ((l + 1) % (s_tgt_n_layers / s_tgt_n_timing_layers) == 0) {  // after L39, L79, L119
            placeChild(mother, timingLog, tag + "/Timing_Si", timingId++, 0.0 * mm, 0.0 * mm,
                       z + 0.5 * s_tgt_timing_si);
            z += s_tgt_timing_si + s_tgt_timing_air;
        }
    }
}

/// Build the medium-granularity calorimeter: 10 layers of a tungsten plate
/// followed by a silicon station, placed directly in the container
/// starting at @p zStart.
void buildMGC(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoMaterial>& tungsten,
              const GeoIntrusivePtr<const GeoMaterial>& silicon, LengthMm zStart) {
    const double halfXY = 0.5 * gm(s_mgc_plate_xy);
    const auto wLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/mgc/W_plate",
        make_intrusive<GeoBox>(halfXY, halfXY, 0.5 * gm(s_mgc_w)), tungsten);
    const auto siStationLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/mgc/Si_Station",
        make_intrusive<GeoBox>(halfXY, halfXY, 0.5 * gm(s_mgc_si)), silicon);

    LengthMm z = zStart;
    for (int l = 0; l < s_mgc_n_layers; ++l) {
        const std::string tag = std::string(kBase) + "/mgc/L" + std::to_string(l);
        placeChild(mother, wLog, tag + "/W", l, 0.0 * mm, 0.0 * mm, z + 0.5 * s_mgc_w);
        z += s_mgc_w + s_mgc_w_si_gap;
        placeChild(mother, siStationLog, tag + "/Si_Station", l, 0.0 * mm, 0.0 * mm,
                   z + 0.5 * s_mgc_si);
        z += s_mgc_si + s_mgc_w_si_gap;
    }
}

/// Build one scintillating-fibre plane: an air envelope filled with individual
/// polystyrene fibres in two staggered sub-layers. Fibres run along X (X plane,
/// measuring Y) or along Y (Y plane, measuring X). @p envLog is the shared
/// per-section envelope log volume and @p fibrePhys the shared per-section fibre
/// physical volume.
///
/// Every plane of one orientation in a section is identical, so the plane is
/// built once per section and orientation and placed in all 14 layers with
/// placeFibrePlane(). GeoModel's Geant4 conversion makes one logical volume
/// per filled envelope, so the fibres then exist once per section and
/// orientation in Geant4 too, rather than once per plane. The fibres are named
/// `{sTag}/FibreX` (or `FibreY`); the layer comes from the envelope's placement.
GeoIntrusivePtr<GeoPhysVol> makeFibrePlane(const GeoIntrusivePtr<const GeoLogVol>& envLog,
                                           const GeoIntrusivePtr<const GeoPhysVol>& fibrePhys,
                                           bool isX, LengthMm section_XY, const std::string& sTag) {
    const LengthMm r = 0.5 * s_hcal_fibre_diameter;
    const LengthMm d = s_hcal_fibre_diameter;
    const LengthMm halfXY = 0.5 * section_XY;
    const LengthMm envHalfZ = s_hcal_fibre_sublayers * r;  // 0.25 mm

    const std::string fibreName = sTag + (isX ? "/FibreX" : "/FibreY");
    const auto envPhys = make_intrusive<GeoPhysVol>(envLog);

    // Tube axis is Z; rotate it to lie along X (X plane) or Y (Y plane).
    // NOLINTBEGIN(cppcoreguidelines-slicing): the GeoTrf subclasses add no data, only a vtable
    const GeoTrf::Transform3D rot =
        isX ? GeoTrf::Transform3D(GeoTrf::RotateY3D(gm(-90.0 * units::deg)))  // Z → X
            : GeoTrf::Transform3D(GeoTrf::RotateX3D(gm(90.0 * units::deg)));  // Z → Y
    // NOLINTEND(cppcoreguidelines-slicing)

    const int nFibres = static_cast<int>(units::ratio(2.0 * halfXY / d));

    // Every fibre is geometrically identical, so a single shared fibre physical
    // volume (@p fibrePhys, shared across every plane in the section) is placed
    // nFibres times per sub-layer via a GeoSerialTransformer: O(nFibres) tree
    // nodes collapse to one. The unit step is 1 mm along the measuring axis
    // (Y for an X plane, X for a Y plane); Pow(step, i) advances by i·d. The
    // genfunction owns its own double math (rule: doubles through GeoGenfun),
    // so the fibre positions convert to GeoModel units up front.
    // GeoSerialIdentifier reproduces the original continuous channel numbering
    // (sub-layer 1 continues after sub-layer 0).
    // NOLINTBEGIN(cppcoreguidelines-slicing): the GeoTrf subclasses add no data, only a vtable
    const GeoTrf::Transform3D unitStep =
        isX ? GeoTrf::Transform3D(GeoTrf::Translate3D(0.0, gm(1.0 * mm), 0.0))
            : GeoTrf::Transform3D(GeoTrf::Translate3D(gm(1.0 * mm), 0.0, 0.0));
    // NOLINTEND(cppcoreguidelines-slicing)

    for (int sub = 0; sub < s_hcal_fibre_sublayers; ++sub) {
        const LengthMm localZ = -envHalfZ + r + sub * d;
        const LengthMm stagger = (sub == 1) ? r : 0.0 * mm;
        const double start = gm(-halfXY + r + stagger);

        const GeoGenfun::Variable i;
        GeoGenfun::GENFUNCTION pos = start + gm(d) * i;  // fibre centre along measuring axis
        GeoXF::TRANSFUNCTION fibreXF =
            // NOLINTNEXTLINE(cppcoreguidelines-slicing): Translate3D adds only a vtable
            GeoTrf::Transform3D(GeoTrf::Translate3D(0.0, 0.0, gm(localZ))) *
            GeoXF::Pow(unitStep, pos) * rot;

        envPhys->add(make_intrusive<GeoNameTag>(fibreName));
        envPhys->add(make_intrusive<GeoSerialIdentifier>(sub * nFibres));
        envPhys->add(make_intrusive<GeoSerialTransformer>(fibrePhys, &fibreXF, nFibres));
    }
    return envPhys;
}

/// Place a fibre plane built by makeFibrePlane() in @p mother as
/// `{lTag}/FibreX` (or `FibreY`), with its upstream face at @p zFront.
void placeFibrePlane(GeoVPhysVol& mother, const GeoIntrusivePtr<GeoPhysVol>& plane, bool isX,
                     LengthMm zFront, const std::string& lTag) {
    const LengthMm envHalfZ = s_hcal_fibre_sublayers * 0.5 * s_hcal_fibre_diameter;
    mother.add(make_intrusive<GeoNameTag>(lTag + (isX ? "/FibreX" : "/FibreY")));
    mother.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(0.0, 0.0, gm(zFront + envHalfZ))));
    mother.add(plane);
}

/// Place the nTiles × nTiles polystyrene tile grid of one HCAL layer, centred
/// at @p zc, as `{lTag}/tile_{col}_{row}`; copy ids continue from @p tileId.
void placeTileGrid(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoLogVol>& tileLog,
                   LengthMm section_XY, LengthMm zc, const std::string& lTag, int& tileId) {
    const int nTiles = static_cast<int>(std::lround(units::ratio(section_XY / s_hcal_tile_xy)));
    const LengthMm tileHalf = 0.5 * s_hcal_tile_xy;
    for (int row = 0; row < nTiles; ++row) {
        const LengthMm y = -0.5 * section_XY + tileHalf + row * s_hcal_tile_xy;
        for (int col = 0; col < nTiles; ++col) {
            const LengthMm x = -0.5 * section_XY + tileHalf + col * s_hcal_tile_xy;
            const std::string name =
                lTag + "/tile_" + std::to_string(col) + "_" + std::to_string(row);
            placeChild(mother, tileLog, name, tileId++, x, y, zc);
        }
    }
}

/// Build the HCAL: three transverse sections of 14 layers each, every layer an
/// iron absorber, an X and a Y scintillating-fibre plane (individual fibres in
/// two staggered sub-layers), and a polystyrene tile grid, starting at
/// @p zStart.
void buildHCal(GeoVPhysVol& mother, const GeoIntrusivePtr<const GeoMaterial>& air,
               const GeoIntrusivePtr<const GeoMaterial>& iron,
               const GeoIntrusivePtr<const GeoMaterial>& polystyrene,
               const GeoIntrusivePtr<const GeoMaterial>& steel, LengthMm zStart) {
    // Tile shape is section-independent → one shared log volume.
    const auto tileLog = make_intrusive<GeoLogVol>(
        std::string(kBase) + "/hcal/tile",
        make_intrusive<GeoBox>(0.5 * gm(s_hcal_tile_xy), 0.5 * gm(s_hcal_tile_xy),
                               0.5 * gm(s_hcal_tile_thickness)),
        polystyrene);

    const LengthMm r = 0.5 * s_hcal_fibre_diameter;
    const LengthMm envHalfZ = s_hcal_fibre_sublayers * r;

    LengthMm z = zStart;
    int tileId = 0;

    for (int s = 0; s < s_hcal_n_sections; ++s) {
        // iron gets wider in x from one section to the next,
        // and steel fills the rest of the section on both sides
        const LengthMm iron_section_X = gsl::at(s_hcal_section_iron_x, s);
        const double iron_halfX = 0.5 * gm(iron_section_X);

        const LengthMm section_XY = gsl::at(s_hcal_section_xy, s);
        const LengthMm steel_section_X = 0.5 * (section_XY - iron_section_X);
        const double steel_halfX = 0.5 * gm(steel_section_X);

        const double halfXY = 0.5 * gm(section_XY);
        // Fibre-plane air envelope is one fibre diameter larger than the section
        // so the staggered sub-layer is fully contained.
        const double envHalfXY = gm(0.5 * section_XY + s_hcal_fibre_diameter);
        const std::string sTag = std::string(kBase) + "/hcal/S" + std::to_string(s);

        // Per-section shared log volumes (reused across all 14 layers).
        const auto ironLog = make_intrusive<GeoLogVol>(
            sTag + "/Fe", make_intrusive<GeoBox>(iron_halfX, halfXY, 0.5 * gm(s_hcal_iron)), iron);
        GeoIntrusivePtr<const GeoLogVol> steelLog;
        if (steel_section_X > 0.0 * mm) {
            steelLog = make_intrusive<GeoLogVol>(
                sTag + "/steel_support",
                make_intrusive<GeoBox>(steel_halfX, halfXY, 0.5 * gm(s_hcal_iron)), steel);
        }
        const auto fibreEnvLog = make_intrusive<GeoLogVol>(
            sTag + "/Fibre_ENV", make_intrusive<GeoBox>(envHalfXY, envHalfXY, gm(envHalfZ)), air);
        const auto fibreLog = make_intrusive<GeoLogVol>(
            sTag + "/fibre", make_intrusive<GeoTube>(0.0, gm(r), halfXY), polystyrene);
        // One shared fibre physical volume placed by every plane in this section.
        const auto fibrePhys = make_intrusive<GeoPhysVol>(fibreLog);
        // One filled plane per orientation, placed in every layer of this section.
        const auto planeX = makeFibrePlane(fibreEnvLog, fibrePhys, /*isX=*/true, section_XY, sTag);
        const auto planeY = makeFibrePlane(fibreEnvLog, fibrePhys, /*isX=*/false, section_XY, sTag);

        for (int l = 0; l < s_hcal_n_layers; ++l) {
            const std::string lTag = sTag + "_L" + std::to_string(l);

            placeChild(mother, ironLog, lTag + "/Fe", l, 0.0 * mm, 0.0 * mm, z + 0.5 * s_hcal_iron);
            if (steelLog) {
                placeChild(mother, steelLog, lTag + "/steel_support", 2 * l,
                           -0.5 * (iron_section_X + steel_section_X), 0.0 * mm,
                           z + 0.5 * s_hcal_iron);
                placeChild(mother, steelLog, lTag + "/steel_support", (2 * l) + 1,
                           0.5 * (iron_section_X + steel_section_X), 0.0 * mm,
                           z + 0.5 * s_hcal_iron);
            }
            z += s_hcal_iron;
            placeFibrePlane(mother, planeX, /*isX=*/true, z, lTag);
            z += s_hcal_fibre_plane;
            placeFibrePlane(mother, planeY, /*isX=*/false, z, lTag);
            z += s_hcal_fibre_plane;

            placeTileGrid(mother, tileLog, section_XY, z + 0.5 * s_hcal_tile_thickness, lTag,
                          tileId);
            z += s_hcal_tile_thickness;
        }
    }
}

}  // namespace

/// Construct the factory against the shared materials catalogue.
NeutrinoDetectorFactory::NeutrinoDetectorFactory(Materials& materials) : m_materials(materials) {}

/// Resolve materials, create the air container, lay out the veto, target, MGC and
/// HCAL in beam order (flush with the downstream end), and return it.
GeoIntrusivePtr<GeoPhysVol> NeutrinoDetectorFactory::build() {
    const auto air = m_materials.requireMaterial("Air");
    const auto tungsten = m_materials.requireMaterial("Tungsten");
    const auto silicon = m_materials.requireMaterial("Silicon");
    const auto iron = m_materials.requireMaterial("Iron");
    const auto steel = m_materials.requireMaterial("Steel316L");
    const auto polystyrene = m_materials.requireMaterial("Polystyrene");
    const auto pvt = m_materials.requireMaterial("PVT");

    // The container is the union of its sections, one box per sub-detector.
    GeoIntrusivePtr<const GeoShape> container;
    for (const Section& section : k_sections) {
        const auto box = make_intrusive<GeoBox>(gm(section.halfX), gm(section.halfY),
                                                gm(0.5 * (section.zEnd - section.zStart)));
        const GeoShape& placed =
            *box << GeoTrf::Translate3D(0.0, 0.0, gm(0.5 * (section.zStart + section.zEnd)));
        container = GeoIntrusivePtr<const GeoShape>{container ? &container->add(placed) : &placed};
    }
    const auto containerLog = make_intrusive<GeoLogVol>(kBase, container, air);
    const auto containerPhys = make_intrusive<GeoPhysVol>(containerLog);

    buildVeto(*containerPhys, pvt, s_veto_downstream_face);
    buildTarget(*containerPhys, tungsten, silicon, s_tgt_start);
    buildMGC(*containerPhys, tungsten, silicon, s_mgc_start);
    buildHCal(*containerPhys, air, iron, polystyrene, steel, s_hcal_start);

    return containerPhys;
}

REGISTER_SUBSYSTEM(NeutrinoDetectorFactory)

}  // namespace SHiP::geometry
