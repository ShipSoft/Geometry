// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"
#include "SHiP/geometry/Units.h"

#include <array>
#include <cstddef>

/**
 * @brief Dimensions and layer positions of the calorimeter with the LHCb-type
 * HCAL.
 *
 * Seen along the beam, with 10 mm of air between the items:
 *
 *   SplitCal ECAL (1820 mm) | lead 56 | iron 500 | SPD | HCAL 1655 |
 *   iron 1500 | PS
 *
 * The numbers come from the standalone simulation of the unified calorimeter
 * (CaloLayout.h, HCalWallConfig.h, SpdPsGrid.h and calo.cfg there). Distances
 * within the stack are the same; the stack as a whole sits 1986 mm further
 * downstream, with its front at the ECAL front face of integration layout
 * 2026-2, because station 4 and the timing detector are where it was.
 *
 * The bars and fibres have the dimensions of the Calorimeter subsystem and
 * take them from there. The layer sequence and the thickness of the HPLs do
 * not: see kEcalLayers.
 *
 * Positions and ids of the readout elements are in CalorimeterLhcbChannels.h.
 * Neither header includes GeoModel volumes, so the digitisation and the
 * reconstruction can use them as they are.
 */
namespace SHiP::geometry::calo_lhcb {

using calo::LayerCode;
using units::LengthMm;

// ── ECAL (SplitCal) ─────────────────────────────────────────────────────────

/// Thickness of an HPL casing; the Calorimeter subsystem has 10 mm.
inline constexpr auto kHplThickness = 50.0 * units::mm;

/**
 * @brief ECAL layer sequence: 21.4 X0 of lead, with the 1 m split after 5.3.
 *
 * It has three pairs of HPLs where Calorimeter has four, and in each pair the
 * fibres along X come first.
 */
inline constexpr auto kEcalLayers = [] {
    using enum LayerCode;
    return std::array{
        // clang-format off
    Absorber, WidePVT_H, Absorber, WidePVT_V, Absorber, ThinPS_H, Absorber, ThinPS_V,
    Absorber, WidePVT_H, Absorber, WidePVT_V, Absorber, ThinPS_H, Absorber, ThinPS_V,
    Absorber, WidePVT_H, Absorber, WidePVT_V,
    FibreHPL_X, FibreHPL_Y, AirGap,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    FibreHPL_X, FibreHPL_Y,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    FibreHPL_X, FibreHPL_Y,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    Absorber, ThinPS_H, Absorber, ThinPS_V, Absorber, WidePVT_H, Absorber, WidePVT_V,
    Absorber, ThinPS_H, Absorber, ThinPS_V,
        // clang-format on
    };
}();

/// Thickness of one layer along z.
[[nodiscard]] constexpr LengthMm ecalLayerThickness(LayerCode code) {
    switch (code) {
        case LayerCode::FibreHPL_X:
        case LayerCode::FibreHPL_Y:
            return kHplThickness;
        default:
            return calo::layerThickness(code, calo::kLeadThickness);
    }
}

/// The layer is read out: bars or fibres, not lead or air.
[[nodiscard]] constexpr bool isSensitive(LayerCode code) {
    return code != LayerCode::Absorber && code != LayerCode::AirGap;
}

/// The layer consists of fibres rather than bars.
[[nodiscard]] constexpr bool isFibreLayer(LayerCode code) {
    return code == LayerCode::FibreHPL_X || code == LayerCode::FibreHPL_Y;
}

/// The bars or fibres run along X, so the layer measures y. Otherwise they run
/// along Y and it measures x.
[[nodiscard]] constexpr bool runsAlongX(LayerCode code) {
    return code == LayerCode::WidePVT_H || code == LayerCode::ThinPS_H ||
           code == LayerCode::FibreHPL_X;
}

inline constexpr int kEcalSensitiveLayers = [] {
    int n = 0;
    for (const LayerCode code : kEcalLayers) {
        n += isSensitive(code) ? 1 : 0;
    }
    return n;
}();

/// A read-out ECAL layer. Its index in kEcalReadout is the `layer` of the ids.
struct EcalLayer {
    LayerCode code;
    LengthMm z;  ///< centre, from the ECAL front face
};

/// The bar and fibre layers of one module, from upstream.
inline constexpr auto kEcalReadout = [] {
    std::array<EcalLayer, static_cast<std::size_t>(kEcalSensitiveLayers)> layers{};
    std::size_t n = 0;
    LengthMm front = 0.0 * units::mm;
    for (const LayerCode code : kEcalLayers) {
        const LengthMm thickness = ecalLayerThickness(code);
        if (isSensitive(code)) {
            layers.at(n) = EcalLayer{.code = code, .z = front + 0.5 * thickness};
            ++n;
        }
        front += thickness;
    }
    return layers;
}();

/// Depth of the ECAL, the split included.
inline constexpr LengthMm kEcalDepth = [] {
    LengthMm depth = 0.0 * units::mm;
    for (const LayerCode code : kEcalLayers) {
        depth += ecalLayerThickness(code);
    }
    return depth;
}();

// ── SPD and PS ──────────────────────────────────────────────────────────────

inline constexpr auto kPadThickness = 15.0 * units::mm;
inline constexpr auto kPadPitch = 120.0 * units::mm;
/// The pads are 2 µm smaller than their pitch, so that they do not touch.
inline constexpr auto kPadClearance = 0.002 * units::mm;
inline constexpr int kPadsX = 40;
inline constexpr int kPadsY = 52;
inline constexpr auto kPadPlaneX = kPadsX * kPadPitch;  // 4800 mm
/// Height of a plane's envelope: 62.4 mm more than its 52 rows, which start at
/// the bottom edge.
inline constexpr auto kPadPlaneY = 6302.4 * units::mm;

// ── HCAL ────────────────────────────────────────────────────────────────────
//
//  24 LHCb outer modules lying on their side, one above the other. A module is
//  16 readout cells wide and one high, and the plates and tiles in it stand
//  parallel to the beam.

inline constexpr int kHcalCellsX = 16;
inline constexpr int kHcalCellsY = 24;                   // modules
inline constexpr auto kHcalCellX = 262.6 * units::mm;    // 13 periods
inline constexpr auto kHcalCellY = 262.0 * units::mm;    // module height
inline constexpr auto kHcalModuleGap = 0.6 * units::mm;  // between two modules
inline constexpr auto kHcalRowPitch = kHcalCellY + kHcalModuleGap;
inline constexpr auto kHcalX = kHcalCellsX * kHcalCellX;  // 4201.6 mm
inline constexpr auto kHcalY =
    kHcalCellsY * kHcalCellY + (kHcalCellsY - 1) * kHcalModuleGap;  // 6301.8 mm
inline constexpr auto kHcalDepth = 1655.0 * units::mm;

// Along z: front face, laminate of plates and tiles, back face, back holder.
inline constexpr int kHcalSteps = 6;
inline constexpr auto kHcalStepLength = 200.0 * units::mm;
inline constexpr auto kHcalFrontFace = 19.0 * units::mm;
inline constexpr auto kHcalLaminate = kHcalSteps * kHcalStepLength;  // 1200 mm
inline constexpr auto kHcalBackFace = 64.8 * units::mm;
/// The holder, the tubes and the photomultipliers, taken as solid iron.
inline constexpr auto kHcalBackHolder =
    kHcalDepth - kHcalFrontFace - kHcalLaminate - kHcalBackFace;  // 371.2 mm

// Across x, one 20.2 mm period is: plate 6 | layer A 4 | plate 6 | layer B 4 |
// air 0.2. Each tile layer is iron spacers with a tile in every other step:
// steps 0, 2, 4 in layer A and 1, 3, 5 in layer B.
inline constexpr int kHcalPeriods = 13;
inline constexpr auto kHcalPeriod = 20.2 * units::mm;
inline constexpr auto kHcalPlateX = 6.0 * units::mm;
inline constexpr auto kHcalPlateY = 260.0 * units::mm;
inline constexpr auto kHcalLayerX = 4.0 * units::mm;
inline constexpr auto kHcalSpacerY = 256.6 * units::mm;
inline constexpr auto kHcalSlotLength = 198.0 * units::mm;
inline constexpr auto kHcalTileX = 3.0 * units::mm;
inline constexpr auto kHcalTileY = 256.0 * units::mm;
inline constexpr auto kHcalTileLength = 197.0 * units::mm;
inline constexpr int kHcalLayers = 2 * kHcalPeriods;  // per cell
inline constexpr int kHcalTilesPerLayer = kHcalSteps / 2;

/// Radii of the calibration holes, which run along x through the middle of
/// every step.
inline constexpr auto kHcalPlateHoleRadius = 5.7 * units::mm;
inline constexpr auto kHcalTileHoleRadius = 4.75 * units::mm;

/// Step of the @p n th tile of tile layer @p layer. Even layers are A.
[[nodiscard]] constexpr int hcalTileStep(int layer, int n) {
    return (2 * n) + (layer % 2);
}

/// z centre of a step, from the centre of the laminate.
[[nodiscard]] constexpr LengthMm hcalStepZ(int step) {
    return (step - (0.5 * (kHcalSteps - 1))) * kHcalStepLength;
}

/// x centre of the master plate in front of tile layer @p layer, from the
/// centre of the cell.
[[nodiscard]] constexpr LengthMm hcalPlateX(int layer) {
    return -0.5 * kHcalCellX + (layer / 2) * kHcalPeriod +
           (layer % 2) * (kHcalPlateX + kHcalLayerX) + 0.5 * kHcalPlateX;
}

/// x centre of tile layer @p layer, from the centre of the cell.
[[nodiscard]] constexpr LengthMm hcalLayerX(int layer) {
    return hcalPlateX(layer) + 0.5 * (kHcalPlateX + kHcalLayerX);
}

// ── Passive absorbers ───────────────────────────────────────────────────────

inline constexpr auto kFrontLeadThickness = 56.0 * units::mm;   // behind the ECAL
inline constexpr auto kFrontIronThickness = 500.0 * units::mm;  // in front of the SPD
inline constexpr auto kBackIronThickness = 1500.0 * units::mm;  // in front of the PS
inline constexpr auto kAbsorberHalfX = 2099.75 * units::mm;
inline constexpr auto kAbsorberHalfY = 3151.2 * units::mm;

// ── The stack: front faces, from the front of the container ─────────────────

inline constexpr auto kStackGap = 10.0 * units::mm;
/// The space kept for the ECAL; a shorter one would leave the rest of it empty
/// and nothing behind it would move.
inline constexpr auto kEcalSlotDepth = 1820.0 * units::mm;

inline constexpr LengthMm kLeadFront = kEcalSlotDepth + kStackGap;
inline constexpr LengthMm kFrontIronFront = kLeadFront + kFrontLeadThickness + kStackGap;
inline constexpr LengthMm kSpdFront = kFrontIronFront + kFrontIronThickness + kStackGap;
inline constexpr LengthMm kHcalFront = kSpdFront + kPadThickness + kStackGap;
inline constexpr LengthMm kBackIronFront = kHcalFront + kHcalDepth + kStackGap;
inline constexpr LengthMm kPsFront = kBackIronFront + kBackIronThickness + kStackGap;
inline constexpr LengthMm kStackDepth = kPsFront + kPadThickness;

// ── Container ───────────────────────────────────────────────────────────────

/// World z of the container's front face, which is the ECAL's.
inline constexpr LengthMm kFrontZ = 96870.0 * units::mm;
/// Half-sizes: 1 mm more than the SPD and PS in x and the ECAL in y, and
/// exactly as deep as the stack.
inline constexpr LengthMm kContainerHalfX = 2401.0 * units::mm;
inline constexpr LengthMm kContainerHalfY = 3241.0 * units::mm;
inline constexpr LengthMm kContainerHalfZ = 0.5 * kStackDepth;
inline constexpr LengthMm kContainerCentreZ = kFrontZ + kContainerHalfZ;

// ── Compile-time checks ─────────────────────────────────────────────────────

namespace detail {
[[nodiscard]] constexpr bool near(LengthMm a, LengthMm b) {
    constexpr auto tolerance = 1e-6 * units::mm;
    return a - b < tolerance && b - a < tolerance;
}
}  // namespace detail

static_assert(kEcalLayers.size() == 87, "transcription guard: 80 lead and bars, 6 HPLs, 1 split");
static_assert(kEcalSensitiveLayers == 46, "transcription guard: 40 bar layers and 6 HPLs");
static_assert(detail::near(kEcalDepth, kEcalSlotDepth), "the ECAL must fill its slot");
static_assert(calo::hplMinCasingZ() <= kHplThickness, "the fibres do not fit the HPL casing");
// The standalone simulation has its ECAL front at 94884 mm, and from there:
static_assert(detail::near(kSpdFront + 0.5 * kPadThickness, (97297.5 - 94884.0) * units::mm),
              "the SPD is not where the standalone simulation has it");
static_assert(detail::near(kHcalFront, (97315.0 - 94884.0) * units::mm),
              "the HCAL is not where the standalone simulation has it");
static_assert(detail::near(kPsFront + 0.5 * kPadThickness, (100497.5 - 94884.0) * units::mm),
              "the PS is not where the standalone simulation has it");
static_assert(detail::near(kStackDepth, 5621.0 * units::mm), "the stack is 5621 mm deep");
static_assert(detail::near(kHcalPeriods* kHcalPeriod, kHcalCellX), "the periods fill a cell");
static_assert(detail::near(kHcalBackHolder, 371.2 * units::mm), "the HCAL back holder");
static_assert(kHcalTileLength < kHcalSlotLength && kHcalTileX < kHcalLayerX &&
                  kHcalTileY < kHcalSpacerY,
              "a tile does not fit its slot");
static_assert(0.5 * kHcalSlotLength + kHcalPlateHoleRadius < kHcalStepLength,
              "a calibration hole in a spacer cuts into the next slot");
static_assert(0.5 * kPadPlaneX < kContainerHalfX && 0.5 * kHcalX < kContainerHalfX &&
                  kAbsorberHalfX < kContainerHalfX &&
                  0.5 * calo::kModuleNX * calo::kPlateXY < kContainerHalfX,
              "something is wider than the container");
static_assert(0.5 * kPadPlaneY < kContainerHalfY && 0.5 * kHcalY < kContainerHalfY &&
                  kAbsorberHalfY < kContainerHalfY &&
                  0.5 * calo::kModuleNY * calo::kPlateXY < kContainerHalfY,
              "something is taller than the container");
static_assert(kPadsY * kPadPitch < kPadPlaneY, "the pads are taller than their plane");

}  // namespace SHiP::geometry::calo_lhcb
