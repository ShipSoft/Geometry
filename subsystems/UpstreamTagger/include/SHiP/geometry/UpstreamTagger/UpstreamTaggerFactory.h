// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/SubsystemDescriptor.h"
#include "SHiP/geometry/Units.h"

#include <GeoModelKernel/GeoFullPhysVol.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>

namespace SHiP::geometry {

class Materials;

/**
 * @brief Factory for the UpstreamTagger (upstream veto tagger) geometry.
 *
 * Builds the segmented "all-tile" upstream background tagger: a single plane
 * of polystyrene scintillator tiles, coplanar in Z, tiling the transverse
 * plane with two granularities:
 *
 *   - Fine   tiles: 20 × 20 mm² face, 20 mm pitch.
 *   - Coarse tiles: 40 × 40 mm² face, 40 mm pitch.
 *
 * The tiles are grouped into seven abutting regions (origin at the plane
 * centre; X horizontal, Y vertical, Z along the beam):
 *
 *      Y
 *      ^
 *   +3200 +------+------------------------------------+------+
 *         | EXT  |        COARSE band (top)           | EXT  |  y=[+200,+3200]
 *   +200  |      +--------+------------------+--------+      |
 *         | EXT  |  FINE  |  COARSE central  |  FINE  | EXT  |  y=[-200,+200]
 *   -200  |      +--------+------------------+--------+      |
 *         | EXT  |        COARSE band (bottom)        | EXT  |  y=[-3200,-200]
 *   -3200 +------+------------------------------------+------+
 *        -2200  -1000   -600              +600    +1000   +2200  -> X
 *
 * Tile counts: fine blocks 2 × 400, coarse central 300, coarse bands
 * 2 × 3750, extensions 2 × 19200  → 47 000 tiles, covering the full
 * 4.4 × 6.4 m container cross-section. Fine tiles are 5 mm
 * thick, coarse tiles 10 mm; both are centred on the same Z plane.
 *
 * The whole assembly is returned as a single GeoFullPhysVol container (air),
 * so the tagger keeps a sensitive tree-top. Each region's tiles are one
 * GeoSerialTransformer (expanded into per-tile placements in Geant4) named
 * "/SHiP/upstream_tagger/<region>/tile"; a tile is identified by its copy
 * number alone, tileCopyNumber(region, ix · nY + iy), which is unique across
 * the tagger with GeoModel's default conversion to Geant4 (see
 * s_tileCopyNumberStride). Downstream sensitive-detector assignment by name
 * can match the tile logical volumes, "/SHiP/upstream_tagger/fine_tile" and
 * "/SHiP/upstream_tagger/coarse_tile".
 *
 * The container envelope (half 2200 × 3200 × 80 mm) has the same dimensions
 * as the previous monolithic slab, so the subsystem-envelope consistency
 * checks still hold. DetectorBuilder places it at centre Z = 32 990 mm.
 */
class UpstreamTaggerFactory {
   public:
    explicit UpstreamTaggerFactory(Materials& materials);
    ~UpstreamTaggerFactory() = default;

    /**
     * @brief This subsystem's self-description (name, node, id, placement).
     *
     * Integration layout 2026-2 (EDMS 3287817 v2): 0.4 m slot from 32.67
     * to 33.07 m at the entrance of the decay volume. The 160 mm air container is
     * placed inside that slot with its rear face flush with the decay-volume
     * container (33.07 m), so it cannot sit exactly on the slot mid-plane. The
     * tile plane is at the container centre, 32.99 m.
     */
    static constexpr SubsystemDescriptor descriptor() {
        using units::gm;
        using units::m;
        return {.name = "UpstreamTagger",
                .node = "/SHiP/upstream_tagger",
                .id = 3,
                .x_mm = 0.0,
                .y_mm = 0.0,
                .z_mm = gm(32.99 * m),
                .isWorld = false};
    }
    /**
     * @brief Build the UpstreamTagger geometry.
     * @return The GeoFullPhysVol tile-plane container.
     */
    [[nodiscard]] GeoIntrusivePtr<GeoFullPhysVol> build();

    // ── Container envelope (mm) ─────────────────────────────────────────
    // The GDML statbox (440 × 640 × 16 cm). This is wider than the EDMS
    // envelope (0.75 × 1.60 m half-sizes); Layout.h records the deviation.
    static constexpr auto s_halfX = 2200.0 * units::mm;
    static constexpr auto s_halfY = 3200.0 * units::mm;
    static constexpr auto s_halfZ = 80.0 * units::mm;

    // ── Tile geometry (mm) ──────────────────────────────────────────────
    static constexpr auto s_fineThickness = 5.0 * units::mm;  ///< full Z thickness of fine tiles
    static constexpr auto s_coarseThickness =
        10.0 * units::mm;  ///< full Z thickness of coarse tiles
    static constexpr auto s_fineFace =
        20.0 * units::mm;  ///< fine tile full transverse size = pitch
    static constexpr auto s_coarseFace =
        40.0 * units::mm;  ///< coarse tile full transverse size = pitch

    // ── Tile copy numbers ───────────────────────────────────────────────
    /// A tile's copy number is `region * s_tileCopyNumberStride + k`: region
    /// is its region's index (0-6, also the region envelope's copy number)
    /// and k = ix · nY + iy its place in the region's grid. It is unique
    /// across the tagger, so the tile's copy number alone identifies a hit.
    /// This holds for GeoModel's default conversion to Geant4. With
    /// VolumeBuilder::SetParam(true) the region offset is lost and the tiles
    /// of every region are numbered from 0.
    static constexpr int s_tileCopyNumberStride = 100000;

    static constexpr int tileCopyNumber(int region, int tile) {
        return (region * s_tileCopyNumberStride) + tile;
    }
    static constexpr int regionOfTileCopyNumber(int copyNumber) {
        return copyNumber / s_tileCopyNumberStride;
    }
    static constexpr int tileOfTileCopyNumber(int copyNumber) {
        return copyNumber % s_tileCopyNumberStride;
    }

   private:
    Materials& m_materials;
};

}  // namespace SHiP::geometry
