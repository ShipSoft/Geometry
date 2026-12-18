// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbConstants.h"
#include "SHiP/geometry/Units.h"

#include <cstddef>
#include <cstdint>

/**
 * @brief Ids and positions of the sensitive elements of CalorimeterLhcb.
 *
 * Every bar, fibre, pad and tile has an id of its own, unique in the whole
 * calorimeter. It is the Geant4 copy number of one placement:
 *
 * - Bars and pads carry it themselves, as serial ids (GeoSerialIdentifier).
 * - For a fibre it is on the cladding, also a serial id, and for a tile on the
 *   slot, a GeoIdentifierTag. The sensitive volumes, the fibre core and the
 *   tile, are one level below: read the copy number of their parent.
 *
 * The `id_depth` of the `sensitive_volumes` in the README says the same, 0 or
 * 1, and with them the id is the `SimHit::geometry_node_id` that aegir writes.
 * The digitisation and the reconstruction decode it here:
 *
 * @code
 * using namespace SHiP::geometry;
 * const int id = hit.geometry_node_id;
 * switch (calo_lhcb::elementOf(id)) {
 *     case calo_lhcb::Element::HcalTile: {
 *         const auto tile = calo_lhcb::hcalTile(id);
 *         // One photomultiplier reads all tiles of the cell (tile.x, tile.y).
 *         const auto centre = calo_lhcb::hcalCellCentre(tile.x, tile.y);
 *     }
 * }
 * @endcode
 *
 * Bits 28-30 of an id say what the element is, and the bits below hold its
 * indices. The layout is part of the interface: files written with it have to
 * stay readable, so do not change it within a configuration name.
 *
 * Positions are in the world frame, in mm.
 */
namespace SHiP::geometry::calo_lhcb {

/// What a sensitive volume is. 0 is not used, so that an id is never small
/// enough to be mistaken for the copy number of another volume.
enum class Element : std::uint8_t {
    EcalBar = 1,
    EcalFibre = 2,
    SpdPad = 3,
    HcalTile = 4,
    PsPad = 5,
};

/// A scintillator bar of the ECAL.
struct EcalBar {
    int moduleX;  ///< 0-1, increasing with x
    int moduleY;  ///< 0-2, increasing with y
    int layer;    ///< 0-45, index in kEcalReadout
    int bar;      ///< 0-35 (wide) or 0-215 (thin), increasing with x or y
    bool operator==(const EcalBar&) const = default;
};

/// A scintillating fibre of an ECAL HPL.
struct EcalFibre {
    int moduleX;   ///< 0-1, increasing with x
    int moduleY;   ///< 0-2, increasing with y
    int layer;     ///< 0-45, index in kEcalReadout
    int sublayer;  ///< 0-2, increasing with z
    int fibre;     ///< 0-1799 (0-1798 in sublayers 0 and 2), increasing with x or y
    bool operator==(const EcalFibre&) const = default;
};

/// A pad of the SPD or the PS.
struct Pad {
    int x;  ///< 0-39, increasing with x
    int y;  ///< 0-51, increasing with y
    bool operator==(const Pad&) const = default;
};

/// A scintillating tile of the HCAL. The readout cell is (x, y).
struct HcalTile {
    int x;      ///< 0-15, cell, increasing with x
    int y;      ///< 0-23, cell (LHCb module), increasing with y
    int layer;  ///< 0-25, tile layer in the cell, increasing with x
    int step;   ///< 0-5, along z; even in even layers, odd in odd ones
    bool operator==(const HcalTile&) const = default;
};

namespace detail {
/// One index inside an id: @c width bits starting at bit @c shift.
struct Field {
    std::uint32_t shift;
    std::uint32_t width;
    [[nodiscard]] constexpr std::uint32_t put(int value) const {
        return static_cast<std::uint32_t>(value) << shift;
    }
    [[nodiscard]] constexpr int get(int id) const {
        return static_cast<int>((static_cast<std::uint32_t>(id) >> shift) & ((1U << width) - 1U));
    }
    /// Number of different values it can hold.
    [[nodiscard]] constexpr int size() const { return static_cast<int>(1U << width); }
};

inline constexpr Field kElement{.shift = 28, .width = 3};

// The running index of a row of bars, fibres or pads is in the lowest bits, so
// that the ids in a row are consecutive.
inline constexpr Field kBar{.shift = 0, .width = 8};
inline constexpr Field kBarLayer{.shift = 8, .width = 6};
inline constexpr Field kBarModule{.shift = 14, .width = 3};

inline constexpr Field kFibre{.shift = 0, .width = 11};
inline constexpr Field kFibreSublayer{.shift = 11, .width = 2};
inline constexpr Field kFibreLayer{.shift = 13, .width = 6};
inline constexpr Field kFibreModule{.shift = 19, .width = 3};

inline constexpr Field kPadY{.shift = 0, .width = 6};
inline constexpr Field kPadX{.shift = 6, .width = 6};

inline constexpr Field kTileStep{.shift = 0, .width = 3};
inline constexpr Field kTileLayer{.shift = 3, .width = 5};
inline constexpr Field kTileY{.shift = 8, .width = 5};
inline constexpr Field kTileX{.shift = 13, .width = 4};

/// The id of element @p e whose indices are packed in @p indices. At most 31
/// bits are used, so it is never negative.
[[nodiscard]] constexpr int makeId(Element e, std::uint32_t indices) {
    return static_cast<int>(kElement.put(static_cast<int>(e)) | indices);
}

[[nodiscard]] constexpr int moduleNumber(int x, int y) {
    return (y * calo::kModuleNX) + x;
}

[[nodiscard]] constexpr int padId(Element plane, Pad p) {
    return makeId(plane, kPadX.put(p.x) | kPadY.put(p.y));
}

static_assert(calo::kModuleNX * calo::kModuleNY <= kBarModule.size() &&
                  calo::kModuleNX * calo::kModuleNY <= kFibreModule.size() &&
                  kEcalSensitiveLayers <= kBarLayer.size() &&
                  kEcalSensitiveLayers <= kFibreLayer.size() &&
                  calo::kThinPSBarCount <= kBar.size() && calo::kWidePVTBarCount <= kBar.size() &&
                  calo::kHplSublayers <= kFibreSublayer.size() &&
                  calo::fibresPerSublayer(1) <= kFibre.size(),
              "an ECAL index does not fit its field");
static_assert(kPadsX <= kPadX.size() && kPadsY <= kPadY.size(), "a pad does not fit its field");
static_assert(kHcalCellsX <= kTileX.size() && kHcalCellsY <= kTileY.size() &&
                  kHcalLayers <= kTileLayer.size() && kHcalSteps <= kTileStep.size(),
              "an HCAL index does not fit its field");
}  // namespace detail

// ── Ids ─────────────────────────────────────────────────────────────────────

[[nodiscard]] constexpr int id(const EcalBar& b) {
    return detail::makeId(Element::EcalBar,
                          detail::kBarModule.put(detail::moduleNumber(b.moduleX, b.moduleY)) |
                              detail::kBarLayer.put(b.layer) | detail::kBar.put(b.bar));
}

[[nodiscard]] constexpr int id(const EcalFibre& f) {
    return detail::makeId(Element::EcalFibre,
                          detail::kFibreModule.put(detail::moduleNumber(f.moduleX, f.moduleY)) |
                              detail::kFibreLayer.put(f.layer) |
                              detail::kFibreSublayer.put(f.sublayer) | detail::kFibre.put(f.fibre));
}

[[nodiscard]] constexpr int spdId(const Pad& p) {
    return detail::padId(Element::SpdPad, p);
}

[[nodiscard]] constexpr int psId(const Pad& p) {
    return detail::padId(Element::PsPad, p);
}

[[nodiscard]] constexpr int id(const HcalTile& t) {
    return detail::makeId(Element::HcalTile, detail::kTileX.put(t.x) | detail::kTileY.put(t.y) |
                                                 detail::kTileLayer.put(t.layer) |
                                                 detail::kTileStep.put(t.step));
}

/// What the element with this id is. Not one of the enumerators if the id is
/// from another subsystem, so give a switch over it a default.
[[nodiscard]] constexpr Element elementOf(int id) {
    return static_cast<Element>(detail::kElement.get(id));
}

/// The bar with this id; only for Element::EcalBar.
[[nodiscard]] constexpr EcalBar ecalBar(int id) {
    const int number = detail::kBarModule.get(id);
    return {.moduleX = number % calo::kModuleNX,
            .moduleY = number / calo::kModuleNX,
            .layer = detail::kBarLayer.get(id),
            .bar = detail::kBar.get(id)};
}

/// The fibre with this id; only for Element::EcalFibre.
[[nodiscard]] constexpr EcalFibre ecalFibre(int id) {
    const int number = detail::kFibreModule.get(id);
    return {.moduleX = number % calo::kModuleNX,
            .moduleY = number / calo::kModuleNX,
            .layer = detail::kFibreLayer.get(id),
            .sublayer = detail::kFibreSublayer.get(id),
            .fibre = detail::kFibre.get(id)};
}

/// The pad with this id; only for Element::SpdPad and Element::PsPad.
[[nodiscard]] constexpr Pad pad(int id) {
    return {.x = detail::kPadX.get(id), .y = detail::kPadY.get(id)};
}

/// The tile with this id; only for Element::HcalTile.
[[nodiscard]] constexpr HcalTile hcalTile(int id) {
    return {.x = detail::kTileX.get(id),
            .y = detail::kTileY.get(id),
            .layer = detail::kTileLayer.get(id),
            .step = detail::kTileStep.get(id)};
}

// ── Positions ───────────────────────────────────────────────────────────────

/// A point in the world frame.
struct Point {
    LengthMm x;
    LengthMm y;
    LengthMm z;
};

/// Centre of element @p index of a row of @p n, @p pitch apart and centred on 0.
[[nodiscard]] constexpr LengthMm inRow(int index, int n, LengthMm pitch) {
    return (index - (0.5 * (n - 1))) * pitch;
}

/// x centre of an ECAL module.
[[nodiscard]] constexpr LengthMm ecalModuleX(int moduleX) {
    return inRow(moduleX, calo::kModuleNX, calo::kPlateXY);
}

/// y centre of an ECAL module.
[[nodiscard]] constexpr LengthMm ecalModuleY(int moduleY) {
    return inRow(moduleY, calo::kModuleNY, calo::kPlateXY);
}

/// x centre of a pad.
[[nodiscard]] constexpr LengthMm padX(int x) {
    return inRow(x, kPadsX, kPadPitch);
}

/// y centre of a pad: the rows start at the bottom edge of the plane.
[[nodiscard]] constexpr LengthMm padY(int y) {
    return -0.5 * kPadPlaneY + (y + 0.5) * kPadPitch;
}

/// x centre of an HCAL cell.
[[nodiscard]] constexpr LengthMm hcalCellX(int x) {
    return inRow(x, kHcalCellsX, kHcalCellX);
}

/// y centre of an HCAL cell.
[[nodiscard]] constexpr LengthMm hcalCellY(int y) {
    return inRow(y, kHcalCellsY, kHcalRowPitch);
}

/// z centre of the HCAL's laminate, which holds the tiles.
inline constexpr LengthMm kHcalLaminateZ =
    kFrontZ + kHcalFront + kHcalFrontFace + 0.5 * kHcalLaminate;

namespace detail {
/// A point in an ECAL layer that lies @p across from the centre line of its
/// module, in the direction the layer measures, and @p dz behind its centre.
[[nodiscard]] constexpr Point inEcalLayer(int moduleX, int moduleY, int layer, LengthMm across,
                                          LengthMm dz) {
    const EcalLayer& l = kEcalReadout.at(static_cast<std::size_t>(layer));
    Point p{.x = ecalModuleX(moduleX), .y = ecalModuleY(moduleY), .z = kFrontZ + l.z + dz};
    if (runsAlongX(l.code)) {
        p.y += across;
    } else {
        p.x += across;
    }
    return p;
}
}  // namespace detail

/// Centre of a bar. The bar runs along X or Y (runsAlongX()) through it.
[[nodiscard]] constexpr Point centre(const EcalBar& b) {
    const bool wide = [&b] {
        const LayerCode code = kEcalReadout.at(static_cast<std::size_t>(b.layer)).code;
        return code == LayerCode::WidePVT_H || code == LayerCode::WidePVT_V;
    }();
    const LengthMm across = wide ? inRow(b.bar, calo::kWidePVTBarCount, calo::kWidePVTBarPitch)
                                 : inRow(b.bar, calo::kThinPSBarCount, calo::kThinPSBarPitch);
    return detail::inEcalLayer(b.moduleX, b.moduleY, b.layer, across, 0.0 * units::mm);
}

/// Centre of a fibre. The fibre runs along X or Y (runsAlongX()) through it.
[[nodiscard]] constexpr Point centre(const EcalFibre& f) {
    const auto inCasing = calo::fibreCentre(f.sublayer, f.fibre);
    return detail::inEcalLayer(f.moduleX, f.moduleY, f.layer, inCasing.across, inCasing.z);
}

/// Centre of an SPD pad.
[[nodiscard]] constexpr Point spdCentre(const Pad& p) {
    return {.x = padX(p.x), .y = padY(p.y), .z = kFrontZ + kSpdFront + 0.5 * kPadThickness};
}

/// Centre of a PS pad.
[[nodiscard]] constexpr Point psCentre(const Pad& p) {
    return {.x = padX(p.x), .y = padY(p.y), .z = kFrontZ + kPsFront + 0.5 * kPadThickness};
}

/// Centre of a tile.
[[nodiscard]] constexpr Point centre(const HcalTile& t) {
    return {.x = hcalCellX(t.x) + hcalLayerX(t.layer),
            .y = hcalCellY(t.y),
            .z = kHcalLaminateZ + hcalStepZ(t.step)};
}

/// Centre of the tiles of an HCAL readout cell.
[[nodiscard]] constexpr Point hcalCellCentre(int x, int y) {
    return {.x = hcalCellX(x), .y = hcalCellY(y), .z = kHcalLaminateZ};
}

// ── Compile-time checks ─────────────────────────────────────────────────────

static_assert(
    [] {
        constexpr EcalBar bar{.moduleX = 1, .moduleY = 2, .layer = 45, .bar = 215};
        constexpr EcalFibre fibre{
            .moduleX = 1, .moduleY = 2, .layer = 25, .sublayer = 1, .fibre = 1799};
        constexpr Pad corner{.x = kPadsX - 1, .y = kPadsY - 1};
        constexpr HcalTile tile{.x = 15, .y = 23, .layer = 25, .step = 5};
        return elementOf(id(bar)) == Element::EcalBar && ecalBar(id(bar)) == bar &&
               elementOf(id(fibre)) == Element::EcalFibre && ecalFibre(id(fibre)) == fibre &&
               elementOf(spdId(corner)) == Element::SpdPad && pad(spdId(corner)) == corner &&
               elementOf(psId(corner)) == Element::PsPad && pad(psId(corner)) == corner &&
               elementOf(id(tile)) == Element::HcalTile && hcalTile(id(tile)) == tile;
    }(),
    "an id does not decode to the element it was made from");

// The channel centres of the standalone reconstruction (ChannelMap.h there).
static_assert(detail::near(hcalCellX(0), (-2100.8 + 131.3) * units::mm) &&
                  detail::near(hcalCellY(0), (-3150.9 + 131.0) * units::mm) &&
                  detail::near(hcalCellY(23), (3150.9 - 131.0) * units::mm) &&
                  detail::near(padX(0), -2340.0 * units::mm) &&
                  detail::near(padY(0), (-3151.2 + 60.0) * units::mm),
              "a channel is not where the standalone reconstruction has it");

}  // namespace SHiP::geometry::calo_lhcb
