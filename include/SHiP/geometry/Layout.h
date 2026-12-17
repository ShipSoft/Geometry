// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#pragma once

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"
#include "SHiP/geometry/Calorimeter/CalorimeterFactory.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbConstants.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbFactory.h"
#include "SHiP/geometry/Cavern/CavernFactory.h"
#include "SHiP/geometry/DecayVolume/DecayVolumeFactory.h"
#include "SHiP/geometry/DecayVolume/SBTConstants.h"
#include "SHiP/geometry/Envelopes.h"
#include "SHiP/geometry/Magnet/MagnetFactory.h"
#include "SHiP/geometry/MuonShield/MuonShieldFactory.h"
#include "SHiP/geometry/NeutrinoDetector/NeutrinoDetectorFactory.h"
#include "SHiP/geometry/StaticChecks.h"
#include "SHiP/geometry/Target/TargetFactory.h"
#include "SHiP/geometry/TimingDetector/TimingDetectorFactory.h"
#include "SHiP/geometry/Trackers/TrackersFactory.h"
#include "SHiP/geometry/Units.h"
#include "SHiP/geometry/UpstreamTagger/UpstreamTaggerFactory.h"

#include <array>
#include <string_view>

/**
 * @brief Where each subsystem container sits in the world volume.
 *
 * Each slot pairs a subsystem's registered placement (its descriptor(), which
 * the assembler places it from) with its container half-lengths. The
 * static_asserts below check the layout as a whole: ordering along the beam,
 * no overlaps beyond the known ones, everything inside the world, and every
 * container inside its EDMS envelope (Envelopes.h). Container half-lengths
 * are read from the factories, so resizing a container is checked here as
 * well. Known deviations are bounded: each fails the build both when it is
 * fixed and when it gets worse.
 *
 * The checks run for every configuration of Configurations.h: kSlots is the
 * default one, and the others are listed behind it.
 *
 * Coordinates are in the world frame, whose origin is the front face of the
 * first target disk.
 */
namespace SHiP::geometry::layout {

using units::LengthMm;

struct Slot {
    std::string_view path;
    int id;
    LengthMm x;
    LengthMm y;
    LengthMm z;
    LengthMm halfX;
    LengthMm halfY;
    LengthMm halfZ;

    [[nodiscard]] constexpr checks::Box box() const {
        return checks::box(x, y, z, halfX, halfY, halfZ);
    }
    [[nodiscard]] constexpr checks::Span zSpan() const { return box().z; }
};

namespace detail {
inline constexpr auto mm = units::mm;
inline constexpr auto zero = 0.0 * units::mm;
}  // namespace detail

/// A factory's slot: its registered placement (descriptor()) together with
/// its container half-lengths.
template <typename Factory>
[[nodiscard]] constexpr Slot slotOf(LengthMm halfX, LengthMm halfY, LengthMm halfZ) {
    constexpr SubsystemDescriptor d = Factory::descriptor();
    return {.path = d.node,
            .id = d.id,
            .x = d.x_mm * units::mm,
            .y = d.y_mm * units::mm,
            .z = d.z_mm * units::mm,
            .halfX = halfX,
            .halfY = halfY,
            .halfZ = halfZ};
}

inline constexpr Slot kTarget =
    slotOf<TargetFactory>(TargetFactory::s_vacuumBoxHalfX, TargetFactory::s_vacuumBoxHalfY,
                          TargetFactory::s_vacuumBoxHalfZ);

inline constexpr Slot kMuonShield = slotOf<MuonShieldFactory>(
    MuonShieldFactory::s_areaHalfX, MuonShieldFactory::s_areaHalfY, MuonShieldFactory::s_areaHalfZ);

/// z 22.94-27.99 m, in the end of muon-shield magnet M5 and the whole of M6
/// (FairShip TRY_2026). Those magnets have a cavity of the SND container's
/// stepped shape cut out of their iron (MuonShieldFactory::k_sndCavity), and
/// so does the muon-shield container, so the two containers do not overlap
/// (see kCutOuts). The slot is the container's bounding box.
inline constexpr Slot kNeutrinoDetector = slotOf<NeutrinoDetectorFactory>(
    NeutrinoDetectorFactory::s_halfX, NeutrinoDetectorFactory::s_halfY,
    NeutrinoDetectorFactory::s_halfZ);

inline constexpr Slot kUpstreamTagger = slotOf<UpstreamTaggerFactory>(
    UpstreamTaggerFactory::s_halfX, UpstreamTaggerFactory::s_halfY, UpstreamTaggerFactory::s_halfZ);

inline constexpr Slot kDecayVolume =
    slotOf<DecayVolumeFactory>(sbt::kEnvelopeHalfX, sbt::kEnvelopeHalfY, sbt::kEnvelopeHalfZ);

/// The factory positions its stations relative to s_containerCentreZ, so the
/// container goes there and the stations land on their absolute z. The
/// container spans the magnet (stations 1-2 upstream, 3-4 downstream).
inline constexpr Slot kTrackers = slotOf<TrackersFactory>(
    TrackersFactory::s_halfX, TrackersFactory::s_halfY, TrackersFactory::s_containerHalfZ);

inline constexpr Slot kMagnet =
    slotOf<MagnetFactory>(MagnetFactory::s_containerHalfX, MagnetFactory::s_containerHalfY,
                          MagnetFactory::s_containerHalfZ);

inline constexpr Slot kTimingDetector = slotOf<TimingDetectorFactory>(
    TimingDetectorFactory::s_containerHalfX, TimingDetectorFactory::s_containerHalfY,
    TimingDetectorFactory::s_containerHalfZ);

inline constexpr Slot kCalorimeter =
    slotOf<CalorimeterFactory>(calo::kContainerHalfX, calo::kContainerHalfY, calo::kContainerHalfZ);

/// Takes the place of kCalorimeter in the configuration hcal-lhcb-v1.
inline constexpr Slot kCalorimeterLhcb = slotOf<CalorimeterLhcbFactory>(
    calo_lhcb::kContainerHalfX, calo_lhcb::kContainerHalfY, calo_lhcb::kContainerHalfZ);

/// The subsystems of hcal-ship-v1, the default configuration, in placement
/// order (upstream to downstream).
inline constexpr std::array kSlots{kTarget,         kMuonShield,     kNeutrinoDetector,
                                   kUpstreamTagger, kDecayVolume,    kTrackers,
                                   kMagnet,         kTimingDetector, kCalorimeter};

/// The subsystems of hcal-lhcb-v1, in the same order.
inline constexpr std::array kSlotsHcalLhcb{kTarget,         kMuonShield,     kNeutrinoDetector,
                                           kUpstreamTagger, kDecayVolume,    kTrackers,
                                           kMagnet,         kTimingDetector, kCalorimeterLhcb};

/// Two containers that overlap, although Geant4 does not support overlapping
/// siblings. Known deviations, each tracked in an issue: the overlap must lie
/// within @c region (world frame, mm), so the build fails both when one is
/// fixed and when one grows.
struct KnownOverlap {
    std::string_view a;
    std::string_view b;
    checks::Box region;
};

inline constexpr std::array kKnownOverlaps{
    // #118: the trackers container spans the whole magnet along the beam.
    KnownOverlap{.a = kTrackers.path,
                 .b = kMagnet.path,
                 .region = checks::bounds(-2607, 2607, -3360, 3601, 87220, 92220)},
};

/// A container with a cavity of another container's shape cut out of it.
/// The two boxes overlap, but the containers do not, as long as the other
/// container stays inside the cavity. The slots only know the boxes, so the
/// check takes the cavity's bounding box, @c hole (world frame); that the
/// cavity has the container's exact shape is up to the factory (the muon
/// shield derives its cavity from the SND's sections and placement).
struct CutOut {
    std::string_view from;
    std::string_view cut;
    checks::Box hole;
};

/// The SND sits in a cavity of the muon-shield container (#117).
inline constexpr std::array kCutOuts{
    CutOut{.from = kMuonShield.path,
           .cut = kNeutrinoDetector.path,
           .hole =
               [] {
                   const auto& cavity = MuonShieldFactory::k_sndCavity;
                   auto halfX = detail::zero;
                   auto halfY = detail::zero;
                   for (const auto& s : cavity) {
                       halfX = s.halfX < halfX ? halfX : s.halfX;
                       halfY = s.halfY < halfY ? halfY : s.halfY;
                   }
                   return checks::Box{.x = {.lo = -halfX, .hi = halfX},
                                      .y = {.lo = -halfY, .hi = halfY},
                                      .z = {.lo = cavity.front().zStart, .hi = cavity.back().zEnd}};
               }()},
};

// ── Layout predicates ───────────────────────────────────────────────────

/// Centres never decrease along the slot list.
template <std::size_t N>
[[nodiscard]] constexpr std::size_t firstOutOfOrder(const std::array<Slot, N>& slots) {
    return checks::firstPairFailure(slots, [](const Slot& a, const Slot& b) { return a.z <= b.z; });
}

/// The pair is listed in @p known and overlaps no further than its region.
template <std::size_t M>
[[nodiscard]] constexpr bool isKnownOverlap(const std::array<KnownOverlap, M>& known, const Slot& a,
                                            const Slot& b) {
    for (const auto& k : known) {
        if ((k.a == a.path && k.b == b.path) || (k.a == b.path && k.b == a.path)) {
            return checks::overlapsWithin(a.box(), b.box(), k.region);
        }
    }
    return false;
}

/// One of the pair has the other's shape cut out of it (listed in @p cutOuts),
/// and the other lies within that cavity.
template <std::size_t K>
[[nodiscard]] constexpr bool isCutOut(const std::array<CutOut, K>& cutOuts, const Slot& a,
                                      const Slot& b) {
    for (const auto& c : cutOuts) {
        if (c.from == a.path && c.cut == b.path) {
            return checks::contains(c.hole, b.box());
        }
        if (c.from == b.path && c.cut == a.path) {
            return checks::contains(c.hole, a.box());
        }
    }
    return false;
}

/// Index of the first slot that overlaps a later one, unless the pair is a
/// known overlap that has not grown, or one sits in a cavity cut out of the
/// other; npos if there is none.
template <std::size_t N, std::size_t M = kKnownOverlaps.size(), std::size_t K = kCutOuts.size()>
[[nodiscard]] constexpr std::size_t firstUnexpectedOverlap(
    const std::array<Slot, N>& slots, const std::array<KnownOverlap, M>& known = kKnownOverlaps,
    const std::array<CutOut, K>& cutOuts = kCutOuts) {
    for (std::size_t i = 0; i < N; ++i) {
        const Slot& a = slots.at(i);
        for (std::size_t j = i + 1; j < N; ++j) {
            const Slot& b = slots.at(j);
            if (checks::overlaps(a.box(), b.box()) && !isKnownOverlap(known, a, b) &&
                !isCutOut(cutOuts, a, b)) {
                return i;
            }
        }
    }
    return checks::npos;
}

/// The world volume built by CavernFactory, centred on the origin.
inline constexpr checks::Box kWorld = checks::box(
    CavernFactory::s_worldHalfX, CavernFactory::s_worldHalfY, CavernFactory::s_worldHalfZ);

/// Container lies inside the envelope along the beam (with @p tol of slack,
/// for values that are equal on paper but rounded differently).
[[nodiscard]] constexpr bool fitsEnvelopeZ(const Slot& slot, const envelopes::Envelope& env,
                                           LengthMm tol = 1e-6 * detail::mm) {
    return checks::contains(env.z(), slot.zSpan(), tol);
}

/// Container stays inside the envelope's largest transverse size (with
/// @p tolX and @p tolY of slack).
[[nodiscard]] constexpr bool fitsEnvelopeXY(const Slot& slot, const envelopes::Envelope& env,
                                            LengthMm tolX = detail::zero,
                                            LengthMm tolY = detail::zero) {
    const auto xReach = (slot.x < detail::zero ? -slot.x : slot.x) + slot.halfX;
    const auto yReach = (slot.y < detail::zero ? -slot.y : slot.y) + slot.halfY;
    return xReach <= env.maxHalfWidth() + tolX && yReach <= env.maxHalfHeight() + tolY;
}

// ── Layout checks ───────────────────────────────────────────────────────

static_assert(firstOutOfOrder(kSlots) == checks::npos,
              "subsystem centres must not decrease along the beam");
static_assert(firstUnexpectedOverlap(kSlots) == checks::npos,
              "two subsystem containers overlap, and the pair is not in kKnownOverlaps or "
              "kCutOuts, or overlaps beyond its recorded region");
static_assert(checks::firstFailure(kSlots,
                                   [](const Slot& s) {
                                       return checks::contains(kWorld, s.box());
                                   }) == checks::npos,
              "a subsystem container reaches outside the world volume");
// The same for hcal-lhcb-v1. The known overlaps and cut-outs below are between
// subsystems that both configurations have, so kSlots covers them.
static_assert(firstOutOfOrder(kSlotsHcalLhcb) == checks::npos,
              "hcal-lhcb-v1: subsystem centres must not decrease along the beam");
static_assert(firstUnexpectedOverlap(kSlotsHcalLhcb) == checks::npos,
              "hcal-lhcb-v1: two subsystem containers overlap unexpectedly");
static_assert(checks::contains(kWorld, kCalorimeterLhcb.box()),
              "the LHCb-type calorimeter container reaches outside the world volume");
static_assert(checks::firstFailure(kKnownOverlaps,
                                   [](const KnownOverlap& known) {
                                       for (const auto& a : kSlots) {
                                           for (const auto& b : kSlots) {
                                               if (a.path == known.a && b.path == known.b) {
                                                   return checks::overlaps(a.box(), b.box());
                                               }
                                           }
                                       }
                                       return false;
                                   }) == checks::npos,
              "a known overlap is gone (or names an unknown subsystem): "
              "drop it from kKnownOverlaps and close its issue");
static_assert(checks::firstFailure(kCutOuts,
                                   [](const CutOut& c) {
                                       for (const auto& a : kSlots) {
                                           for (const auto& b : kSlots) {
                                               if (a.path == c.from && b.path == c.cut) {
                                                   return checks::overlaps(a.box(), b.box()) &&
                                                          checks::contains(c.hole, b.box()) &&
                                                          checks::contains(a.box(), c.hole);
                                               }
                                           }
                                       }
                                       return false;
                                   }) == checks::npos,
              "a cut-out names an unknown subsystem, its container has left the cavity, or "
              "the cavity sticks out of the container it is cut from");

// ── Cavern ──────────────────────────────────────────────────────────────

/// The halls CavernFactory cuts out of the rock, in the world frame. The
/// subsystems are siblings of the rock in the world, so each must sit in a
/// hall, or it overlaps solid rock.
inline constexpr std::array kCavities = [] {
    using C = CavernFactory;
    const auto hall = [](LengthMm px, LengthMm py, LengthMm pz, LengthMm hx, LengthMm hy,
                         LengthMm hz) {
        return checks::box(px, py, pz + C::s_cavernPosZ, hx, hy, hz);
    };
    return std::array{
        hall(C::s_muonCavernPosX, C::s_muonCavernPosY, C::s_muonCavernPosZ, C::s_muonCavernHalfX,
             C::s_muonCavernHalfY, C::s_muonCavernHalfZ),
        hall(C::s_expCavernPosX, C::s_expCavernPosY, C::s_expCavernPosZ, C::s_expCavernHalfX,
             C::s_expCavernHalfY, C::s_expCavernHalfZ),
        hall(C::s_stairPosX, C::s_stairPosY, C::s_stairPosZ, C::s_stairHalfX, C::s_stairHalfY,
             C::s_stairHalfZ),
        hall(C::s_yokePitPosX, C::s_yokePitPosY, C::s_yokePitPosZ, C::s_yokePitHalfX,
             C::s_yokePitHalfY, C::s_yokePitHalfZ),
    };
}();

/// The container lies within the halls taken together: the muon shield runs
/// from TCC8 across the step into ECN3, and the magnet sits partly in the
/// yoke pit.
[[nodiscard]] constexpr bool isInCavity(const Slot& slot) {
    return checks::coveredBy(slot.box(), kCavities);
}

static_assert(checks::firstFailure(kSlots,
                                   [](const Slot& s) {
                                       return isInCavity(s) || s.path == kCalorimeter.path;
                                   }) == checks::npos,
              "a subsystem container reaches into the cavern rock");
static_assert(isInCavity(kCalorimeterLhcb),
              "the LHCb-type calorimeter container reaches into the cavern rock");
// Known deviation (#120): the ECN3 floor is 3.364 m below the beam, and the
// calorimeter container, centred on the beam, is taller than that allows. Its
// half-height of 3.5 m (the EDMS envelope) reaches 136 mm into the floor,
// although its modules fit.
inline constexpr auto kCalorimeterIntoFloor = 136.0 * detail::mm;
static_assert(!isInCavity(kCalorimeter),
              "the calorimeter container now fits the experiment hall: drop its exception above");
static_assert(checks::coveredBy(checks::shrunk(kCalorimeter.box(), kCalorimeterIntoFloor),
                                kCavities),
              "the calorimeter container reaches further into the rock than "
              "kCalorimeterIntoFloor");

// ── EDMS envelopes ──────────────────────────────────────────────────────

namespace detail {
/// Muon shield region: the hadron stopper start to the end of the last
/// magnet. The hadron stopper has no transverse size in the CSV, so the
/// transverse limits come from the magnets alone.
inline constexpr envelopes::Envelope kMuonShieldRegion = [] {
    auto env = envelopes::hull("Muon shield region", envelopes::kMuonShield);
    env.zStart = envelopes::kHadronStopper.zStart;
    return env;
}();

/// Decay volume plus the SBT shell wrapped around it.
inline constexpr envelopes::Envelope kDecayVolumeWithSBT = [] {
    auto env = envelopes::kDecayVolume;
    env.halfWidthUp = env.halfWidthUp + envelopes::kSurroundTaggerThickness;
    env.halfWidthDown = env.halfWidthDown + envelopes::kSurroundTaggerThickness;
    env.halfHeightUp = env.halfHeightUp + envelopes::kSurroundTaggerThickness;
    env.halfHeightDown = env.halfHeightDown + envelopes::kSurroundTaggerThickness;
    return env;
}();

/// Tracker stations 1 to 4, including the magnet gap between 2 and 3.
inline constexpr auto kTrackerRegion = envelopes::hull("Trackers", envelopes::kTrackerStations);

/// Split ECAL front and back plus the HCAL.
inline constexpr auto kCalorimeterRegion = envelopes::hull("Calorimeter", envelopes::kCalorimeter);
}  // namespace detail

static_assert(kTarget.zSpan().hi <= envelopes::kHadronStopper.zStart,
              "the target vacuum box reaches into the hadron stopper envelope");
static_assert(kTarget.zSpan().hi <= MuonShieldFactory::k_hadronStopper.zStart,
              "the target vacuum box reaches into the hadron stopper");
static_assert(checks::contains(envelopes::kHadronStopper.z(),
                               {.lo = MuonShieldFactory::k_hadronStopper.zStart,
                                .hi = MuonShieldFactory::k_hadronStopper.zEnd()},
                               1e-6 * detail::mm),
              "the hadron stopper is outside its EDMS envelope along z");
static_assert(fitsEnvelopeZ(kMuonShield, detail::kMuonShieldRegion),
              "the muon shield container is outside its EDMS region along z");

static_assert(fitsEnvelopeXY(kMuonShield, detail::kMuonShieldRegion),
              "the muon shield container is outside its EDMS envelope transversely");
static_assert(fitsEnvelopeXY(kNeutrinoDetector, envelopes::kNeutrinoDetector),
              "the SND container is outside its EDMS envelope transversely");
static_assert(fitsEnvelopeZ(kUpstreamTagger, envelopes::kUpstreamTagger),
              "the UBT container is outside its EDMS envelope along z");
static_assert(fitsEnvelopeZ(kDecayVolume, envelopes::kDecayVolume),
              "the decay volume container is outside its EDMS envelope along z");
static_assert(fitsEnvelopeXY(kDecayVolume, detail::kDecayVolumeWithSBT),
              "the decay volume container is outside its EDMS envelope transversely");
static_assert(fitsEnvelopeZ(kTrackers, detail::kTrackerRegion),
              "the trackers container is outside its EDMS envelope along z");
static_assert(fitsEnvelopeZ(kMagnet, envelopes::kMagnet),
              "the magnet container is outside its EDMS envelope along z");
static_assert(fitsEnvelopeXY(kTimingDetector, envelopes::kTimingDetector),
              "the timing detector container is outside its EDMS envelope transversely");
static_assert(fitsEnvelopeZ(kCalorimeter, detail::kCalorimeterRegion),
              "the calorimeter container is outside its EDMS envelope along z");
static_assert(fitsEnvelopeXY(kCalorimeter, detail::kCalorimeterRegion),
              "the calorimeter container is outside its EDMS envelope transversely");
static_assert(fitsEnvelopeXY(kCalorimeterLhcb, detail::kCalorimeterRegion),
              "the LHCb-type calorimeter container is outside its EDMS envelope transversely");

// Known deviations from the EDMS envelopes (#120). Each is bounded by its
// current size: if one is fixed, assert the positive check above instead; if
// one gets worse, the second assert fails.
inline constexpr auto kNeutrinoDetectorEarlyStart = 3461.0 * detail::mm;  // 3460 mm
inline constexpr auto kUpstreamTaggerExcessX = 1450.0 * detail::mm;
inline constexpr auto kUpstreamTaggerExcessY = 1600.0 * detail::mm;
inline constexpr auto kTrackersExcessY = 101.0 * detail::mm;
// The timing detector container is 0.5 m deep, its 2026-2 slot 0.46 m.
inline constexpr auto kTimingDetectorOverhang = 20.0 * detail::mm;
// The magnet yoke follows the integration CAD model (8.0 m wide), which is
// wider than the 6.5 m of the EDMS envelope.
inline constexpr auto kMagnetExcessX = 750.0 * detail::mm;
// The SND follows FairShip's TRY_2026 shield (in M5 and M6), while the EDMS
// envelope still follows the WARM layout, 3.46 m further downstream.
static_assert(!fitsEnvelopeZ(kNeutrinoDetector, envelopes::kNeutrinoDetector),
              "the SND container now fits the EDMS envelope: assert fitsEnvelopeZ instead");
static_assert(fitsEnvelopeZ(kNeutrinoDetector, envelopes::kNeutrinoDetector,
                            kNeutrinoDetectorEarlyStart),
              "the SND container deviates from the EDMS envelope by more than "
              "kNeutrinoDetectorEarlyStart");
static_assert(!fitsEnvelopeXY(kUpstreamTagger, envelopes::kUpstreamTagger),
              "the UBT container now fits the EDMS envelope: assert fitsEnvelopeXY instead");
static_assert(fitsEnvelopeXY(kUpstreamTagger, envelopes::kUpstreamTagger, kUpstreamTaggerExcessX,
                             kUpstreamTaggerExcessY),
              "the UBT container exceeds the EDMS envelope by more than "
              "kUpstreamTaggerExcessX/Y");
static_assert(!fitsEnvelopeXY(kMagnet, envelopes::kMagnet),
              "the magnet container now fits the EDMS envelope: assert fitsEnvelopeXY instead");
static_assert(fitsEnvelopeXY(kMagnet, envelopes::kMagnet, kMagnetExcessX),
              "the magnet container exceeds the EDMS envelope by more than kMagnetExcessX");
// The tracker stations follow the integration CAD model, which reaches
// 3.601 m above the beam, 101 mm higher than the EDMS envelope.
static_assert(!fitsEnvelopeXY(kTrackers, detail::kTrackerRegion),
              "the trackers container now fits the EDMS envelope: assert fitsEnvelopeXY instead");
static_assert(fitsEnvelopeXY(kTrackers, detail::kTrackerRegion, detail::zero, kTrackersExcessY),
              "the trackers container exceeds the EDMS envelope by more than kTrackersExcessY");
static_assert(!fitsEnvelopeZ(kTimingDetector, envelopes::kTimingDetector),
              "the timing detector now fits the EDMS envelope: assert fitsEnvelopeZ instead");
static_assert(fitsEnvelopeZ(kTimingDetector, envelopes::kTimingDetector, kTimingDetectorOverhang),
              "the timing detector deviates from the EDMS envelope by more than "
              "kTimingDetectorOverhang");
// The calorimeter of hcal-lhcb-v1 starts with the EDMS envelope, but is 5.62 m
// deep where that has 2.90 m: the LHCb modules alone are 1.66 m long, and there
// is 2 m of iron around them. Nothing stands behind it in the hall.
inline constexpr auto kCalorimeterLhcbOverrun = 2722.0 * detail::mm;  // 2721 mm
static_assert(detail::kCalorimeterRegion.zStart - 1e-6 * detail::mm <= kCalorimeterLhcb.zSpan().lo,
              "the LHCb-type calorimeter starts in front of its EDMS envelope");
static_assert(!fitsEnvelopeZ(kCalorimeterLhcb, detail::kCalorimeterRegion),
              "the LHCb-type calorimeter now fits the EDMS envelope: assert fitsEnvelopeZ instead");
static_assert(fitsEnvelopeZ(kCalorimeterLhcb, detail::kCalorimeterRegion, kCalorimeterLhcbOverrun),
              "the LHCb-type calorimeter exceeds the EDMS envelope by more than "
              "kCalorimeterLhcbOverrun");

// ── Trackers against their neighbours ──────────────────────────────────

/// Absolute z-span of one tracker station.
[[nodiscard]] constexpr checks::Span trackerStation(LengthMm centreZ) {
    return checks::span(centreZ, TrackersFactory::s_halfZ);
}

inline constexpr std::array kTrackerStationZ{
    TrackersFactory::s_station1Z, TrackersFactory::s_station2Z, TrackersFactory::s_station3Z,
    TrackersFactory::s_station4Z};
static_assert(kTrackerStationZ.size() == envelopes::kTrackerStations.size());
static_assert(
    [] {
        for (std::size_t i = 0; i < kTrackerStationZ.size(); ++i) {
            if (!checks::contains(envelopes::kTrackerStations[i].z(),
                                  trackerStation(kTrackerStationZ[i]), 1e-6 * detail::mm)) {
                return false;
            }
        }
        return true;
    }(),
    "a tracker station is outside its EDMS envelope");
static_assert(trackerStation(TrackersFactory::s_station2Z).hi <= kMagnet.zSpan().lo &&
                  kMagnet.zSpan().hi <= trackerStation(TrackersFactory::s_station3Z).lo,
              "the spectrometer magnet must sit between tracker stations 2 and 3");
static_assert(checks::contains({.lo = trackerStation(TrackersFactory::s_station2Z).hi,
                                .hi = kMagnet.zSpan().lo},
                               checks::span(TrackersFactory::s_trackerMagnetZ,
                                            TrackersFactory::s_trackerMagnetHalfZ)),
              "the tracker-magnet marker must sit in the gap between station 2 and the magnet");

}  // namespace SHiP::geometry::layout
