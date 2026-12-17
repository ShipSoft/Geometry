// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbFactory.h"

#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbChannels.h"
#include "SHiP/geometry/CalorimeterLhcb/CalorimeterLhcbConstants.h"
#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/Placement.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoMaterial.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoSerialIdentifier.h>
#include <GeoModelKernel/GeoSerialTransformer.h>
#include <GeoModelKernel/GeoShape.h>
#include <GeoModelKernel/GeoShapeShift.h>
#include <GeoModelKernel/GeoShapeSubtraction.h>
#include <GeoModelKernel/GeoTransform.h>
#include <GeoModelKernel/GeoTube.h>
#include <GeoModelKernel/GeoVPhysVol.h>
#include <GeoModelKernel/GeoXF.h>

#include <GeoGenericFunctions/Variable.h>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace SHiP::geometry {

using calo::LayerCode;
using units::gm;
using units::LengthMm;
using units::mm;

namespace {

namespace cl = calo_lhcb;

constexpr const char* kBase = "/SHiP/calorimeter_lhcb";

// The full name of a volume, from its name within the calorimeter ("/pad").
std::string path(std::string_view name) {
    return std::string(kBase).append(name);
}

// ── Helpers ─────────────────────────────────────────────────────────────────

GeoIntrusivePtr<const GeoLogVol> boxLog(const std::string& name, LengthMm x, LengthMm y, LengthMm z,
                                        const GeoIntrusivePtr<const GeoMaterial>& material) {
    return make_intrusive<GeoLogVol>(
        name, make_intrusive<GeoBox>(0.5 * gm(x), 0.5 * gm(y), 0.5 * gm(z)), material);
}

// A volume around a new box.
GeoIntrusivePtr<GeoPhysVol> boxVolume(const std::string& name, LengthMm x, LengthMm y, LengthMm z,
                                      const GeoIntrusivePtr<const GeoMaterial>& material) {
    return make_intrusive<GeoPhysVol>(boxLog(name, x, y, z, material));
}

// Places a volume that needs no id.
void place(GeoVPhysVol& mother, const PVLink& child, const std::string& name, LengthMm x,
           LengthMm y, LengthMm z) {
    mother.add(make_intrusive<GeoNameTag>(name));
    mother.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(gm(x), gm(y), gm(z))));
    mother.add(child);
}

enum class Axis : std::uint8_t { X, Y };

// A row of identical volumes, spaced evenly along `axis`. The volume at
// position i gets the id firstId + i: the ids in CalorimeterLhcbChannels.h have
// the running index in their lowest bits for this.
struct Row {
    PVConstLink unit;
    std::string name;
    int firstId;
    int n;
    Axis axis;
    LengthMm first;  // position of number 0 along the axis
    LengthMm pitch;
    LengthMm across;  // position along the other transverse axis
    LengthMm z;
    GeoTrf::Transform3D rotation = GeoTrf::Transform3D::Identity();
};

void placeRow(GeoVPhysVol& mother, const Row& row) {
    // Pow(unitStep, f) moves by f(i) mm. The genfunction does its own double
    // maths, so the positions are converted to GeoModel units up front.
    const bool alongX = row.axis == Axis::X;
    const double step = gm(1.0 * mm);
    const GeoTrf::Translate3D unitStep(alongX ? step : 0.0, alongX ? 0.0 : step, 0.0);
    const double across = gm(row.across);
    const GeoTrf::Translate3D offset(alongX ? 0.0 : across, alongX ? across : 0.0, gm(row.z));
    // Bound as a Transform3D, not converted to one, which would slice it.
    const GeoTrf::Transform3D& origin = offset;

    const GeoGenfun::Variable i;
    GeoGenfun::GENFUNCTION position = gm(row.first) + gm(row.pitch) * i;
    GeoXF::TRANSFUNCTION placement = origin * GeoXF::Pow(unitStep, position) * row.rotation;

    mother.add(make_intrusive<GeoNameTag>(row.name));
    mother.add(make_intrusive<GeoSerialIdentifier>(row.firstId));
    mother.add(make_intrusive<GeoSerialTransformer>(row.unit, &placement, row.n));
}

// ── ECAL ────────────────────────────────────────────────────────────────────

// The volumes that all modules and layers of the ECAL share.
struct EcalParts {
    GeoIntrusivePtr<const GeoLogVol> barLayer;  // air around a layer of bars
    GeoIntrusivePtr<const GeoLogVol> casing;    // of an HPL
    GeoIntrusivePtr<GeoPhysVol> lead;
    GeoIntrusivePtr<GeoPhysVol> wideAlongX;
    GeoIntrusivePtr<GeoPhysVol> wideAlongY;
    GeoIntrusivePtr<GeoPhysVol> thinAlongX;
    GeoIntrusivePtr<GeoPhysVol> thinAlongY;
    GeoIntrusivePtr<GeoPhysVol> fibre;  // cladding with its sensitive core
};

EcalParts makeEcalParts(const Materials& materials) {
    const auto air = materials.requireMaterial("Air");
    const auto pvt = materials.requireMaterial("PVT");
    const auto polystyrene = materials.requireMaterial("Polystyrene");
    const LengthMm plate = calo::kPlateXY;
    const LengthMm wide = calo::kWidePVTBarPitch;
    const LengthMm thin = calo::kThinPSBarPitch;
    const LengthMm bar = calo::kScintThickness;

    // The core is the sensitive part. It is the same volume in every fibre, so
    // the id is on the cladding, one level above it.
    const double halfLength = 0.5 * gm(plate);
    const auto fibre = make_intrusive<GeoPhysVol>(make_intrusive<GeoLogVol>(
        path("/ecal_cladding"),
        make_intrusive<GeoTube>(0.0, 0.5 * gm(calo::kFiberDiameter), halfLength), polystyrene));
    fibre->add(make_intrusive<GeoNameTag>(path("/fibre_core")));
    fibre->add(make_intrusive<GeoPhysVol>(make_intrusive<GeoLogVol>(
        path("/fibre_core"),
        make_intrusive<GeoTube>(0.0, 0.5 * gm(calo::kFiberCoreDiameter), halfLength),
        polystyrene)));

    return {.barLayer = boxLog(path("/ecal_layer"), plate, plate, bar, air),
            .casing = boxLog(path("/ecal_hpl"), plate, plate, cl::kHplThickness,
                             materials.requireMaterial("Aluminium")),
            .lead = boxVolume(path("/ecal_lead"), plate, plate, calo::kLeadThickness,
                              materials.requireMaterial("Lead")),
            .wideAlongX = boxVolume(path("/bar_wide_h"), plate, wide, bar, pvt),
            .wideAlongY = boxVolume(path("/bar_wide_v"), wide, plate, bar, pvt),
            .thinAlongX = boxVolume(path("/bar_thin_h"), plate, thin, bar, polystyrene),
            .thinAlongY = boxVolume(path("/bar_thin_v"), thin, plate, bar, polystyrene),
            .fibre = fibre};
}

// One layer of bars. Each has its own ids, so each is a volume of its own.
GeoIntrusivePtr<GeoPhysVol> makeBarLayer(const EcalParts& parts, LayerCode code, int firstId) {
    const bool alongX = cl::runsAlongX(code);
    const bool wide = code == LayerCode::WidePVT_H || code == LayerCode::WidePVT_V;
    const int n = wide ? calo::kWidePVTBarCount : calo::kThinPSBarCount;
    const LengthMm pitch = wide ? calo::kWidePVTBarPitch : calo::kThinPSBarPitch;
    const auto& widePart = alongX ? parts.wideAlongX : parts.wideAlongY;
    const auto& thinPart = alongX ? parts.thinAlongX : parts.thinAlongY;

    const auto layer = make_intrusive<GeoPhysVol>(parts.barLayer);
    placeRow(*layer, {.unit = wide ? widePart : thinPart,
                      .name = path("/bar"),
                      .firstId = firstId,
                      .n = n,
                      .axis = alongX ? Axis::Y : Axis::X,
                      .first = cl::inRow(0, n, pitch),
                      .pitch = pitch,
                      .across = 0.0 * mm,
                      .z = 0.0 * mm});
    return layer;
}

// One HPL: a solid aluminium casing with three close-packed rows of fibres.
GeoIntrusivePtr<GeoPhysVol> makeHpl(const EcalParts& parts, LayerCode code, int moduleX,
                                    int moduleY, int layer) {
    const bool alongX = cl::runsAlongX(code);
    // A GeoTube lies along Z.
    const GeoTrf::RotateY3D zToX(gm(-90.0 * units::deg));
    const GeoTrf::RotateX3D zToY(gm(90.0 * units::deg));
    const GeoTrf::Transform3D& rotationX = zToX;
    const GeoTrf::Transform3D& rotationY = zToY;

    const auto casing = make_intrusive<GeoPhysVol>(parts.casing);
    for (int sublayer = 0; sublayer < calo::kHplSublayers; ++sublayer) {
        const auto first = calo::fibreCentre(sublayer, 0);
        placeRow(*casing, {.unit = parts.fibre,
                           .name = path("/ecal_cladding"),
                           .firstId = cl::id(cl::EcalFibre{.moduleX = moduleX,
                                                           .moduleY = moduleY,
                                                           .layer = layer,
                                                           .sublayer = sublayer,
                                                           .fibre = 0}),
                           .n = calo::fibresPerSublayer(sublayer),
                           .axis = alongX ? Axis::Y : Axis::X,
                           .first = first.across,
                           .pitch = calo::kFiberDiameter,
                           .across = 0.0 * mm,
                           .z = first.z,
                           .rotation = alongX ? rotationX : rotationY});
    }
    return casing;
}

GeoIntrusivePtr<GeoPhysVol> makeEcalModule(const EcalParts& parts,
                                           const GeoIntrusivePtr<const GeoLogVol>& moduleLog,
                                           int moduleX, int moduleY) {
    const auto module = make_intrusive<GeoPhysVol>(moduleLog);
    LengthMm front = -0.5 * cl::kEcalDepth;
    int lead = 0;
    int layer = 0;  // index in kEcalReadout
    for (const LayerCode code : cl::kEcalLayers) {
        const LengthMm thickness = cl::ecalLayerThickness(code);
        const LengthMm z = front + 0.5 * thickness;
        front += thickness;
        if (code == LayerCode::AirGap) {
            continue;
        }
        if (code == LayerCode::Absorber) {
            place(*module, parts.lead, std::format("{}/ecal_lead_{}", kBase, lead++), 0.0 * mm,
                  0.0 * mm, z);
            continue;
        }
        PVLink volume;
        if (cl::isFibreLayer(code)) {
            volume = makeHpl(parts, code, moduleX, moduleY, layer);
        } else {
            const cl::EcalBar first{
                .moduleX = moduleX, .moduleY = moduleY, .layer = layer, .bar = 0};
            volume = makeBarLayer(parts, code, cl::id(first));
        }
        place(*module, volume, std::format("{}/ecal_layer_{}", kBase, layer), 0.0 * mm, 0.0 * mm,
              z);
        ++layer;
    }
    return module;
}

void buildEcal(GeoVPhysVol& container, const Materials& materials) {
    const EcalParts parts = makeEcalParts(materials);
    const auto moduleLog = boxLog(path("/ecal_module"), calo::kPlateXY, calo::kPlateXY,
                                  cl::kEcalDepth, materials.requireMaterial("Air"));
    for (int moduleY = 0; moduleY < calo::kModuleNY; ++moduleY) {
        for (int moduleX = 0; moduleX < calo::kModuleNX; ++moduleX) {
            place(container, makeEcalModule(parts, moduleLog, moduleX, moduleY),
                  std::format("{}/ecal_module_x{}y{}", kBase, moduleX, moduleY),
                  cl::ecalModuleX(moduleX), cl::ecalModuleY(moduleY),
                  -cl::kContainerHalfZ + 0.5 * cl::kEcalDepth);
        }
    }
}

// ── SPD and PS ──────────────────────────────────────────────────────────────

// A pad, the same volume in the SPD and the PS.
GeoIntrusivePtr<GeoPhysVol> makePad(const Materials& materials) {
    const LengthMm side = cl::kPadPitch - cl::kPadClearance;
    return boxVolume(path("/pad"), side, side, cl::kPadThickness - cl::kPadClearance,
                     materials.requireMaterial("CaloScint"));
}

// One plane of pads, the SPD or the PS.
GeoIntrusivePtr<GeoPhysVol> makePadPlane(const std::string& name, cl::Element plane,
                                         const PVConstLink& pad, const Materials& materials) {
    const auto envelope = boxVolume(path(name), cl::kPadPlaneX, cl::kPadPlaneY, cl::kPadThickness,
                                    materials.requireMaterial("Air"));
    for (int x = 0; x < cl::kPadsX; ++x) {
        const cl::Pad bottom{.x = x, .y = 0};
        placeRow(*envelope,
                 {.unit = pad,
                  .name = path(name) + "_pad",
                  .firstId = plane == cl::Element::SpdPad ? cl::spdId(bottom) : cl::psId(bottom),
                  .n = cl::kPadsY,
                  .axis = Axis::Y,
                  .first = cl::padY(0),
                  .pitch = cl::kPadPitch,
                  .across = cl::padX(x),
                  .z = 0.0 * mm});
    }
    return envelope;
}

// ── HCAL ────────────────────────────────────────────────────────────────────

// A box with holes of the given radius drilled along x, at y = 0 and at the
// given z. The holes are cut out rather than filled with volumes of air: what
// is in them is then the air around the box.
GeoIntrusivePtr<const GeoShape> drilledBox(LengthMm x, LengthMm y, LengthMm z, LengthMm radius,
                                           const std::vector<LengthMm>& holes) {
    GeoIntrusivePtr<const GeoShape> shape =
        make_intrusive<GeoBox>(0.5 * gm(x), 0.5 * gm(y), 0.5 * gm(z));
    for (const LengthMm hole : holes) {
        // Longer than the box is wide, so that no skin is left at its faces.
        const auto drill = make_intrusive<GeoTube>(0.0, gm(radius), 0.5 * gm(x + 1.0 * mm));
        const GeoTrf::Transform3D alongX =
            GeoTrf::Translate3D(0.0, 0.0, gm(hole)) * GeoTrf::RotateY3D(gm(90.0 * units::deg));
        shape = GeoIntrusivePtr<const GeoShape>{&shape->subtract(*drill << alongX)};
    }
    return shape;
}

// The volumes that all cells of the HCAL share.
struct HcalParts {
    GeoIntrusivePtr<GeoPhysVol> plate;          // master plate
    GeoIntrusivePtr<GeoPhysVol> slot;           // air slot with its sensitive tile
    GeoIntrusivePtr<const GeoLogVol> spacersA;  // the iron of an even tile layer, with its holes
    GeoIntrusivePtr<const GeoLogVol> spacersB;  // and of an odd one
    GeoIntrusivePtr<const GeoLogVol> cell;
};

HcalParts makeHcalParts(const Materials& materials) {
    const auto air = materials.requireMaterial("Air");
    const auto iron = materials.requireMaterial("Iron");

    std::vector<LengthMm> allSteps;
    allSteps.reserve(cl::kHcalSteps);
    for (int step = 0; step < cl::kHcalSteps; ++step) {
        allSteps.push_back(cl::hcalStepZ(step));
    }
    const auto plateShape = drilledBox(cl::kHcalPlateX, cl::kHcalPlateY, cl::kHcalLaminate,
                                       cl::kHcalPlateHoleRadius, allSteps);

    // The tile is the same volume in every slot, so the id is on the slot, one
    // level above it.
    const auto slot =
        boxVolume(path("/hcal_slot"), cl::kHcalLayerX, cl::kHcalSpacerY, cl::kHcalSlotLength, air);
    slot->add(make_intrusive<GeoNameTag>(path("/tile")));
    slot->add(make_intrusive<GeoPhysVol>(
        make_intrusive<GeoLogVol>(path("/tile"),
                                  drilledBox(cl::kHcalTileX, cl::kHcalTileY, cl::kHcalTileLength,
                                             cl::kHcalTileHoleRadius, {0.0 * mm}),
                                  materials.requireMaterial("CaloScint"))));

    // A layer is solid iron with the slots placed in it. Its own calibration
    // holes are in the steps without a slot, which are those of the other
    // kind of layer.
    const auto spacers = [&](const std::string& name, int otherLayer) {
        std::vector<LengthMm> holes;
        holes.reserve(cl::kHcalTilesPerLayer);
        for (int n = 0; n < cl::kHcalTilesPerLayer; ++n) {
            holes.push_back(cl::hcalStepZ(cl::hcalTileStep(otherLayer, n)));
        }
        return make_intrusive<GeoLogVol>(
            path(name),
            drilledBox(cl::kHcalLayerX, cl::kHcalSpacerY, cl::kHcalLaminate,
                       cl::kHcalPlateHoleRadius, holes),
            iron);
    };

    return {
        .plate = make_intrusive<GeoPhysVol>(
            make_intrusive<GeoLogVol>(path("/hcal_plate"), plateShape, iron)),
        .slot = slot,
        .spacersA = spacers("/hcal_spacers_a", 1),
        .spacersB = spacers("/hcal_spacers_b", 0),
        .cell = boxLog(path("/hcal_cell"), cl::kHcalCellX, cl::kHcalCellY, cl::kHcalLaminate, air)};
}

// One readout cell: 26 master plates and 26 tile layers side by side in x.
GeoIntrusivePtr<GeoPhysVol> makeHcalCell(const HcalParts& parts, int cellX, int cellY) {
    const auto cell = make_intrusive<GeoPhysVol>(parts.cell);
    for (int layer = 0; layer < cl::kHcalLayers; ++layer) {
        place(*cell, parts.plate, path("/hcal_plate"), cl::hcalPlateX(layer), 0.0 * mm, 0.0 * mm);

        const auto spacers =
            make_intrusive<GeoPhysVol>(layer % 2 == 0 ? parts.spacersA : parts.spacersB);
        for (int n = 0; n < cl::kHcalTilesPerLayer; ++n) {
            const int step = cl::hcalTileStep(layer, n);
            placeChild(*spacers, parts.slot, path("/hcal_slot"),
                       cl::id(cl::HcalTile{.x = cellX, .y = cellY, .layer = layer, .step = step}),
                       GeoTrf::Translate3D(0.0, 0.0, gm(cl::hcalStepZ(step))));
        }
        place(*cell, spacers, path("/hcal_spacers"), cl::hcalLayerX(layer), 0.0 * mm, 0.0 * mm);
    }
    return cell;
}

GeoIntrusivePtr<GeoPhysVol> makeHcal(const Materials& materials) {
    const auto air = materials.requireMaterial("Air");
    const auto iron = materials.requireMaterial("Iron");
    const HcalParts parts = makeHcalParts(materials);

    const auto moduleLog =
        boxLog(path("/hcal_module"), cl::kHcalX, cl::kHcalCellY, cl::kHcalDepth, air);
    const auto frontFace =
        boxVolume(path("/hcal_front_face"), cl::kHcalX, cl::kHcalCellY, cl::kHcalFrontFace, iron);
    const auto backFace =
        boxVolume(path("/hcal_back_face"), cl::kHcalX, cl::kHcalCellY, cl::kHcalBackFace, iron);
    const auto backHolder =
        boxVolume(path("/hcal_back_holder"), cl::kHcalX, cl::kHcalCellY, cl::kHcalBackHolder, iron);

    // Centres along z, from the centre of the module.
    const LengthMm laminateFront = -0.5 * cl::kHcalDepth + cl::kHcalFrontFace;
    const LengthMm backFaceFront = laminateFront + cl::kHcalLaminate;
    const LengthMm holderFront = backFaceFront + cl::kHcalBackFace;

    const auto wall = boxVolume(path("/hcal"), cl::kHcalX, cl::kHcalY, cl::kHcalDepth, air);
    for (int y = 0; y < cl::kHcalCellsY; ++y) {
        const auto module = make_intrusive<GeoPhysVol>(moduleLog);
        place(*module, frontFace, path("/hcal_front_face"), 0.0 * mm, 0.0 * mm,
              laminateFront - 0.5 * cl::kHcalFrontFace);
        for (int x = 0; x < cl::kHcalCellsX; ++x) {
            place(*module, makeHcalCell(parts, x, y),
                  std::format("{}/hcal_cell_x{}y{}", kBase, x, y), cl::hcalCellX(x), 0.0 * mm,
                  laminateFront + 0.5 * cl::kHcalLaminate);
        }
        place(*module, backFace, path("/hcal_back_face"), 0.0 * mm, 0.0 * mm,
              backFaceFront + 0.5 * cl::kHcalBackFace);
        place(*module, backHolder, path("/hcal_back_holder"), 0.0 * mm, 0.0 * mm,
              holderFront + 0.5 * cl::kHcalBackHolder);
        place(*wall, module, std::format("{}/hcal_module_y{}", kBase, y), 0.0 * mm,
              cl::hcalCellY(y), 0.0 * mm);
    }
    return wall;
}

}  // namespace

CalorimeterLhcbFactory::CalorimeterLhcbFactory(const Materials& materials)
    : m_materials(&materials) {}

/// Build the container and place the stack in it, from upstream.
GeoIntrusivePtr<GeoPhysVol> CalorimeterLhcbFactory::build() const {
    const auto air = m_materials->requireMaterial("Air");
    const auto iron = m_materials->requireMaterial("Iron");
    const auto lead = m_materials->requireMaterial("Lead");

    const auto container = boxVolume(kBase, 2.0 * cl::kContainerHalfX, 2.0 * cl::kContainerHalfY,
                                     cl::kStackDepth, air);
    // `front` and `depth` of an item of the stack, as in the constants.
    const auto placeItem = [&container](const PVLink& item, const std::string& name, LengthMm front,
                                        LengthMm depth) {
        place(*container, item, path(name), 0.0 * mm, 0.0 * mm,
              -cl::kContainerHalfZ + front + 0.5 * depth);
    };
    const auto placeAbsorber = [&placeItem](const std::string& name,
                                            const GeoIntrusivePtr<const GeoMaterial>& material,
                                            LengthMm front, LengthMm depth) {
        placeItem(boxVolume(path(name), 2.0 * cl::kAbsorberHalfX, 2.0 * cl::kAbsorberHalfY, depth,
                            material),
                  name, front, depth);
    };

    // Both pad planes place the same pad, so that it is one volume.
    const auto pad = makePad(*m_materials);

    buildEcal(*container, *m_materials);
    placeAbsorber("/front_lead", lead, cl::kLeadFront, cl::kFrontLeadThickness);
    placeAbsorber("/front_iron", iron, cl::kFrontIronFront, cl::kFrontIronThickness);
    placeItem(makePadPlane("/spd", cl::Element::SpdPad, pad, *m_materials), "/spd", cl::kSpdFront,
              cl::kPadThickness);
    placeItem(makeHcal(*m_materials), "/hcal", cl::kHcalFront, cl::kHcalDepth);
    placeAbsorber("/back_iron", iron, cl::kBackIronFront, cl::kBackIronThickness);
    placeItem(makePadPlane("/ps", cl::Element::PsPad, pad, *m_materials), "/ps", cl::kPsFront,
              cl::kPadThickness);
    return container;
}

// Static self-registration, and a link anchor the generated builder code calls.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization,cert-err58-cpp,misc-use-internal-linkage)
REGISTER_SUBSYSTEM(CalorimeterLhcbFactory)

}  // namespace SHiP::geometry
