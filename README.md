# SHiP Geometry

[![Build and Test](https://github.com/ShipSoft/Geometry/actions/workflows/build-test.yml/badge.svg)](https://github.com/ShipSoft/Geometry/actions/workflows/build-test.yml)
[![codecov](https://codecov.io/gh/ShipSoft/Geometry/graph/badge.svg)](https://codecov.io/gh/ShipSoft/Geometry)

This repository contains the SHiP experiment geometry implementation using GeoModel.

The SHiP geometry is described using GeoModel and is used by the simulation and digitisation/reconstruction packages which are developed in a separate repository.

## Documentation

- User documentation is on the [Geometry page](https://shipsoft.github.io/Documentation/geometry/) of the SHiP software documentation.
- An [automatic class reference](https://shipsoft.github.io/Geometry/) is built using Doxygen from comments in the C++ code.

## Coordinate System

- **Origin**: target front face (first tungsten disk)
- **Z-axis**: along beam direction (positive downstream)
- **Y-axis**: vertical (against gravity)
- **X-axis**: horizontal, perpendicular to beam (completes right-handed system)
- **Units**: typed `mp-units` quantities in code; mm (GeoModel native) and
  radians at the GeoModel API
- **Beam axis height**: 1.7 m above floor

### Unit convention

Every dimensional constant (length, angle, density, molar mass) is a typed
[mp-units](https://mpusz.github.io/mp-units/) quantity, declared in the unit
its value is written in: `2160.0 * units::mm`, `80.0 * units::cm`,
`2.3 * units::deg`. The shared vocabulary lives in
`include/SHiP/geometry/Units.h` (`SHiP::geometry::units`).

GeoModel's API takes raw doubles in its native units (mm, radians).
`units::gm()` is the single bridge: it multiplies a quantity's stored value
by the matching `GeoModelKernelUnits` factor — the identical arithmetic the
former `value * GeoModelKernelUnits::<unit>` literals performed — so the
typed constants are numerically free and the geometry is unchanged bit for
bit. Raw doubles appear only (a) at `gm()`-wrapped GeoModel/GeoTrf calls and
(b) in genuinely unitless math (growth slopes, direction cosines, counts,
GeoGenfun/Eigen inputs), converted as early as possible.

(Subsystems are converted incrementally; unconverted ones still use the
`GeoModelKernelUnits` annotation style described above until their
milestone lands.)

## Implementation Status

| Subsystem | Status | Description |
|-----------|--------|-------------|
| [Cavern](subsystems/Cavern/README.md) | Complete | World volume with subtracted rock cavities |
| [Target](subsystems/Target/README.md) | Complete | 2026 BDF target: 33 W disks in grooved steel core with jacket and endcap |
| [MuonShield](subsystems/MuonShield/README.md) | Approximate | TRY_2026 hadron stopper and magnets M1-M7 as solid iron blocks |
| [NeutrinoDetector](subsystems/NeutrinoDetector/README.md) | Approximate | Veto + Si/W target + HCAL with individual scintillating fibres |
| [Magnet](subsystems/Magnet/README.md) | Approximate | Iron yoke with box-shaped coils (should be tubes) |
| [DecayVolume](subsystems/DecayVolume/README.md) | Implemented | Frustum: SBT steel structure + LAB sensors + helium centre |
| [TimingDetector](subsystems/TimingDetector/README.md) | Complete | 330 scintillator bars |
| [UpstreamTagger](subsystems/UpstreamTagger/README.md) | Simulation-ready | Segmented 4.4 × 6.4 m tile plane, 47000 polystyrene tiles (fine 20 mm + coarse 40 mm) |
| [Trackers](subsystems/Trackers/README.md) | Complete | 4 stations in two containers around the magnet, 4 views each (y, u, v, y), 9728 straw tubes |
| [Calorimeter](subsystems/Calorimeter/README.md) | Simulation-ready | ECAL + HCAL sampling layers (Pb/PVT/HPL + Fe/PVT) |
| [CalorimeterLhcb](subsystems/CalorimeterLhcb/README.md) | Implemented | Alternative to Calorimeter: ECAL, absorbers, SPD, LHCb-type HCAL and PS |

## Building

### Prerequisites

- CMake 3.16 or later
- C++23 compiler (CI builds with the GCC pinned in `pixi.toml`)
- GeoModel libraries (GeoModelCore, GeoModelIO) version 6.34+
- Catch2 3 (tests only; configure with `-DBUILD_TESTING=OFF` to skip them)

### Build Instructions

```bash
# Configure
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build

# Run tests
ctest --test-dir build
```

On x86_64, the `OverlapCheck` test runs `gmclash` on the built geometry and compares its
report with `tests/known_clashes.json`. It fails on a new overlap and on a known
one that has gone away. A known one that comes out deeper than its recorded
bound only gives a warning. It takes a few minutes;
`ctest --test-dir build -LE overlap` skips it. After an intended change,
refresh the list and give every new entry an issue number:

```bash
python3 tests/check_clashes.py build/gmclash_report.json tests/known_clashes.json --update
```

### Build Geometry

```bash
# Build the complete SHiP geometry, in its default configuration
./build/apps/build_geometry [-o output_file.db]

# Build another configuration, and list them
./build/apps/build_geometry --config <name> [-o output_file.db]
./build/apps/build_geometry --list-configs

# Assemble a selection of subsystems into the world
./build/apps/build_geometry <Name> <Name> ... [-o output_file.db]

# Build a single subsystem on its own, in its local frame
./build/apps/build_geometry --standalone <Name> [-o output_file.db]

# List the available subsystem names
./build/apps/build_geometry --list

# View in gmex, which comes with geomodel-visualization and is not part of
# the pixi environment
pixi exec -s geomodel-visualization gmex output_file.db
```

`pixi run visualisation` renders the standard figures without a display; see
[visualisation/README.md](visualisation/README.md).

With no subsystem named, a complete detector is built: the default
[configuration](#configurations), or the one given with `--config`. Naming
subsystems (as spelled by `--list`, e.g. `Calorimeter`) assembles those into
the world at their declared placements. Two versions of one detector, such as
`Calorimeter` and `CalorimeterLhcb`, cannot be selected together: no
configuration has both. `--standalone` instead builds exactly one named subsystem
by itself, in its own local frame at the origin, with no world around it.

The output file is set with `-o`; the default is `ship_geometry.db` for the full
build, `ship_selection.db` for a selection, and `<Name>.db` with `--standalone`.

### Configurations

One commit can hold several versions of a detector, each a subsystem of its
own. A configuration names the subsystems that make up one complete detector.
They are listed in `include/SHiP/geometry/Configurations.h`, so the commit hash
and the configuration name together identify a geometry.

| Configuration | Contents |
|---------------|----------|
| `hcal-ship-v1` (default) | SplitCal ECAL with the SHiP iron/PVT HCAL (`Calorimeter`) |
| `hcal-lhcb-v1` | SplitCal ECAL, absorbers, SPD, LHCb-type HCAL and PS (`CalorimeterLhcb`) |

A name keeps its meaning: a new version of a detector gets a new name, and the
name of a deleted configuration goes into `kRetiredConfigurations` so that it is
not used again. A new subsystem has to be added to at least one configuration,
or `test_registry` fails.

#### Which geometry is in a file?

`build_geometry` records it in the table `SHiPGeometryIdentity` of every
database it writes, and `validate_geometry` prints it:

```bash
sqlite3 ship_geometry.db "SELECT value FROM SHiPGeometryIdentity WHERE key = 'id'"
# 6fcbc802d738/hcal-ship-v1
```

The other keys are `commit` (the full hash), `modified`, `configuration`,
`subsystems` and `version`. Quote commits that are on `main`: rebasing a pull
request changes its hashes. Four kinds of file should not be used for
production, because the id does not say what is in them:

- `<commit>-modified/…` was built with uncommitted changes or untracked files;
- `…/custom` holds a selection of subsystems rather than a configuration;
- `…/standalone` holds one subsystem in its own local frame, built with
  `--standalone`;
- `unknown/…` was built where the commit could not be determined, for example
  because git refused to read a checkout owned by another user. The build prints
  a warning with the reason.

A build from a source tarball, such as the conda package, takes the commit from
`.git_archival.txt`, which `git archive` fills in. It cannot tell whether the
files were changed afterwards, so `modified` is `unknown` there.

### Installing

```bash
cmake --install build --prefix /path/to/install
```

This installs the headers, libraries, and `SHiPGeometryConfig.cmake` so that
downstream projects can locate the package:

```cmake
find_package(SHiPGeometry CONFIG REQUIRED)
target_link_libraries(myapp PRIVATE SHiP::Geometry)
```

The package config calls `find_dependency` for GeoModelCore, GeoModelIO,
and mp-units automatically. mp-units 2.5 (header-only, from the ship conda
channel) is a public dependency: the installed headers use its quantity
types.

## Architecture

### Factory Pattern

Each subsystem is a self-contained factory class that builds its geometry,
describes where it belongs, and registers itself:

```cpp
class FooFactory {
public:
    explicit FooFactory(Materials& materials);
    GeoIntrusivePtr<GeoPhysVol> build();

    // Self-description consumed by the assembler:
    // name, tree node, id, placement (x/y/z mm), and whether it is the world.
    static SubsystemDescriptor descriptor() {
        return {"Foo", "/SHiP/foo", 42, 0.0, 0.0, 12345.0, /*isWorld=*/false};
    }
private:
    Materials& m_materials;
};
```

with a single registration line in the factory's `.cpp` (inside
`namespace SHiP::geometry`):

```cpp
REGISTER_SUBSYSTEM(FooFactory)
```

The assembler names no subsystem. `assembleGeometry()`, also reachable via
`DetectorBuilder::build()`, iterates the registry, builds the world (the subsystem whose descriptor sets `isWorld`, i.e. the Cavern), and
places the subsystems of the default configuration at their declared positions,
ordered by `(z, id)`. `assembleConfiguration("...")` does the same for another
configuration. A single subsystem can be built on its own, in its local frame,
with `buildSubsystem("Foo")`. The descriptor type lives in
`include/SHiP/geometry/SubsystemDescriptor.h`, and the registry and macro in
`include/SHiP/geometry/SubsystemRegistry.h`.

### Materials

All materials are managed centrally by `Materials`. To use an existing
material in a factory:

```cpp
const GeoMaterial* iron = m_materials.requireMaterial("Iron");
```

To add a new material, edit `src/Materials.cpp`:
1. Add elements in `createElements()` if not already present
2. Add the material in `createMaterials()` with composition and density
3. Call `material->lock()` after defining the composition

### Published volumes

Volumes that readers need to find without walking the tree are published:
a factory that publishes provides `build(Publishers& publishers)` and calls
`publishers.publish(system, key, volume)` (from
`include/SHiP/geometry/Publishing.h`) on a `GeoFullPhysVol`. `build_geometry`
writes them into the .db as GeoModel's `PublishedFullPhysVols_<system>`
tables, which ACTS's GeoModel plugin reads. At present the four tracker
stations are published under `Trackers`, keyed by their names
(`/SHiP/trackers/station_<n>`), whichever of the two trackers containers holds
them.

The registry passes a `Publishers` to every factory that takes one, and adds
what they publish to the caller's only once the whole build has succeeded; if
it fails, or a key is already taken, the caller's `Publishers` is unchanged.
The overloads without it (`DetectorBuilder::build()`, `assembleGeometry(only)`,
`assembleConfiguration(name)`, `buildSubsystem(name)`) discard what is published, which is all that building
the geometry for simulation needs. A tool that writes a .db passes its own and
saves it with the tree (`include/SHiP/geometry/WritePublished.h`):

```cpp
SHiP::geometry::Publishers publishers;
const auto world = SHiP::geometry::assembleGeometry(publishers);
GeoModelIO::WriteGeoModel writer{db};
world->exec(&writer);
SHiP::geometry::savePublished(writer, publishers);
```

`validate_geometry` fails if a tracker station is in the tree but not
published.

## Adding or Modifying a Subsystem

1. **Header**: `subsystems/<Name>/include/SHiP/geometry/<Name>/<Name>Factory.h`
   — declare the factory class with dimension constants as `static constexpr`
   members, plus `static SubsystemDescriptor descriptor()` returning its name,
   tree node, id, and placement
2. **Implementation**: `subsystems/<Name>/src/<Name>Factory.cpp` — implement
   `build()` using GeoModel primitives (`GeoBox`, `GeoTubs`, `GeoLogVol`,
   `GeoPhysVol`, `GeoTransform`, etc.). If the subsystem repeats identical
   layers, planes, bars or fibres, build each repeated volume once and share
   it, as described in [Repeated volumes](docs/repeated-volumes.md).
3. **Registration**: add one line, `REGISTER_SUBSYSTEM(<Name>Factory)`, at
   the end of the factory `.cpp`, inside `namespace SHiP::geometry`. The
   subsystem registers itself; **do not** edit `src/DetectorBuilder.cpp`, which
   names no subsystem.
4. **CMake**: add sources/headers to `subsystems/<Name>/CMakeLists.txt`, and
   add `<Name>` to `SHIP_SUBSYSTEMS` in the top-level `CMakeLists.txt`. That
   list drives the subdirectory walk, the install rules, and the libraries
   `ship_geometry` links, and `test_registry` requires every entry to have
   registered itself under that name. If one library registers several
   subsystems, as Trackers does, list their names in
   `SHIP_REGISTERED_SUBSYSTEMS` instead of the directory's. `ship_geometry` also calls the empty
   `<Name>Factory_linkAnchor()` that `REGISTER_SUBSYSTEM` defines, so the
   linker keeps the library and its registration. The factory therefore has to
   be called `<Name>Factory`; otherwise `ship_geometry` fails to link.
5. **Configuration**: add `<Name>` to a configuration in
   `include/SHiP/geometry/Configurations.h`, and its container to `Layout.h`
6. **Docs**: update the subsystem `README.md` with geometry tree, materials,
   and status

## Structure

```text
geometry/
├── include/SHiP/geometry/  # Public headers (DetectorBuilder, Materials, SubsystemRegistry)
├── src/                     # Core implementation
├── subsystems/              # Detector subsystem factories
│   ├── Cavern/
│   ├── Target/
│   ├── MuonShield/
│   ├── NeutrinoDetector/
│   ├── Magnet/
│   ├── DecayVolume/
│   ├── Trackers/
│   ├── Calorimeter/
│   ├── CalorimeterLhcb/
│   ├── UpstreamTagger/
│   └── TimingDetector/
├── apps/                    # build_geometry, validate_geometry
├── tests/                   # Unit tests
├── visualisation/           # Standard geometry figures (fullSimLight)
└── cmake/                   # CMake package config
```

## Geometry Figures

Standard figures of every subsystem and the full detector are rendered offscreen
with fullSimLight by `pixi run visualisation`; see
[visualisation/README.md](visualisation/README.md).

## Reference GDML

The reference GDML exported from FairShip is not tracked in this repository
(ignored via `.gitignore`). To obtain it, export from FairShip and place in
`gdml/`. The `gdml2gm` tool does not support GDML assemblies, so direct
conversion is not possible — the GDML serves as a numerical reference for
geometry parameters during C++ implementation.

## License

The SHiP geometry is distributed under the GNU Lesser General Public License v3.0 or later (LGPL-3.0-or-later). See the [LICENSE](LICENSE) file for details.

Copyright is held by CERN for the benefit of the SHiP Collaboration. Some components are distributed under different licenses and copyrights — see the individual file headers and the [LICENSES](LICENSES/) directory for details. This project follows the [REUSE specification](https://reuse.software/) for licensing information.
