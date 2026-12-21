# Trackers

Straw tube tracking stations.

## Description

The Trackers subsystem implements 4 straw tracking stations for the SHiP
spectrometer. Each station holds 4 views, y, u, v, y, following the DSST
design (BDF/SHiP Annual Report 2026, CERN-SPSC-2026-035; EDMS 3296526). Each
view is a material frame (FairShip-style hollow rectangle) enclosing a
staggered double sub-layer of straw tubes.

A straw is a Mylar-walled cylinder filled with an Ar/CO₂ gas mixture. The
straws come in modules of 16 side by side, and each sub-layer holds 19
modules. In the y views the modules are horizontal and touch. In the u and v
views the same modules are each tilted about the beam axis by ±atan(32/400)
= ±4.57°, so that a module rises by one module height over its 4 m length,
and they are stacked 321 mm apart vertically (320 mm / cos 4.57°). Each
stereo sub-layer is a staircase whose modules touch along their long sides.
At a given x the stereo wall is 19 × 321 mm high, about 2 cm more than a y
wall, and two corners of the aperture, about 1 % of the view, are not
covered.

The view positions along the beam are the ones proposed for the DSST design
and are not final.

The spectrometer dipole between stations 2 and 3 is a separate subsystem
(see `subsystems/Magnet`) and is not described here.

The stations sit in two containers, one on each side of the magnet:
`TrackersUpstream` holds stations 1 and 2, `TrackersDownstream` stations 3
and 4. Each is a subsystem of its own for `build_geometry` and in
`Configurations.h`; both come from this library. They must not overlap the
magnet. Geant4 would otherwise find particles in the magnet gap inside the
trackers, and a field map attached to `/SHiP/magnet` would not act on them.

The magnet's fringe field reaches into the stations. To include it, attach the
spectrometer map to `/SHiP/trackers/upstream` and `/SHiP/trackers/downstream`
as well as to `/SHiP/magnet`. The containers reach to 20 mm from the magnet on
both sides for this reason.

## Geometry tree

```
/SHiP/trackers/upstream (Air, 2607 × 3480.5 × 1740 mm half-extents)
 ├─ /SHiP/trackers/station_<n> (Air, 2607 × 3480.5 × 500 mm)   n = 1, 2
 │    └─ /SHiP/trackers/station_<n>/view_<v>/envelope (Air)   v = 0..3 (y, u, v, y)
 │         ├─ .../frame_body      (Aluminium, hollow rectangle = outer − aperture)
 │         ├─ .../sublayer_0_body (Air slab, 19 modules)
 │         └─ .../sublayer_1_body (Air slab, 19 modules, half-pitch staggered)
 │               └─ /SHiP/trackers/module (Air; tilted in u and v)
 │                    └─ straw_<k>   k = 0..15
 │                         └─ /SHiP/trackers/straw_wall (Mylar tube)
 │                              └─ /SHiP/trackers/straw_gas (ArCO2_70_30 tube)
 └─ /SHiP/trackers/tracker_magnet (Air, inert marker box)

/SHiP/trackers/downstream (Air, 2607 × 3480.5 × 1740 mm half-extents)
 └─ /SHiP/trackers/station_<n>   n = 3, 4, as above
```

A straw is identified by the copy number of its wall, which is unique across
the subsystem (0..9727):
`TrackersFactory::strawCopyNumber(station, view, sub-layer, module, straw)` =
(((station · 4 + view) · 2 + sub-layer) · 19 + module) · 16 + straw, with
station and view 0..3, sub-layer 0..1, module 0..18 and straw 0..15. The wall
is one level above the gas, so aegir reads it with `id_depth: 1`. All modules
share one logical volume and one straw; each has a physical volume of its own
to number its straws from.

View centres along the beam, relative to the station centre: −150, −50, +50
and +150 mm.

Station Z positions (centres): 84220, 86220, 93220, 95220 mm.
The upstream container spans z = 83720 to 87200 mm (centre 85460 mm), the
downstream one 92240 to 95720 mm (centre 93980 mm); the magnet is at 87220 to
92220 mm between them. Both are centred 120.5 mm above the beam, so they
stand on the ECN3 floor like the stations do. The views are shifted back down by 120.5 mm inside
the stations, so the straws stay centred on the beam.
Stations 1-2 are upstream of the magnet, stations 3-4 downstream.

## Tracker magnet

`/SHiP/trackers/tracker_magnet` is an inert, air-filled marker volume for
the tracker magnet, centred at z = 86970 mm with a 460 mm Z extent.

It is **not** a physically-scaled dipole. The spectrometer dipole proper is
the separate `Magnet` subsystem (iron yoke + coils) occupying z = 87.22 to
92.22 m. The only space between the straw stations that is clear of that yoke
is the ~0.5 m gap after station 2, so the marker is sized to fit there, at the
end of the upstream container.

The marker exists so the tracker magnet has a named placeholder in the
geometry; simulation/field code can locate it by its log-volume name. A
physically-scaled magnet, if required, belongs in the `Magnet` subsystem.

## Parameters

| Parameter | Value |
| --- | --- |
| Stations | 4 |
| Views per station | 4: y, u, v, y |
| View centres along the beam | −150, −50, +50, +150 mm (proposed) |
| Sub-layers per view | 2 (half-pitch staggered) |
| Modules per sub-layer | 19 |
| Straws per module | 16 |
| Straws per sub-layer | 304 |
| Straws total | 4 × 4 × 2 × 304 = 9728 |
| Straw outer diameter | 20 mm |
| Straw length | 4000 mm (along X) |
| Straw wall | 30 µm Mylar |
| Straw fill | Ar/CO₂ 70/30 by mass |
| Module height | 320 mm |
| Stereo angle | atan(32/400) = 4.57°: 0, +, −, 0 about Z |
| Stereo module pitch | 321.02 mm vertically |
| View aperture | 4030 × 6450 mm (X × Y), sized for the stereo staircase |
| Frame bar width | 100 mm (X and Y) |
| Frame material | Aluminium |

## Materials

| Material | Density | Composition | Notes |
| --- | --- | --- | --- |
| Air | 1.29 mg/cm³ | already in catalog | container, station, view, sub-layer envelopes |
| Aluminium | 2.70 g/cm³ | already in catalog | view frames |
| Mylar | 1.39 g/cm³ | C₁₀H₈O₄, mass-fraction-normalised | straw walls |
| ArCO2_70_30 | 1.56 mg/cm³ | 70/30 Ar/CO₂ by mass | straw gas fill |

Mylar and ArCO2_70_30 are added by this subsystem to the central
`Materials` catalog; Air and Aluminium were already present. All
elements required (C, H, O, Ar) were already in the element catalog.

## Tests

`test_trackers.cpp` exercises:

- `TrackersStationsMatchConstants` — every station has the size and world
  position the constants give.
- `TrackersContainersHoldTheirStations` — stations 1 and 2 and the marker are
  in the upstream container, stations 3 and 4 in the downstream one.
- `TrackersStationHasViews` — each station holds 4 views, unrotated, at the
  design positions along the beam.
- `TrackersViewHasFrameAndSubLayers` — a view holds a frame plus two
  sub-layers of 19 modules of 16 straws.
- `TrackersModulesFollowTheViewStereo` — the modules are tilted by the stereo
  angle of their view and stacked at the right pitch, and every module
  corner stays inside its sub-layer.
- `TrackersStrawCopyNumbersAreUnique` — every straw wall has the copy number
  given by `strawCopyNumber()`, and all 9728 differ.
- `TrackersHasTrackerMagnet` — the inert `tracker_magnet` marker exists and
  fits in the gap before the spectrometer-magnet yoke (no overlap).

## Status

- [x] C++ implementation (straw-level geometry)
- [x] 4 stations × 4 views (y, u, v, y), modules of 16 straws
- [x] Straw tubes (Mylar wall + Ar/CO₂ gas)
- [x] Staggered double sub-layers
- [x] FairShip-style view frames
- [x] Inert TrackerMagnet marker volume
- [x] Mylar and ArCO2_70_30 materials
- [ ] Verification against a reference GDML

## TODO

- Verify straw pitch, view spacing and station positions against the GDML
  reference once the tracker design is fixed.
- Add support frames and service volumes beyond the per-view frame.
