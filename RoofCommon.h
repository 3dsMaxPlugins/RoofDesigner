//**************************************************************************
// Roof Designer - shared definitions (ids, enums, save chunks)
//**************************************************************************
#pragma once

#include <max.h>
#include <iparamb2.h>
#include <iparamm2.h>
#include <polyobj.h>
#include <mnmesh.h>

#include "resource.h"

#define ROOFDESIGNER_CLASS_ID Class_ID(0x6e2b47a1, 0x3c58d902)

extern HINSTANCE hInstance;
const MCHAR* GetString(int id);

// Sub-object levels
enum RoofSelLevel { SL_OBJECT = 0, SL_EDGE = 1, SL_POLY = 2 };

// Parameter block (ids are saved with scenes: append only, never reorder)
enum { roof_params };
enum RoofParam
{
    pb_distribution,
    pb_spacing_unused,  // spacing is automatic now
    pb_offset,
    pb_keep_roof,
    pb_ridge,
    pb_ridge_rot_x,
    pb_ridge_rot_y,
    pb_ridge_rot_z,
};
constexpr int PBLOCK_REF = 0;

// Save chunks (saved with scenes: never change the values)
namespace RoofChunk
{
    constexpr USHORT SelLevel  = 0x0100;
    constexpr USHORT EdgeSel   = 0x0200;
    constexpr USHORT FaceSel   = 0x0210;
    constexpr USHORT FaceDir   = 0x0220;
    constexpr USHORT FaceAngle = 0x0230;
}

class RoofDesignerMod;
ClassDesc2* GetRoofDesignerDesc();
