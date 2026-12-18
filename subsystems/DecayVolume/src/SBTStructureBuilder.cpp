// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration
//
// SBT steel supporting structure in GeoModel, ported from the standalone
// SBTStructureBuilder. The geometry math (inclined-beam rotation frames,
// clash-avoidance segmentation and standoffs) is reproduced verbatim; only
// the wrapper is adapted: materials come from the caller, dimensions from
// SBTConstants.h, and the namespace/headers follow the repo conventions.
//
// H-beam cross-section decomposition
// Each H-beam is three GeoBox pieces placed as siblings in the mother volume
// (no nesting) to avoid copy-number issues in Geo2G4:
//
//       +-------------------------+  <- top flange   w  = flange width
//       |        flange           |                  tf = flange thickness
//       +----------+--------------+    web           tw = web thickness
//                  |  web              hw = h - 2*tf  (clear web height)
//       +----------+--------------+    h  = total beam height
//       |        flange           |    L  = beam length (varies per member)
//       +-------------------------+
//
// Flanges always face along X (web in the local Y-Z plane). For inclined
// Z-running beams the transform first aligns the beam axis with the required
// 3-D direction, then the cross-section orientation is preserved by the same
// rotation.

#include "SHiP/geometry/DecayVolume/SBTStructureBuilder.h"

#include "SHiP/geometry/DecayVolume/SBTConstants.h"

#include <GeoModelKernel/GeoBox.h>
#include <GeoModelKernel/GeoDefinitions.h>
#include <GeoModelKernel/GeoIntrusivePtr.h>
#include <GeoModelKernel/GeoLogVol.h>
#include <GeoModelKernel/GeoMaterial.h>
#include <GeoModelKernel/GeoNameTag.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoTransform.h>

#include <Eigen/Geometry>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace SHiP::geometry {

using units::gm;

namespace {

// Standoff (mm) by which a beam end stops short of the transverse row of
// beams it would otherwise cross, so the flat-placed sibling volumes do not
// overlap. Applied at both ends of the corner and longitudinal beams.
constexpr double s_beam_end_standoff_mm = 12.0;

// placeBox — add a single GeoBox as a physical-volume child of `parent`.
void placeBox(GeoVPhysVol& parent, const GeoIntrusivePtr<const GeoMaterial>& mat,
              const std::string& name, double hx, double hy, double hz,
              const GeoTrf::Transform3D& trf) {
    const auto shape = make_intrusive<GeoBox>(hx, hy, hz);
    const auto lv = make_intrusive<GeoLogVol>(name, shape, mat);
    const auto pv = make_intrusive<GeoPhysVol>(lv);
    parent.add(make_intrusive<GeoNameTag>(name));
    parent.add(make_intrusive<GeoTransform>(trf));
    parent.add(pv);
}

// placeHBeamAlongY — H-beam whose long axis runs along global Y (vertical
// columns). Flanges face ±X (web in XZ plane); beam height runs along Z.
void placeHBeamAlongY(GeoVPhysVol& parent, const GeoIntrusivePtr<const GeoMaterial>& mat,
                      const std::string& name, double xc, double yc, double zc, double halfLen,
                      const sbt::SBTParams& params) {
    const double hBeamW = gm(params.hbeamFlangeWidth);
    const double hBeamTf = gm(params.hbeamFlangeThickness);
    const double hBeamHw = gm(sbt::webHeight(params));

    const double hx_flange = 0.5 * hBeamW;                     // flange width  -> X
    const double hz_flange = 0.5 * hBeamTf;                    // flange thick  -> Z
    const double hx_web = 0.5 * gm(params.hbeamWebThickness);  // web thickness -> X
    const double hz_web = 0.5 * hBeamHw;                       // web height    -> Z
    const double zOffset = gm(sbt::hbeamFlangeOffset(params));

    placeBox(parent, mat, name + "_FF", hx_flange, halfLen, hz_flange,
             GeoTrf::Translate3D(xc, yc, zc + zOffset));
    placeBox(parent, mat, name + "_Web", hx_web, halfLen, hz_web, GeoTrf::Translate3D(xc, yc, zc));
    placeBox(parent, mat, name + "_BkF", hx_flange, halfLen, hz_flange,
             GeoTrf::Translate3D(xc, yc, zc - zOffset));
}

// placeHBeamAlongX — H-beam whose long axis runs along global X (top/bottom
// cross-beams). Flanges face ±Y (height along Y), web stands vertically.
void placeHBeamAlongX(GeoVPhysVol& parent, const GeoIntrusivePtr<const GeoMaterial>& mat,
                      const std::string& name, double xc, double yc, double zc, double halfLen,
                      const sbt::SBTParams& params) {
    const double hBeamW = gm(params.hbeamFlangeWidth);
    const double hBeamTf = gm(params.hbeamFlangeThickness);
    const double hBeamHw = gm(sbt::webHeight(params));

    const double hy_flange = 0.5 * hBeamTf;                    // flange thickness -> Y
    const double hz_flange = 0.5 * hBeamW;                     // flange width     -> Z
    const double hy_web = 0.5 * hBeamHw;                       // web height       -> Y
    const double hz_web = 0.5 * gm(params.hbeamWebThickness);  // web thickness -> Z
    const double yOffset = gm(sbt::hbeamFlangeOffset(params));

    placeBox(parent, mat, name + "_TF", halfLen, hy_flange, hz_flange,
             GeoTrf::Translate3D(xc, yc + yOffset, zc));
    placeBox(parent, mat, name + "_Web", halfLen, hy_web, hz_web, GeoTrf::Translate3D(xc, yc, zc));
    placeBox(parent, mat, name + "_BF", halfLen, hy_flange, hz_flange,
             GeoTrf::Translate3D(xc, yc - yOffset, zc));
}

// placeHBeamInclined — H-beam between two arbitrary 3-D endpoints, flanges
// facing ±X. Builds the orthonormal frame R = [b | n | d] (columns) with
// local Z -> beam axis d, local Y -> n (height direction perpendicular to d
// and X), local X -> b, then places three boxes (flanges + web) rotated by R.
// Ported verbatim from the standalone builder; splitting it is out of scope here.
// NOLINTNEXTLINE(readability-function-size)
void placeHBeamInclined(GeoVPhysVol& parent, const GeoIntrusivePtr<const GeoMaterial>& mat,
                        const std::string& name, double x0, double y0, double z0, double x1,
                        double y1, double z1, const sbt::SBTParams& params) {
    const double hBeamW = gm(params.hbeamFlangeWidth);
    const double hBeamTf = gm(params.hbeamFlangeThickness);
    const double hBeamTw = gm(params.hbeamWebThickness);
    const double hBeamHw = gm(sbt::webHeight(params));

    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const double dz = z1 - z0;
    const double L = std::sqrt((dx * dx) + (dy * dy) + (dz * dz));
    const double halfLen = 0.5 * L;

    if (L < 1e-6) {
        return;  // degenerate — skip
    }

    const double ux = dx / L;
    const double uy = dy / L;
    const double uz = dz / L;

    // "Height" direction of the H cross-section: flanges face ±X.
    double nx = 0.0;
    double ny = 0.0;
    double nz = 0.0;
    {
        nx = 0.0;
        ny = -uz;
        nz = uy;
        double nmag = std::sqrt((nx * nx) + (ny * ny) + (nz * nz));
        if (nmag < 1e-9) {
            // d is parallel to X -> use Y x d instead
            nx = uz;
            ny = 0.0;
            nz = -ux;
            nmag = std::sqrt((nx * nx) + (ny * ny) + (nz * nz));
        }
        nx /= nmag;
        ny /= nmag;
        nz /= nmag;
    }

    // Third axis: b = n x d  (completes right-handed frame with columns (b, n, d))
    const double bx = (ny * uz) - (nz * uy);
    const double by = (nz * ux) - (nx * uz);
    const double bz = (nx * uy) - (ny * ux);

    const double xcm = 0.5 * (x0 + x1);
    const double ycm = 0.5 * (y0 + y1);
    const double zcm = 0.5 * (z0 + z1);

    const double hx_flange = 0.5 * hBeamW;
    const double hy_flange = 0.5 * hBeamTf;
    const double hx_web = 0.5 * hBeamTw;
    const double hy_web = 0.5 * hBeamHw;
    const double yOffset = gm(sbt::hbeamFlangeOffset(params));

    GeoTrf::RotationMatrix3D rotMat;
    rotMat.col(0) = Eigen::Vector3d(bx, by, bz);  // local X -> b
    rotMat.col(1) = Eigen::Vector3d(nx, ny, nz);  // local Y -> n
    rotMat.col(2) = Eigen::Vector3d(ux, uy, uz);  // local Z -> d (beam axis)

    const auto placePiece = [&](const std::string& pname, double hxp, double hyp, double localDY) {
        const double px = xcm + (nx * localDY);
        const double py = ycm + (ny * localDY);
        const double pz = zcm + (nz * localDY);
        const GeoTrf::Transform3D trf =
            GeoTrf::Translate3D(px, py, pz) * GeoTrf::Transform3D(rotMat);
        const auto shape = make_intrusive<GeoBox>(hxp, hyp, halfLen);
        const auto lv = make_intrusive<GeoLogVol>(pname, shape, mat);
        const auto pv = make_intrusive<GeoPhysVol>(lv);
        parent.add(make_intrusive<GeoNameTag>(pname));
        parent.add(make_intrusive<GeoTransform>(trf));
        parent.add(pv);
    };

    placePiece(name + "_TF", hx_flange, hy_flange, +yOffset);
    placePiece(name + "_Web", hx_web, hy_web, 0.0);
    placePiece(name + "_BF", hx_flange, hy_flange, -yOffset);
}

}  // namespace

// Ported verbatim from the standalone builder; splitting it is out of scope here.
// NOLINTNEXTLINE(readability-function-size)
void SBTStructureBuilder::build(GeoVPhysVol& mother,
                                const GeoIntrusivePtr<const GeoMaterial>& steel,
                                const std::string& tag, const sbt::SBTParams& params) {
    if (!sbt::isWellFormed(params)) {
        throw std::invalid_argument("SBTStructureBuilder: malformed SBTParams");
    }

    // Bind constants to the names the ported body uses (magnitudes in mm).
    const int nSubFrustrum = params.nSubFrustum;
    const double subLength = gm(sbt::subLength(params));
    const double yFloor = gm(params.yFloor);
    const double hBeamH = gm(params.hbeamHeight);
    const double hBeamW = gm(params.hbeamFlangeWidth);
    const double hBeamTf = gm(params.hbeamFlangeThickness);
    const double zEntrance_mm = gm(params.zEntrance);

    // Frustum profile from SBTConstants.h — the same accessors SBTEnvelope
    // uses to size the helium, so the two can never disagree.
    auto const xHalfAtZ = [&params](double z_mm) {
        return gm(sbt::xHalfAt(z_mm * units::mm, params));
    };
    auto const yHalfAtZ = [&params](double z_mm) {
        return gm(sbt::yHalfAt(z_mm * units::mm, params));
    };

    //  (A)  VERTICAL COLUMNS — 11 rows x 2 sides, frustum top -> floor.
    for (int row = 0; row <= nSubFrustrum; ++row) {
        const double z_mm = zEntrance_mm + (row * subLength);
        const double z_G = z_mm;

        const double xEdge_mm = xHalfAtZ(z_mm);
        const double yTop_mm = yHalfAtZ(z_mm);

        const double yCol_ctr_mm = 0.5 * (yTop_mm + yFloor);
        const double yCol_half_mm = 0.5 * (yTop_mm - yFloor);

        const double yCol_ctr = yCol_ctr_mm;
        const double yCol_half = yCol_half_mm;

        const std::string rowTag = tag + "_Col_R" + std::to_string(row);

        placeHBeamAlongY(mother, steel, rowTag + "_PX", +xEdge_mm, yCol_ctr, z_G, yCol_half,
                         params);
        placeHBeamAlongY(mother, steel, rowTag + "_MX", -xEdge_mm, yCol_ctr, z_G, yCol_half,
                         params);
    }

    //  (B)  CORNER BEAMS — 4 corners, each split into nSubFrustrum segments
    //  that terminate a clear standoff short of the column they would cross.
    const std::array<std::pair<double, double>, 4> corners = {{
        {+1.0, +1.0},
        {-1.0, +1.0},
        {+1.0, -1.0},
        {-1.0, -1.0},
    }};

    for (int ci = 0; ci < 4; ++ci) {
        const double sx = corners.at(ci).first;
        const double sy = corners.at(ci).second;

        const double cbShift = sy * 0.5 * hBeamTf;  // outward Tf/2 shift
        const double cbEndGap = (0.5 * hBeamH) + s_beam_end_standoff_mm;

        for (int s = 0; s < nSubFrustrum; ++s) {
            const double zA_mm = zEntrance_mm + (s * subLength) + cbEndGap;
            const double zB_mm = zEntrance_mm + ((s + 1) * subLength) - cbEndGap;

            const double xA = xHalfAtZ(zA_mm);
            const double xB = xHalfAtZ(zB_mm);
            const double yA = yHalfAtZ(zA_mm);
            const double yB = yHalfAtZ(zB_mm);

            const std::string bname =
                tag + "_CornerBeam_" + std::to_string(ci) + "_S" + std::to_string(s);

            placeHBeamInclined(mother, steel, bname, sx * xA, ((sy * yA) + cbShift), zA_mm, sx * xB,
                               ((sy * yB) + cbShift), zB_mm, params);
        }
    }

    //  (C)  TOP/BOTTOM LONGITUDINAL BEAMS — 1 beam/face for the narrow first
    //  half of the frustum, 2 beams/face for the wider second half. Web
    //  omitted (negligible, avoids sibling overlap). The split point tracks
    //  the configured sub-frustum count instead of assuming 10.
    const int mid = nSubFrustrum / 2;
    for (int s = 0; s < nSubFrustrum; ++s) {
        const double zLo_mm = zEntrance_mm + (s * subLength);
        const double zHi_mm = zEntrance_mm + ((s + 1) * subLength);

        const double xLo = xHalfAtZ(zLo_mm);
        const double xHi = xHalfAtZ(zHi_mm);

        // Straddle beam: the outer flange sits above the scintillator, the web
        // is omitted (it would pass through the cells) and the INNER FLANGE
        // HANGS BELOW THE SCINTILLATOR, into the decay region. That inner
        // flange is the innermost material in ±Y and therefore what bounds the
        // helium — see sbt::longBeamInnerY() and SBTEnvelope.
        const double yTop_Lo = +gm(sbt::longBeamCentreY(yHalfAtZ(zLo_mm) * units::mm, params));
        const double yTop_Hi = +gm(sbt::longBeamCentreY(yHalfAtZ(zHi_mm) * units::mm, params));
        const double yBot_Lo = -gm(sbt::longBeamCentreY(yHalfAtZ(zLo_mm) * units::mm, params));
        const double yBot_Hi = -gm(sbt::longBeamCentreY(yHalfAtZ(zHi_mm) * units::mm, params));

        const std::string sTag = tag + "_SF" + std::to_string(s);

        for (int face = 0; face < 2; ++face) {
            const double yLo_mm = (face == 0) ? yTop_Lo : yBot_Lo;
            const double yHi_mm = (face == 0) ? yTop_Hi : yBot_Hi;
            const std::string fTag = sTag + (face == 0 ? "_Top" : "_Bot");

            const auto placeLongBeam = [&](const std::string& bname, double x0, double y0,
                                           double z0, double x1, double y1, double z1) {
                const double dx = x1 - x0;
                const double dy = y1 - y0;
                const double dz_b = z1 - z0;
                const double L = std::sqrt((dx * dx) + (dy * dy) + (dz_b * dz_b));
                if (L < 1e-6) {
                    return;
                }
                const double halfLen = 0.5 * L;
                const double ux = dx / L;
                const double uy = dy / L;
                const double uz = dz_b / L;

                double nx = 0.;
                double ny = -uz;
                double nz = uy;
                double nmag = std::sqrt((nx * nx) + (ny * ny) + (nz * nz));
                if (nmag < 1e-9) {
                    nx = uz;
                    ny = 0.;
                    nz = -ux;
                    nmag = std::sqrt((nx * nx) + (nz * nz));
                }
                nx /= nmag;
                ny /= nmag;
                nz /= nmag;

                GeoTrf::RotationMatrix3D rotMat;
                rotMat.col(0) = Eigen::Vector3d((ny * uz) - (nz * uy), (nz * ux) - (nx * uz),
                                                (nx * uy) - (ny * ux));
                rotMat.col(1) = Eigen::Vector3d(nx, ny, nz);
                rotMat.col(2) = Eigen::Vector3d(ux, uy, uz);

                const double xcm = 0.5 * (x0 + x1);
                const double ycm = 0.5 * (y0 + y1);
                const double zcm = 0.5 * (z0 + z1);

                const double hxF = 0.5 * hBeamW;
                const double hyF = 0.5 * hBeamTf;
                const double yOff = gm(sbt::hbeamFlangeOffset(params));

                const auto makeTrf = [&](double localDY) {
                    const double px = xcm + (nx * localDY);
                    const double py = ycm + (ny * localDY);
                    const double pz = zcm + (nz * localDY);
                    return GeoTrf::Translate3D(px, py, pz) * GeoTrf::Transform3D(rotMat);
                };

                // TF (outside sensor Y range, no clash)
                {
                    const auto sh = make_intrusive<GeoBox>(hxF, hyF, halfLen);
                    const auto lv = make_intrusive<GeoLogVol>(bname + "_TF", sh, steel);
                    const auto pv = make_intrusive<GeoPhysVol>(lv);
                    mother.add(make_intrusive<GeoNameTag>(bname + "_TF"));
                    mother.add(make_intrusive<GeoTransform>(makeTrf(+yOff)));
                    mother.add(pv);
                }
                // BF (outside sensor after centroid shift, no clash)
                {
                    const auto sh = make_intrusive<GeoBox>(hxF, hyF, halfLen);
                    const auto lv = make_intrusive<GeoLogVol>(bname + "_BF", sh, steel);
                    const auto pv = make_intrusive<GeoPhysVol>(lv);
                    mother.add(make_intrusive<GeoNameTag>(bname + "_BF"));
                    mother.add(make_intrusive<GeoTransform>(makeTrf(-yOff)));
                    mother.add(pv);
                }
            };

            const double lbEndGap = (0.5 * hBeamW) + s_beam_end_standoff_mm;
            const double zb0_mm = zLo_mm + lbEndGap;
            const double zb1_mm = zHi_mm - lbEndGap;
            const double fr0 = (zb0_mm - zLo_mm) / (zHi_mm - zLo_mm);
            const double fr1 = (zb1_mm - zLo_mm) / (zHi_mm - zLo_mm);
            const double yb0 = yLo_mm + ((yHi_mm - yLo_mm) * fr0);
            const double yb1 = yLo_mm + ((yHi_mm - yLo_mm) * fr1);
            const double xL0 = xLo + ((xHi - xLo) * fr0);
            const double xL1 = xLo + ((xHi - xLo) * fr1);

            if (s < mid) {
                placeLongBeam(fTag + "_C0", 0.0, yb0, zb0_mm, 0.0, yb1, zb1_mm);
            } else {
                placeLongBeam(fTag + "_C0", +(1.0 / 3.0) * xL0, yb0, zb0_mm, +(1.0 / 3.0) * xL1,
                              yb1, zb1_mm);
                placeLongBeam(fTag + "_C1", -(1.0 / 3.0) * xL0, yb0, zb0_mm, -(1.0 / 3.0) * xL1,
                              yb1, zb1_mm);
            }
        }
    }

    //  (D)  TOP/BOTTOM CROSS-BEAMS — 11 rows x 2 faces, along X.
    for (int row = 0; row <= nSubFrustrum; ++row) {
        const double z_mm = zEntrance_mm + (row * subLength);
        const double z_G = z_mm;

        const double xEdge_mm = xHalfAtZ(z_mm);
        const double yTop_mm = +yHalfAtZ(z_mm);
        const double yBot_mm = -yHalfAtZ(z_mm);

        const std::string rowTag = tag + "_XBeam_R" + std::to_string(row);

        const double yGrowthPerZ = sbt::yGrowth(params);
        const double xbShift = ((0.5 * hBeamH) + (0.5 * hBeamW * yGrowthPerZ) + 5.0);
        const double xbHalfLen = (xEdge_mm - (0.5 * hBeamW));

        placeHBeamAlongX(mother, steel, rowTag + "_Top", 0.0, yTop_mm + xbShift, z_G, xbHalfLen,
                         params);
        placeHBeamAlongX(mother, steel, rowTag + "_Bot", 0.0, yBot_mm - xbShift, z_G, xbHalfLen,
                         params);
    }
}

}  // namespace SHiP::geometry
