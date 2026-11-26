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

#include <format>
#include <span>
#include <string>

namespace SHiP::geometry {

using units::gm;

// ── constructor ──────────────────────────────────────────────────────────────

CalorimeterFactory::CalorimeterFactory(Materials& materials) : m_materials(materials) {}

// ── build ────────────────────────────────────────────────────────────────────

GeoIntrusivePtr<GeoPhysVol> CalorimeterFactory::build() {
    const auto air = m_materials.requireMaterial("Air");

    // Fixed-size container — must match the SHiP subsystem envelope so that
    // the geometry consistency tests and the overlap check pass.
    const auto containerBox = make_intrusive<GeoBox>(
        gm(calo::kContainerHalfX), gm(calo::kContainerHalfY), gm(calo::kContainerHalfZ));
    const auto containerLog = make_intrusive<GeoLogVol>("/SHiP/calorimeter", containerBox, air);
    const auto containerPhys = make_intrusive<GeoPhysVol>(containerLog);

    // Every HPL layer of one orientation is identical, so its casing and
    // fibres are built once and placed in every slot of every module.
    const auto alMat = m_materials.requireMaterial("Aluminium");
    const auto psMat = m_materials.requireMaterial("Polystyrene");
    const HplCasings hpl{
        .alongY = calo_fibre_hp::makeLayer(alMat, psMat, calo::kPlateXY, calo::kHplThickness,
                                           calo::kFiberDiameter, calo::kFiberCoreDiameter, true),
        .alongX = calo_fibre_hp::makeLayer(alMat, psMat, calo::kPlateXY, calo::kHplThickness,
                                           calo::kFiberDiameter, calo::kFiberCoreDiameter, false)};

    const double x0 = -0.5 * (calo::kModuleNX - 1) * gm(calo::kModulePitchX);
    const double y0 = -0.5 * (calo::kModuleNY - 1) * gm(calo::kModulePitchY);

    for (int iy = 0; iy < calo::kModuleNY; ++iy) {
        for (int ix = 0; ix < calo::kModuleNX; ++ix) {
            buildStack(*containerPhys, hpl, ix, iy, x0 + (ix * gm(calo::kModulePitchX)),
                       y0 + (iy * gm(calo::kModulePitchY)));
        }
    }

    return containerPhys;
}

// ── buildStack ───────────────────────────────────────────────────────────────

void CalorimeterFactory::buildStack(GeoPhysVol& container, const HplCasings& hpl, int moduleX,
                                    int moduleY, double offsetX, double offsetY) const {
    using calo::LayerCode;

    const auto leadMat = m_materials.requireMaterial("Lead");
    const auto ironMat = m_materials.requireMaterial("Iron");
    const auto pvtMat = m_materials.requireMaterial("PVT");
    const auto psMat = m_materials.requireMaterial("Polystyrene");
    const auto airMat = m_materials.requireMaterial("Air");

    const double plateXY = gm(calo::kPlateXY);
    const double leadZ = gm(calo::kLeadThickness);
    const double scintZ = gm(calo::kScintThickness);
    const double hplZ = gm(calo::kHplThickness);
    const double ironZ = gm(calo::kIronThickness);
    const double airGapZ = gm(calo::kAirGap);

    const double wideW = gm(calo::kWidePVTBarPitch);
    const double thinW = gm(calo::kThinPSBarPitch);

    const std::string moduleTag = std::format("_MX{}Y{}", moduleX, moduleY);

    // Reusable LogVols — GeoModel shares them across GeoPhysVol instances
    const auto leadLog = make_intrusive<GeoLogVol>(
        "/SHiP/calorimeter/lead_plate" + moduleTag,
        make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * plateXY, 0.5 * leadZ), leadMat);
    const auto ironLog = make_intrusive<GeoLogVol>(
        "/SHiP/calorimeter/iron_plate" + moduleTag,
        make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * plateXY, 0.5 * ironZ), ironMat);
    const auto wideHLog = make_intrusive<GeoLogVol>(
        "/SHiP/calorimeter/wide_pvt_h" + moduleTag,
        make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * wideW, 0.5 * scintZ), pvtMat);
    const auto wideVLog = make_intrusive<GeoLogVol>(
        "/SHiP/calorimeter/wide_pvt_v" + moduleTag,
        make_intrusive<GeoBox>(0.5 * wideW, 0.5 * plateXY, 0.5 * scintZ), pvtMat);
    const auto thinHLog = make_intrusive<GeoLogVol>(
        "/SHiP/calorimeter/thin_ps_h" + moduleTag,
        make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * thinW, 0.5 * scintZ), psMat);
    const auto thinVLog = make_intrusive<GeoLogVol>(
        "/SHiP/calorimeter/thin_ps_v" + moduleTag,
        make_intrusive<GeoBox>(0.5 * thinW, 0.5 * plateXY, 0.5 * scintZ), psMat);

    // z cursor: the layer stack is centred at z=0 in the container volume.
    double zCursor = -0.5 * gm(calo::kTotalStackZ);

    int layerId = 0;  // monotonic identifier used for GeoIdentifierTag

    // Lambda: wrap a layer in a named air-box envelope inside the container
    auto makeEnv = [&](const std::string& name, double halfZ,
                       double zCenter) -> GeoIntrusivePtr<GeoPhysVol> {
        const auto envShape = make_intrusive<GeoBox>(0.5 * plateXY, 0.5 * plateXY, halfZ);
        const auto envLog = make_intrusive<GeoLogVol>(name + "_env", envShape, airMat);
        const auto envPhys = make_intrusive<GeoPhysVol>(envLog);
        container.add(make_intrusive<GeoNameTag>(name));
        container.add(make_intrusive<GeoIdentifierTag>(layerId++));
        container.add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(offsetX, offsetY, zCenter)));
        container.add(envPhys);
        return envPhys;
    };

    int iWideH = 0;
    int iWideV = 0;
    int iThinH = 0;
    int iThinV = 0;

    // Describes one calorimeter section (ECAL or HCAL)
    struct SectionDescriptor {
        std::string_view prefix;  // "ecal" or "hcal"
        std::span<const LayerCode> layerCodes;
        GeoIntrusivePtr<const GeoLogVol> absorberLog;
        double absorberHalfZ;
        bool absorberNeedsEnvelope;    // ECAL lead: true, HCAL iron: false
        bool incrementGlobalOnAirGap;  // ECAL: false, HCAL: true
    };

    const auto processSection = [&](const SectionDescriptor& sec) {
        int globalLayerIdx = 0;
        int scintLayerIdx = 0;
        int absorberIdx = 0;

        for (LayerCode code : sec.layerCodes) {
            const auto basePath =
                std::format("/SHiP/calorimeter/{}/gl{}", sec.prefix, globalLayerIdx);

            switch (code) {
                case LayerCode::Absorber: {
                    if (sec.absorberNeedsEnvelope) {
                        const auto volumeName = std::format("{}_lead{}", basePath, moduleTag);
                        const auto env =
                            makeEnv(volumeName, sec.absorberHalfZ, zCursor + sec.absorberHalfZ);
                        env->add(make_intrusive<GeoNameTag>(volumeName));
                        env->add(make_intrusive<GeoIdentifierTag>(0));
                        env->add(make_intrusive<GeoTransform>(GeoTrf::Translate3D(0, 0, 0)));
                        env->add(make_intrusive<GeoPhysVol>(sec.absorberLog));
                    } else {
                        const auto volumeName =
                            std::format("{}_iron_{}{}", basePath, absorberIdx, moduleTag);
                        container.add(make_intrusive<GeoNameTag>(volumeName));
                        container.add(make_intrusive<GeoIdentifierTag>(layerId++));
                        container.add(make_intrusive<GeoTransform>(
                            GeoTrf::Translate3D(offsetX, offsetY, zCursor + sec.absorberHalfZ)));
                        container.add(make_intrusive<GeoPhysVol>(sec.absorberLog));
                    }
                    zCursor += 2.0 * sec.absorberHalfZ;
                    ++absorberIdx;
                    ++globalLayerIdx;
                    break;
                }
                case LayerCode::WidePVT_H: {
                    const auto volumeName =
                        std::format("{}_sl{}_wide_pvt_h{}", basePath, scintLayerIdx, moduleTag);
                    const auto env = makeEnv(volumeName, 0.5 * scintZ, zCursor + (0.5 * scintZ));
                    calo_bar::placeLayer(*env, wideHLog, calo::kWidePVTBarPitch,
                                         calo::kWidePVTBarCount, 0.0 * units::mm, volumeName,
                                         iWideH, BarAxis::AlongY, moduleTag);
                    zCursor += scintZ;
                    ++iWideH;
                    ++globalLayerIdx;
                    ++scintLayerIdx;
                    break;
                }
                case LayerCode::WidePVT_V: {
                    const auto volumeName =
                        std::format("{}_sl{}_wide_pvt_v{}", basePath, scintLayerIdx, moduleTag);
                    const auto env = makeEnv(volumeName, 0.5 * scintZ, zCursor + (0.5 * scintZ));
                    calo_bar::placeLayer(*env, wideVLog, calo::kWidePVTBarPitch,
                                         calo::kWidePVTBarCount, 0.0 * units::mm, volumeName,
                                         iWideV, BarAxis::AlongX, moduleTag);
                    zCursor += scintZ;
                    ++iWideV;
                    ++globalLayerIdx;
                    ++scintLayerIdx;
                    break;
                }
                case LayerCode::ThinPS_H: {
                    const auto volumeName =
                        std::format("{}_sl{}_thin_ps_h{}", basePath, scintLayerIdx, moduleTag);
                    const auto env = makeEnv(volumeName, 0.5 * scintZ, zCursor + (0.5 * scintZ));
                    calo_bar::placeLayer(*env, thinHLog, calo::kThinPSBarPitch,
                                         calo::kThinPSBarCount, 0.0 * units::mm, volumeName, iThinH,
                                         BarAxis::AlongY, moduleTag);
                    zCursor += scintZ;
                    ++iThinH;
                    ++globalLayerIdx;
                    ++scintLayerIdx;
                    break;
                }
                case LayerCode::ThinPS_V: {
                    const auto volumeName =
                        std::format("{}_sl{}_thin_ps_v{}", basePath, scintLayerIdx, moduleTag);
                    const auto env = makeEnv(volumeName, 0.5 * scintZ, zCursor + (0.5 * scintZ));
                    calo_bar::placeLayer(*env, thinVLog, calo::kThinPSBarPitch,
                                         calo::kThinPSBarCount, 0.0 * units::mm, volumeName, iThinV,
                                         BarAxis::AlongX, moduleTag);
                    zCursor += scintZ;
                    ++iThinV;
                    ++globalLayerIdx;
                    ++scintLayerIdx;
                    break;
                }
                case LayerCode::FibreHPL_Y: {
                    const auto volumeName =
                        std::format("{}_sl{}_hpl_y{}", basePath, scintLayerIdx, moduleTag);
                    const auto env = makeEnv(volumeName, 0.5 * hplZ, zCursor + (0.5 * hplZ));
                    calo_fibre_hp::placeLayer(*env, hpl.alongY, volumeName, 0.0 * units::mm,
                                              moduleTag);
                    zCursor += hplZ;
                    ++globalLayerIdx;
                    ++scintLayerIdx;
                    break;
                }
                case LayerCode::FibreHPL_X: {
                    const auto volumeName =
                        std::format("{}_sl{}_hpl_x{}", basePath, scintLayerIdx, moduleTag);
                    const auto env = makeEnv(volumeName, 0.5 * hplZ, zCursor + (0.5 * hplZ));
                    calo_fibre_hp::placeLayer(*env, hpl.alongX, volumeName, 0.0 * units::mm,
                                              moduleTag);
                    zCursor += hplZ;
                    ++globalLayerIdx;
                    ++scintLayerIdx;
                    break;
                }
                case LayerCode::AirGap:
                    zCursor += airGapZ;
                    if (sec.incrementGlobalOnAirGap) {
                        ++globalLayerIdx;
                    }
                    break;
            }
        }
    };

    processSection({.prefix = "ecal",
                    .layerCodes = calo::kEcalLayers,
                    .absorberLog = leadLog,
                    .absorberHalfZ = 0.5 * leadZ,
                    .absorberNeedsEnvelope = true,
                    .incrementGlobalOnAirGap = false});

    zCursor += gm(calo::kGapEcalHcal);

    processSection({.prefix = "hcal",
                    .layerCodes = calo::kHcalLayers,
                    .absorberLog = ironLog,
                    .absorberHalfZ = 0.5 * ironZ,
                    .absorberNeedsEnvelope = false,
                    .incrementGlobalOnAirGap = true});
}

REGISTER_SUBSYSTEM(CalorimeterFactory)

}  // namespace SHiP::geometry
