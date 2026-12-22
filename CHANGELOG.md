# Changelog

All notable changes to this project will be documented in this file.

## [0.4.0] - 2026-12-22

### Features

- Render geometry figures offscreen
- *(neutrino-detector)* Add the MGC
- *(neutrino-detector)* Add target timing layers
- *(neutrino-detector)* Resize the HCAL
- *(muonshield)* [**breaking**] Build the TRY_2026 hadron stopper and magnets M1-M7
- *(muonshield,snd)* [**breaking**] Move the SND into M5 and M6 with a stepped cavity
- Add steel supports to MTC
- Provide unique indexes to steel support volumes
- Build steel support shapes and volumes only when needed, and remove redundant y variable
- Tie placement to creation in the steellog check
- Add HCalSteelSupports test
- Add iron dx test
- *(trackers)* Publish the tracker stations
- *(calorimeter)* [**breaking**] Give every layer a copy number unique across modules
- Add named detector configurations
- *(apps)* Record commit and configuration in .db
- *(calorimeter-lhcb)* Add LHCb-type calorimeter
- *(apps)* Record standalone builds as standalone

### Bug fixes

- Link subsystem libraries on macOS
- *(calorimeter)* [**breaking**] Close-pack the HPL fibre sublayers
- *(calorimeter)* Tolerate rounding in the HPL fibre count
- *(calorimeter)* Validate HPL inputs before placing the casing
- *(muonshield)* [**breaking**] Cut the SND cavity out of the muon-shield container
- *(pixi)* Diff clang-tidy-diff against the merge base
- *(DecayVolume)* Fill the decay region with helium at ambient pressure
- *(layout)* [**breaking**] Follow integration layout 2026-2 along the beam
- *(magnet)* Size the spectrometer magnet from the integration CAD model
- *(cavern)* Remove the target pit
- *(trackers)* Size the station envelope from the integration CAD model
- *(cmake)* Point build-tree include paths at PROJECT_SOURCE_DIR
- *(apps)* Make validate_geometry fail on a broken database
- *(timing)* Use the 0.46 m slot of the integration layout
- *(geometry)* Keep Publishing.o in static links
- *(geometry)* Include GeoModel headers instead of forward declarations
- *(apps)* Check every tracker station before skipping the publish check
- *(geometry)* Leave publishers unchanged when a build fails
- *(geometry)* Take the staged publishers by value in merge()
- *(apps)* Fail the publish check when a query fails
- *(geometry)* Keep cached and returned volumes alive under GeoIntrusivePtr
- *(apps)* Check the sqlite3_bind_text result in validate_geometry
- *(calorimeter)* Reject HPL rows too long for the fibre copy number
- *(calorimeter)* Reject oversized HPL rows before the int conversion
- *(calorimeter)* Reject a non-positive HPL casing width
- *(upstream_tagger)* [**breaking**] Number tiles uniquely across the tagger
- *(trackers)* [**breaking**] Follow the DSST design for the views and modules
- Keep a single subsystem registry across shared libraries
- *(apps)* Warn when the commit cannot be determined
- *(trackers)* [**breaking**] Split the container around the magnet
- Install the git hooks with prek's own options
- Check the hooks path and drop old hook registrations
- Require prek 0.6.1, the first with uninstall --scope
- *(calorimeter)* [**breaking**] Keep the container out of the ECN3 floor
- *(cmake)* [**breaking**] Accept only the requested minor version

### Refactor

- Apply clang-tidy's performance-avoid-endl fix-its
- Apply clang-tidy's readability-braces-around-statements fix-its
- Apply clang-tidy's readability-math-missing-parentheses fix-its
- Apply clang-tidy's readability-isolate-declaration fix-its
- Apply clang-tidy's readability-qualified-auto fix-its
- Apply clang-tidy's readability-redundant-parentheses fix-its
- Apply clang-tidy's modernize-use-designated-initializers fix-its
- Apply clang-tidy's misc-const-correctness fix-its
- *(geometry)* Pass Publishers explicitly instead of a thread-local scope
- *(apps)* Pass string_view to validate_geometry's SQLite helpers
- *(geometry)* [**breaking**] Hold built and published volumes in GeoIntrusivePtr
- *(geometry)* [**breaking**] Hold materials in GeoIntrusivePtr and take names as views
- *(muonshield)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(timingdetector)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(upstreamtagger)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(calorimeter)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(neutrino-detector)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(target)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(magnet)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(cavern)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(decayvolume)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(trackers)* [**breaking**] Own GeoModel nodes through GeoIntrusivePtr
- *(target)* Place volumes through a shared Placer
- *(calorimeter)* [**breaking**] Place the HPL casing without an air envelope
- *(calorimeter)* [**breaking**] Remove the unused layer placement helpers
- *(calorimeter)* Split buildStack into a module stack
- *(calorimeter)* Keep the stack internals out of the header
- *(magnet,cavern)* Place volumes through the shared helpers
- [**breaking**] Remove the pre-0.3.0 headers and CMake targets
- Place Trackers, Calorimeter and NeutrinoDetector volumes with placeChild

### Documentation

- Run the clash-list refresh with python3
- Describe the standard geometry figures
- Drop GeoModelTools from the README
- Run gmex through pixi exec
- *(calorimeter)* Correct the HPL fibre coverage of the SiPM
- Link documentation site from README
- Add a Codecov badge to the README
- *(layout)* Say which upstream tagger face is flush with the decay volume
- *(cavern,muonshield)* Cite released integration layout 2026-2
- Describe the new MTC steel support in the README
- Use exact material name in README
- Explain widths of irons and supporting steel at each section
- *(trackers)* Mark station-level publishing as a first step
- *(calorimeter)* Document where each hit index lives
- *(calorimeter)* Describe hits in the shared absorber plates
- *(upstream_tagger)* Correct the tile numbering description
- *(upstream_tagger)* State the conversion the copy numbers need
- Describe how to build repeated volumes
- *(calorimeter-lhcb)* Keep the other detectors sensitive in aegir

### Performance

- *(neutrinodetector)* [**breaking**] Share each section's fibre planes across its layers
- *(calorimeter)* [**breaking**] Share one HPL casing per fibre orientation
- *(calorimeter)* Share one fibre volume within each HPL casing
- *(calorimeter)* [**breaking**] Share one filled envelope per bar layer type
- *(calorimeter)* Share the lead and iron plates
- *(upstream_tagger)* [**breaking**] Place each region's tiles with one serial transformer

### Styling

- Fix clang-tidy warnings related to this pull request, const requirement and use gsl at instead of old style c++ static array indexing
- Apply pixi run lint fixes
- Use snake case for new variables
- Reduce number of gsl at call to only the needed ones, then pixi run lint cleaning
- Improving tests and applying new clang tidy findings
- Apply clang-tidy findings
- Use section_XY directly
- Minor formatting changes
- Apply pixi run lint
- Apply clang tidy findings
- Use const auto* instead of auto
- Update documentation and replace repeated expressions with the halfXY variable
- *(calorimeter)* Resolve clang-tidy findings on changed lines
- *(calorimeter)* Concatenate the namespaces in CaloFibreHPLayer.h

### Testing

- Check the built geometry for overlaps with gmclash
- Run the overlap check on x86_64 only
- Match known clashes by volume and warn on depth
- Reject duplicate volumes in the known clashes
- *(magnet)* Check the yoke and both coil packs
- *(apps)* Fail validation when the tracker stations are not published
- *(upstream_tagger)* Pin the tile grid and copy numbers

### Miscellaneous

- Add CODEOWNERS matching the FairShip subsystem contacts
- Make Matei Climescu a default codeowner
- Sync shared configs
- Update pixi lock file
- Open automated PRs as ship's mate
- Fail pull requests on new clang-tidy findings
- Update pixi lock file
- Measure test coverage and upload it to Codecov
- Leave the subsystem tests out of the coverage report
- Move pixi lock updates to Renovate
- Run the tests under AddressSanitizer with leak checking
- Build and test on osx-arm64
- Let the tools count the CPUs instead of calling nproc
- Declare the macOS 13.3 floor on the osx-arm64 platform entry
- Check the aggregator jobs with check-jobs
- Add dispatch call to event display
- Break the needs cycle and dispatch with the app token
- Keep a failed sea-cucumber dispatch from failing main
- Only dispatch to sea-cucumber from the tip of main

### Build

- Pin Geant4 to 11.4.3
- Add python to the default environment
- Depend only on the GeoModel packages we use
- Keep the lint environment on Python 3.14
- Require LLVM 20 for the clang-tidy-diff task
- Require GeoModel 6.33 for key-indexed publishing
- Require GeoModel 6.33 in the installed package config
- Require GeoModel 6.34
## [0.3.0] - 2026-10-20

### Features

- *(doxygen)* Add API documentation via Doxygen and GitHub Pages
- Add pixi task to export geometry to GDML
- Enable consumption as a pixi source dependency
- *(target)* Implement 2026 BDF target design
- *(target)* Close the 2026 target vessel upstream
- *(tileubt)* Tile the full 4.4 x 6.4 m tagger
- *(materials)* Look materials up by string_view
- *(apps)* Build individual subsystems from build_geometry
- *(apps)* [**breaking**] Set the output with -o and the frame with --standalone
- [**breaking**] Adopt mp-units for typed dimensional constants
- *(checks)* Add constexpr geometry predicates and EDMS envelopes
- *(trackers)* Check the station internals at compile time
- *(neutrinodetector)* Check the SND fits its container at compile time
- *(upstreamtagger)* Check the tile regions at compile time
- *(muonshield)* Check the station table at compile time
- *(target)* Check the 2026 target layout at compile time
- *(magnet)* Check the magnet parts at compile time
- *(timingdetector)* Check the bar grid at compile time
- *(cavern)* Check that every subsystem sits in a hall
- *(decayvolume)* Check the shipped SBT wall stack at compile time
- *(cavern)* Check containers against the halls taken together
- *(layout)* Bound the known deviations and overlaps
- *(magnet,muonshield)* Bound the known overlaps and protrusions

### Bug fixes

- Unroll install-hooks loop so deno_task_shell can parse it
- Make SBT beam placement frames right-handed
- *(decayvolume)* Derive helium from the SBT surfaces directly
- *(release)* Roll back on any failure, fail on unbumpable versions
- Let a failed git diff fail the clang-tidy-diff task
- *(release)* Tag the release only after it lands on main
- *(cavern)* Place the TCC8 tunnel and ECN3 hall at the layout positions
- *(cavern)* End the TCC8 floor at 21.37 m
- *(cavern)* Take the tunnel and hall cross-sections from the CAD model
- *(geometry)* Validate before building and free the world on failure

### Refactor

- Share subsystem CMake recipe and placement/config helpers
- Build TimingDetector geometry in C++ instead of GeoModelXML
- *(target)* Share He-centre constant and tie disk array to s_numDisks
- *(Calorimeter)* [**breaking**] Define the geometry as compile-time constants
- *(DecayVolume)* [**breaking**] Define the SBT as compile-time constants
- [**breaking**] Drop the TOML configuration plumbing
- *(apps)* Log build_geometry diagnostics with spdlog
- *(units)* Retype TimingDetector, Magnet, placements and materials
- *(units)* Retype UpstreamTagger, NeutrinoDetector and MuonShield
- *(units)* Retype the Calorimeter
- *(units)* Retype the Trackers
- *(units)* Retype the Target
- *(units)* Retype the DecayVolume SBT
- *(layout)* Check subsystem placements in Layout.h
- *(calorimeter)* Pin the stack depth with a static_assert
- [**breaking**] Move the geometry into the SHiP namespace
- [**breaking**] Lower_case the namespaces nested in SHiP::geometry
- Take the namespace rule from the shared clang-tidy config
- *(upstream-tagger)* Remove UpstreamTaggerManager

### Documentation

- Drop pre-commit.ci badge from README
- Link Doxygen API reference from README
- Correct Magnet container-dimensions comment
- Add CONTRIBUTING with prek hook setup
- Adopt AI policy
- Describe what the clang-tidy gate actually does, and fix the local check
- *(registry)* Document the public API
- *(Target)* Update the usage snippet to the SHiP::geometry API
- Use the lower_case namespaces and the SHiP/geometry header path

### Performance

- Place identical straws and fibres with GeoSerialTransformer
- Share one fibre physical volume across HCal planes

### Styling

- Make every dimensional literal carry an explicit unit
- *(tileubt)* Apply clang-tidy fixes to the tagger factory

### Testing

- Check the placement of every subsystem in PositionsSanity
- Cover resolveConfigPath and reject directories in fallback chain
- Assert all placement rotations preserve handedness
- Report full placement path in handedness check
- *(target)* Assert jacket, flanges, endcap and cover-plate operands
- *(cavern)* Probe floors, walls and pits of the excavation
- *(registry)* Cover subsystem registration and assembly
- *(decayvolume)* Drop the container-size test
- Rename OverlapCheck to BuildAndReadBack
- *(registry)* Check the z-tie order and free what the tests build

### Miscellaneous

- Add monthly pixi lock file update workflow
- Update pixi lock file
- Publish ship_geometry.db as a build artefact
- Lint with prek via pixi
- Enable Renovate via shared preset
- Remove Dependabot in favour of Renovate
- Update pixi lock file
- Enforce conventional commits in CI via commit-check
- Add concurrency control, shared-config sync and citation metadata
- Remove dead code and modernize idioms
- Sync shared configs
- Update pixi lock file
- Grant config-sync job explicit permissions
- Update pixi lock file
- Sync shared configs
- Gate merges on uniform aggregator checks
- Check C++ against the Core Guidelines with clang-tidy
- Build and test on linux-aarch64
- Opt in to the org-wide forbid-ship-namespace hook

### Build

- *(pixi)* Add eigen-abi-devel and nlohmann_json
- Pass CMAKE_PREFIX_PATH to the configure task
- Get Catch2 from conda-forge instead of FetchContent
- Resolve SHiP packages from ship-experiment/stable
- Keep subsystem libraries linked through link anchors
## [0.2.1] - 2026-06-18

### Bug fixes

- *(build)* Include GNUInstallDirs before add_subdirectory(subsystems)
- *(timing)* Install GMX data file and resolve path at runtime

### Miscellaneous

- Use shared release workflow from ShipSoft/.github
## [0.2.0] - 2026-06-17

### Features

- *(Calorimeter)* Add configurable calorimeter geometry (#11)
- Install build_geometry and validate_geometry executables
- *(SST)* Add DSST without frame (#19)
- *(build)* Default BUILD_SHARED_LIBS to ON
- *(tileubt)* Replace monolithic slab with tiles (#31)
- *(snd)* Add NeutrinoDetector subsystem (#32)
- *(sbt)* Integrate Surround Background Tagger into DecayVolume (#33)

### Bug fixes

- Correct scintillator density to 1.023 g/cm³ and update TimingDetector geometry
- Use find_package(SQLite3) instead of bare -lsqlite3
- Typo in directory name for licenses
- *(TimeDet)* Correct Z gap between column 2 and columns 1/3
- Install apps/ executables
- *(ci)* Add tomlplusplus dep and use legacy toml.h include

### Refactor

- Add GeoIdentifierTag and adopt hierarchical volume naming
- *(Calorimeter)* Modernise code and compute bar counts at runtime
- *(Calorimeter)* Obtain tomlplusplus via find_package

### Documentation

- Add pre-commit CI badge

### Testing

- Add inter-subsystem consistency tests

### Miscellaneous

- *(ci)* Add gersemi for CMake formatting
- Format CMake with gersemi
- Add GitHub Actions build and test workflow
- Add CI status badge
- Update gersemi hook
- *(build)* Use GNUInstallDirs
- *(build)* Drop pre-project GNUInstallDirs include and add SQLite3::SQLite3 shim
- Build and test with pixi instead of CVMFS
- Use shared ShipSoft/.github reusable pixi-cmake-build workflow
- Add release automation via git-cliff
- Drop redundant tool check in release.sh
## [0.1.0] - 2026-03-11

### Features

- Set up GeoModel project structure
- Initial SHiP geometry implementation

### Miscellaneous

- Prepare v0.1.0 release
