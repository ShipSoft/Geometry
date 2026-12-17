// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include "SHiP/geometry/Calorimeter/CalorimeterFactory.h"

#include "SHiP/geometry/Calorimeter/CaloBarLayer.h"
#include "SHiP/geometry/Calorimeter/CaloFibreHPLayer.h"
#include "SHiP/geometry/Calorimeter/CalorimeterConstants.h"
#include "SHiP/geometry/Materials.h"
#include "SHiP/geometry/SubsystemRegistry.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIdentifierTag.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoTransform.h>

#include <array>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>

namespace SHiP::geometry {

using units::gm;

namespace {

using calo::LayerCode;

/// The calorimeter's materials, all resolved before any volume is built.
struct CaloMaterials {
    GeoIntrusivePtr<const GeoMaterial> air;
    GeoIntrusivePtr<const GeoMaterial> aluminium;
    GeoIntrusivePtr<const GeoMaterial> polystyrene;
    GeoIntrusivePtr<const GeoMaterial> pvt;
    GeoIntrusivePtr<const GeoMaterial> lead;
    GeoIntrusivePtr<const GeoMaterial> iron;

    explicit CaloMaterials(const Materials& materials)
        : air(materials.requireMaterial("Air")),
          aluminium(materials.requireMaterial("Aluminium")),
          polystyrene(materials.requireMaterial("Polystyrene")),
          pvt(materials.requireMaterial("PVT")),
          lead(materials.requireMaterial("Lead")),
          iron(materials.requireMaterial("Iron")) {}
};

/// A filled bar or HPL layer, built once and placed in every slot of its type
/// in every module.
struct SharedLayer {
    std::string_view type;  ///< in volume names, e.g. "thin_ps_h" or "hpl_y"
    GeoIntrusivePtr<GeoPhysVol> volume;
};

/// The shared layers, indexed by their layer code. The bar and HPL codes come
/// first in LayerCode, so the table is filled in enum order.
constexpr auto kSharedLayerCount = static_cast<std::size_t>(LayerCode::Absorber);
static_assert(static_cast<int>(LayerCode::WidePVT_H) == 0 &&
                  static_cast<int>(LayerCode::WidePVT_V) == 1 &&
                  static_cast<int>(LayerCode::ThinPS_H) == 2 &&
                  static_cast<int>(LayerCode::ThinPS_V) == 3 &&
                  static_cast<int>(LayerCode::FibreHPL_Y) == 4 &&
                  static_cast<int>(LayerCode::FibreHPL_X) == 5 &&
                  static_cast<int>(LayerCode::AirGap) == 7,
              "the shared-layer table follows the order of LayerCode");
using SharedLayers = std::array<SharedLayer, kSharedLayerCount>;

/**
 * Places the layers of one module in the container, front to back, keeping
 * the z cursor and the layer count. Layers are counted from 0 in each module;
 * their copy numbers also encode the module, so they are unique across the
 * calorimeter.
 */
class ModuleStack {
   public:
    /// One calorimeter section (ECAL or HCAL).
    struct Section {
        std::string_view prefix;  ///< "ecal" or "hcal"
        std::span<const LayerCode> layerCodes;
        GeoIntrusivePtr<GeoPhysVol> absorber;  ///< the section's plate, shared by all its slots
        units::LengthMm absorberThickness;
        bool numberAbsorbers;          ///< HCAL: name each plate by its index
        bool incrementGlobalOnAirGap;  ///< ECAL: false, HCAL: true
    };

    ModuleStack(GeoPhysVol& container, const SharedLayers& shared, int moduleX, int moduleY,
                double offsetX, double offsetY)
        : m_container(&container),
          m_shared(&shared),
          m_module(calo::moduleIndex(moduleX, moduleY)),
          m_moduleTag(std::format("_MX{}Y{}", moduleX, moduleY)),
          m_offsetX(offsetX),
          m_offsetY(offsetY) {}

    /// Leaves a gap of @p thickness before the next layer.
    void skip(units::LengthMm thickness) { m_z += gm(thickness); }

    void placeSection(const Section& sec);

   private:
    /// Places @p volume as the next layer, @p thickness deep.
    void place(const std::string& name, const PVLink& volume, units::LengthMm thickness);

    GeoPhysVol* m_container;
    const SharedLayers* m_shared;
    int m_module;
    std::string m_moduleTag;
    double m_offsetX;
    double m_offsetY;
    double m_z = -0.5 * gm(calo::kTotalStackZ);  // the stack is centred at z = 0
    int m_layerId = 0;
};

void ModuleStack::place(const std::string& name, const PVLink& volume, units::LengthMm thickness) {
    const double z = gm(thickness);
    m_container->add(make_intrusive<GeoNameTag>(name));
    m_container->add(
        make_intrusive<GeoIdentifierTag>(calo::layerCopyNumber(m_module, m_layerId++)));
    m_container->add(
        make_intrusive<GeoTransform>(GeoTrf::Translate3D(m_offsetX, m_offsetY, m_z + (0.5 * z))));
    m_container->add(volume);
    m_z += z;
}

void ModuleStack::placeSection(const Section& sec) {
    using enum LayerCode;
    int globalLayerIdx = 0;
    int scintLayerIdx = 0;
    int absorberIdx = 0;

    for (const LayerCode code : sec.layerCodes) {
        // The same thicknesses that kTotalStackZ and its checks are built from.
        const auto thickness = calo::layerThickness(code, sec.absorberThickness);

        if (code == AirGap) {
            skip(thickness);
            if (sec.incrementGlobalOnAirGap) {
                ++globalLayerIdx;
            }
            continue;
        }

        const auto basePath = std::format("/SHiP/calorimeter/{}/gl{}", sec.prefix, globalLayerIdx);
        if (code == Absorber) {
            const auto name = sec.numberAbsorbers
                                  ? std::format("{}_iron_{}{}", basePath, absorberIdx, m_moduleTag)
                                  : std::format("{}_lead{}", basePath, m_moduleTag);
            place(name, sec.absorber, thickness);
            ++absorberIdx;
            ++globalLayerIdx;
            continue;
        }

        // Bar and HPL layers: the shared, filled volume for this type.
        const auto& layer = m_shared->at(static_cast<std::size_t>(code));
        place(std::format("{}_sl{}_{}{}", basePath, scintLayerIdx, layer.type, m_moduleTag),
              layer.volume, thickness);
        ++globalLayerIdx;
        ++scintLayerIdx;
    }
}

/// The absorber plates, each built once and placed in every absorber slot of
/// its section in every module.
struct SharedAbsorbers {
    GeoIntrusivePtr<GeoPhysVol> lead;
    GeoIntrusivePtr<GeoPhysVol> iron;
};

/// Places one module's ECAL and HCAL layers in @p container.
void placeModule(GeoPhysVol& container, const SharedLayers& shared,
                 const SharedAbsorbers& absorbers, int moduleX, int moduleY, double offsetX,
                 double offsetY) {
    ModuleStack stack(container, shared, moduleX, moduleY, offsetX, offsetY);
    stack.placeSection({.prefix = "ecal",
                        .layerCodes = calo::kEcalLayers,
                        .absorber = absorbers.lead,
                        .absorberThickness = calo::kLeadThickness,
                        .numberAbsorbers = false,
                        .incrementGlobalOnAirGap = false});
    stack.skip(calo::kGapEcalHcal);
    stack.placeSection({.prefix = "hcal",
                        .layerCodes = calo::kHcalLayers,
                        .absorber = absorbers.iron,
                        .absorberThickness = calo::kIronThickness,
                        .numberAbsorbers = true,
                        .incrementGlobalOnAirGap = true});
}

}  // namespace

// ── constructor ──────────────────────────────────────────────────────────────

CalorimeterFactory::CalorimeterFactory(Materials& materials) : m_materials(materials) {}

// ── build ────────────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> CalorimeterFactory::build() {
    const CaloMaterials mats(m_materials);

    // Fixed-size container — must match the SHiP subsystem envelope so that
    // the geometry consistency tests and the overlap check pass.
    const auto containerBox = make_intrusive<GeoBox>(
        gm(calo::kContainerHalfX), gm(calo::kContainerHalfY), gm(calo::kContainerHalfZ));
    const auto containerLog =
        make_intrusive<GeoLogVol>("/SHiP/calorimeter", containerBox, mats.air);
    const auto containerPhys = make_intrusive<GeoPhysVol>(containerLog);

    // Every layer of one type is identical, so each type is built once,
    // filled, and placed in every slot of every module: the scintillator
    // layers here, the absorber plates below.
    const double plateXY = gm(calo::kPlateXY);
    const double scintZ = gm(calo::kScintThickness);
    const double wideW = gm(calo::kWidePVTBarPitch);
    const double thinW = gm(calo::kThinPSBarPitch);

    const auto barEnvShape = make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * plateXY, 0.5 * scintZ);
    const auto barLayer = [&](std::string_view type, const GeoIntrusivePtr<const GeoMaterial>& mat,
                              double barX, double barY, units::LengthMm pitch, int nBars,
                              BarAxis axis) {
        const auto name = std::format("/SHiP/calorimeter/{}", type);
        const auto barLog = make_intrusive<GeoLogVol>(
            name, make_intrusive<GeoBox>(0.5 * barX, 0.5 * barY, 0.5 * scintZ), mat);
        const auto envLog = make_intrusive<GeoLogVol>(name + "_env", barEnvShape, mats.air);
        return SharedLayer{.type = type,
                           .volume = calo_bar::makeLayer(envLog, barLog, pitch, nBars, axis, type)};
    };
    const auto hplLayer = [&](std::string_view type, bool fibresAlongY) {
        return SharedLayer{
            .type = type,
            .volume = calo_fibre_hp::makeLayer(mats.aluminium, mats.polystyrene, calo::kPlateXY,
                                               calo::kHplThickness, calo::kFiberDiameter,
                                               calo::kFiberCoreDiameter, fibresAlongY)};
    };

    // In LayerCode order, see kSharedLayerCount.
    const SharedLayers shared{
        barLayer("wide_pvt_h", mats.pvt, plateXY, wideW, calo::kWidePVTBarPitch,
                 calo::kWidePVTBarCount, BarAxis::AlongY),
        barLayer("wide_pvt_v", mats.pvt, wideW, plateXY, calo::kWidePVTBarPitch,
                 calo::kWidePVTBarCount, BarAxis::AlongX),
        barLayer("thin_ps_h", mats.polystyrene, plateXY, thinW, calo::kThinPSBarPitch,
                 calo::kThinPSBarCount, BarAxis::AlongY),
        barLayer("thin_ps_v", mats.polystyrene, thinW, plateXY, calo::kThinPSBarPitch,
                 calo::kThinPSBarCount, BarAxis::AlongX),
        hplLayer("hpl_y", true),
        hplLayer("hpl_x", false),
    };

    const auto plate = [&](std::string_view name, const GeoIntrusivePtr<const GeoMaterial>& mat,
                           units::LengthMm thickness) {
        return make_intrusive<GeoPhysVol>(make_intrusive<GeoLogVol>(
            std::format("/SHiP/calorimeter/{}", name),
            make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * plateXY, 0.5 * gm(thickness)), mat));
    };
    const SharedAbsorbers absorbers{.lead = plate("lead_plate", mats.lead, calo::kLeadThickness),
                                    .iron = plate("iron_plate", mats.iron, calo::kIronThickness)};

    const double x0 = -0.5 * (calo::kModuleNX - 1) * gm(calo::kModulePitchX);
    const double y0 = -0.5 * (calo::kModuleNY - 1) * gm(calo::kModulePitchY);

    for (int iy = 0; iy < calo::kModuleNY; ++iy) {
        for (int ix = 0; ix < calo::kModuleNX; ++ix) {
            placeModule(*containerPhys, shared, absorbers, ix, iy,
                        x0 + (ix * gm(calo::kModulePitchX)), y0 + (iy * gm(calo::kModulePitchY)));
        }
    }

    return containerPhys;
}

REGISTER_SUBSYSTEM(CalorimeterFactory)

}  // namespace SHiP::geometry
