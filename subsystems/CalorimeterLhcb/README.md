# CalorimeterLhcb

A complete calorimeter with an HCAL made of LHCb outer modules: SplitCal ECAL,
absorbers, SPD, HCAL, more iron and PS. It takes the place of
[Calorimeter](../Calorimeter/README.md) in the configuration `hcal-lhcb-v1`:

```bash
build_geometry --config hcal-lhcb-v1 -o ship_geometry_hcal-lhcb-v1.db
```

## Description

| Item | Front face (world z) | Depth | Size in x × y |
|------|---------------------:|------:|---------------|
| ECAL | 96 870 mm | 1820 mm | 2 × 3 modules of 2160 × 2160 mm |
| Lead | 98 700 mm | 56 mm | 4199.5 × 6302.4 mm |
| Iron | 98 766 mm | 500 mm | 4199.5 × 6302.4 mm |
| SPD | 99 276 mm | 15 mm | 40 × 52 pads of 120 mm |
| HCAL | 99 301 mm | 1655 mm | 4201.6 × 6301.8 mm |
| Iron | 100 966 mm | 1500 mm | 4199.5 × 6302.4 mm |
| PS | 102 476 mm | 15 mm | 40 × 52 pads of 120 mm |

There is 10 mm of air between the items. The container is 4802 × 6482 ×
5621 mm. It ends 2.72 m behind the HCAL envelope of the integration layout,
which `Layout.h` records as a known deviation.

- **ECAL**: 40 lead plates of 3 mm (21.4 X0), 20 layers of wide PVT bars and 20
  of thin polystyrene bars, and three pairs of HPL fibre layers, with a 1 m gap
  after 5.3 X0. The bars, the fibres and their packing are those of
  `Calorimeter` and come from `CalorimeterConstants.h`. The layer sequence is
  its own: three HPL pairs instead of four, in 50 mm casings instead of 10 mm,
  and in each pair the fibres along X come first. A casing is solid aluminium
  around its three rows of fibres, as in the standalone simulation
  (`hpl_thickness_mm = 50`), so the six casings add 3.4 X0 to the ECAL, where
  the eight of `Calorimeter` add 0.9 X0.
- **HCAL**: 24 LHCb outer modules lying on their side, one above the other. The
  readout cell is 262.6 × 262 mm, 16 × 24 in all. The iron plates and the tiles
  stand parallel to the beam, with the tiles in 6 steps of 200 mm. The region of
  the photomultipliers behind them is solid iron.
- **SPD and PS**: the 52 rows of pads start at the bottom edge of the plane,
  which leaves 62.4 mm of air at the top.

The dimensions come from the standalone simulation of the unified calorimeter,
its nominal layout (`stack = lead:56, iron:500, spd, hcal, iron:1500, ps`).

## Geometry tree

```
/SHiP/calorimeter_lhcb                     Air
├─ [6]  ecal_module                        Air
│   ├─ [40] ecal_lead                      Lead
│   ├─ [40] ecal_layer                     Air
│   │   └─ [36 or 216] bar_{wide,thin}_{h,v}   PVT or Polystyrene   SENSITIVE, id
│   └─ [6]  ecal_hpl                       Aluminium
│       └─ [5398] ecal_cladding            Polystyrene              id
│           └─ fibre_core                  Polystyrene              SENSITIVE
├─ front_lead, front_iron                  Lead, Iron
├─ spd
│   └─ [2080] pad                          CaloScint                SENSITIVE, id
├─ hcal                                    Air
│   └─ [24] hcal_module                    Air
│       ├─ hcal_front_face, hcal_back_face, hcal_back_holder        Iron
│       └─ [16] hcal_cell                  Air
│           ├─ [26] hcal_plate             Iron
│           └─ [26] hcal_spacers_{a,b}     Iron
│               └─ [3] hcal_slot           Air                      id
│                   └─ tile                CaloScint                SENSITIVE
├─ back_iron                               Iron
└─ ps
    └─ [2080] pad                          CaloScint                SENSITIVE, id
```

## Using it in the simulation, digitisation and reconstruction

### aegir

In the geometry provider, replace the calorimeter entries of `sensitive_volumes`
with these. `id_depth` says which level carries the id:

```jsonnet
geometry: lib.geomodel_geometry {
  db_file: 'ship_geometry_hcal-lhcb-v1.db',
  sensitive_volumes: [
    v
    for v in super.sensitive_volumes
    if v.detector != 'Calorimeter'
  ] + [
    { pattern: 'calorimeter_lhcb/bar', detector: 'Calorimeter' },
    { pattern: 'calorimeter_lhcb/fibre_core', detector: 'Calorimeter', id_depth: 1 },
    { pattern: 'calorimeter_lhcb/pad', detector: 'Calorimeter' },
    { pattern: 'calorimeter_lhcb/tile', detector: 'Calorimeter', id_depth: 1 },
  ],
},
```

The list in `lib.geomodel_geometry` also has the other detectors, which give no
hits if it is replaced as a whole. Its own calorimeter entries have to go: they
match no volume in this geometry, and aegir stops on such an entry.

Do not use the bare pattern `calorimeter`: it also matches the absorbers and
the air.

### Ids

Every sensitive element has an id of its own, so `SimHit::geometry_node_id`
alone says where a hit is. `CalorimeterLhcbChannels.h` decodes it and gives the
position of every element in the world frame. The same functions are used to
build the geometry, so the two cannot drift apart:

| `elementOf(id)` | Decode with | Indices | Position |
|---|---|---|---|
| `EcalBar` | `ecalBar(id)` | `moduleX`, `moduleY`, `layer`, `bar` | `centre()` |
| `EcalFibre` | `ecalFibre(id)` | `moduleX`, `moduleY`, `layer`, `sublayer`, `fibre` | `centre()` |
| `SpdPad`, `PsPad` | `pad(id)` | `x`, `y` | `spdCentre()`, `psCentre()` |
| `HcalTile` | `hcalTile(id)` | `x`, `y` (the cell), `layer`, `step` | `centre()`, `hcalCellCentre()` |

`layer` of a bar or a fibre is the index in `kEcalReadout`, which has the type
and the position of each ECAL layer. For the standalone digitisation, the
indices are:

| Standalone | Here |
|---|---|
| `hcal_cellX`, `hcal_cellY`, `hcal_depth` | `x`, `y`, `step` of the tile |
| `spdps_plane` 0 and 1 | `SpdPad` and `PsPad` |
| `spdps_cellX`, `spdps_cellY` | `x`, `y` of the pad |
| ECAL `_SL`, `_B`, `_S`, `_F` | `layer`, `bar`, `sublayer`, `fibre` |
| ECAL `_MXxYy` | `moduleX = x - 1`, `moduleY = y - 1` |

Things to mind:

- **One photomultiplier reads a whole HCAL cell.** Sum the hits over `layer`
  and `step`. Keep `step` if the light yield is to depend on the depth.
- **A fibre is not a channel.** Its light can go to two SiPMs; how it is shared
  is up to the digitisation.
- **Attenuation** needs the distance to the end of the bar or fibre: the hit's x
  or y, whichever `runsAlongX()` says it runs along, against `centre()` and the
  half-length `calo::kPlateXY / 2`.
- **Units**: `SimHit` has GeV; the thresholds of the standalone digitisation are
  in MeV.

Neither header needs GeoModel volumes, only the include directories and
mp-units that come with `SHiP::GeometryCalorimeterLhcb`.

### Cost

Each bar, fibre and tile has its own copy number, so layers that are otherwise
identical cannot be shared: Geant4 holds about 260,000 placements, 194,328 of
them fibres. That is the price of identifying a hit by one number. Everything
below the numbered level is shared (one fibre, one tile with its slot, one
master plate), and the rows use serial transformers, which keeps the database
small.

## Materials

| Material | Density | Used for |
|----------|---------|----------|
| Lead, Iron, Aluminium, PVT, Polystyrene, Air | central catalogue | see the tree |
| CaloScint | 1.060 g/cm³ | C₈H₈, HCAL tiles and SPD/PS pads |

The standalone simulation has lead at 11.35 and steel at 7.874 g/cm³; the
catalogue's Lead (11.34) and Iron (7.87) differ by less than 0.1 %.

## Differences from the standalone simulation

- The whole stack is 1986 mm further downstream. It started at 94.884 m, where
  tracker station 4 and the timing detector are.
- The ids are new: the standalone ones of the tiles and the pads overlap, and
  the bars and fibres had names only.
- Identical volumes are shared, and wrappers with a single volume in them are
  gone. The materials along any line are the same, up to the densities above.
- Only the nominal layout is built. Another one becomes a configuration of its
  own.

## Validation

`static_assert`s check the layer counts, the positions against the standalone
ones, that everything fits its mother, and that the ids decode to what they were
made from. `test_calorimeterlhcb.cpp` visits every sensitive volume and checks
that its id is unique, that it is where the id says, and that the bars and
fibres point the right way. `OverlapCheckCalorimeterLhcb` runs `gmclash` on the
calorimeter by itself.

## Status

- [x] Nominal layout of the standalone simulation
- [x] Unique ids and channel positions
- [ ] Comparison of energy deposits with the standalone simulation
- [ ] Material and position of the photomultipliers and fibres behind the HCAL
