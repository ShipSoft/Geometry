# UpstreamTagger

Upstream background tagger (UBT).

## Description

The UpstreamTagger sits just upstream of the decay vessel and tags charged
particles entering from the target/muon-shield region. It is implemented as a
single plane of polystyrene scintillator **tiles**, coplanar in Z, replacing
the previous monolithic slab.

Two tile granularities are used:

- **Fine** tiles — 20 × 20 mm² face, 20 mm pitch — in the central beam region
  and the two side extensions, where occupancy is highest.
- **Coarse** tiles — 40 × 40 mm² face, 40 mm pitch — in the outer bands and the
  central horizontal strip.

The tiles are grouped into seven abutting regions (origin at the plane centre;
X horizontal, Y vertical, Z along the beam):

```
   Y
   ^
+3200 +------+------------------------------------+------+
      | EXT  |        COARSE band (top)           | EXT  |  y=[+200,+3200]
+200  |      +--------+------------------+--------+      |
      | EXT  |  FINE  |  COARSE central  |  FINE  | EXT  |  y=[-200,+200]
-200  |      +--------+------------------+--------+      |
      | EXT  |        COARSE band (bottom)        | EXT  |  y=[-3200,-200]
-3200 +------+------------------------------------+------+
     -2200  -1000   -600              +600    +1000   +2200  -> X
```

Fine tiles are 5 mm thick and coarse tiles 10 mm thick; all are centred on
the same Z plane at the container centre. The plane
spans X ∈ [−2200, +2200] mm, Y ∈ [−3200, +3200] mm: the tiles cover the full
4.4 × 6.4 m container cross-section.

Each region's tile grid is a single `GeoSerialTransformer`, so the GeoModel
tree and the geometry database hold one node per region rather than one per
tile; the conversion to Geant4 expands it into one placement per tile. All
tiles of a region share the name `/SHiP/upstream_tagger/<region>/tile`, and
one tile volume per granularity is shared by all regions of it. A tile is
identified by its copy number alone,
`UpstreamTaggerFactory::tileCopyNumber(region, ix · nY + iy)` =
`region · 100000 + ix · nY + iy`, which is unique across the tagger. Here
`region` is the region's index in the table below (0-6, also the copy number
of its envelope), (ix, iy) the tile's column and row in the region's grid and
nY the number of rows; `regionOfTileCopyNumber()` and
`tileOfTileCopyNumber()` decode it. Tiles used to be named
`tile_<ix>_<iy>`: a sensitive detector or decoder that parses that name has
to use the copy number instead.

The copy numbers rely on GeoModel's default conversion to Geant4. With
`VolumeBuilder::SetParam(true)`, each region would become a
`G4PVParameterised`, which ignores the region offset and numbers the tiles of
every region from 0.

The tile logical volumes are `/SHiP/upstream_tagger/fine_tile` and
`/SHiP/upstream_tagger/coarse_tile`.

> [!NOTE]
> `tests/check_clashes.py` keys known clashes by volume name, and all tiles
> of a region now share one. An entry for one tile in `known_clashes.json`
> would therefore also hide a new clash of any other tile of that region.
> The check also reports only the deepest clash per name, so one reported tile
> clash can stand for several in the region.
> List tile clashes by region only once the whole region is meant to be
> covered.

The whole assembly is returned as a single `GeoFullPhysVol` container so the
tagger keeps a sensitive tree-top.

## Geometry tree

```
/SHiP/upstream_tagger (GeoFullPhysVol, Air, 4400 × 6400 × 160 mm)
 ├─ fine_left       (Air envelope)  → 20×20  fine   tiles   (Polystyrene)
 ├─ fine_right      (Air envelope)  → 20×20  fine   tiles
 ├─ coarse_central  (Air envelope)  → 30×10  coarse tiles
 ├─ coarse_top      (Air envelope)  → 50×75  coarse tiles
 ├─ coarse_bottom   (Air envelope)  → 50×75  coarse tiles
 ├─ ext_left        (Air envelope)  → 60×320 fine   tiles
 └─ ext_right       (Air envelope)  → 60×320 fine   tiles
```

Tile totals: fine 2 × 400 + 2 × 19 200 = 39 200; coarse 300 + 2 × 3 750 = 7 800;
**47 000 tiles** in total.

Position in world: z = 32 990 mm (inside the 32.67–33.07 m slot of integration layout 2026-2, EDMS 3287817 v2, with the rear face of the air container flush with the decay-volume container and the end of the slot at 33.07 m; the tiles are centred in the container).

## Materials

| Material    | Density    | Usage                          |
|-------------|------------|--------------------------------|
| Polystyrene | 1.05 g/cm³ | Scintillator tiles             |
| Air         | 1.29 mg/cm³| Container and region envelopes |

Both materials are already present in the central `Materials` catalogue
(Polystyrene was added with the calorimeter, Air is a base material), so this
subsystem adds none — consistent with the straw tracker, which likewise reuses
the shared catalogue.

## Tests

`test_upstreamtagger.cpp` exercises:

- `UBTHasSensitiveVolume` — the returned container is a `GeoVFullPhysVol`.
- `UBTHasSevenRegions` — the container holds the seven tile regions.
- `UBTTileCount` — the regions contain 47 000 tiles in total.
- `UBTTileGridAndCopyNumbers` — every region has the grid written out in the
  test, every tile sits on it with copy number
  `tileCopyNumber(region, ix · nY + iy)`, and the regions share one tile
  volume per granularity.

The container's size against the EDMS envelope is checked at compile time in
`include/SHiP/geometry/Layout.h`.

## Status

- [x] C++ implementation (tile-segmented plane)
- [x] Fine / coarse dual-granularity tiling
- [x] `GeoFullPhysVol` container as a sensitive tree-top
- [ ] Per-tile SiPM readout geometry
- [ ] Register tiles as sensitive volumes in the simulation, identified by
      their copy number
- [ ] Verification against GDML / TDR tile map

## TODO

- Add SiPM / fibre readout geometry per tile.
- Confirm the tile granularity map (fine vs. coarse regions) against the UBT
  technical design once finalised.
- Verify the tile-plane Z position and thickness against the GDML reference.
