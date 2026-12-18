//**************************************************************************
// Roof Designer modifier (3ds Max 2027) - plugin registration
//
// Source layout:
//   RoofCommon.h        ids, enums, save chunks
//   RoofGeometry.*      polygon directions and the polygon frame (pure geometry)
//   MeshUtils.*         safe MNMesh merging, cutting, mirroring
//   RoofLocalData.*     per-object selections and directions (+ save/load)
//   RoofUndo.h          undo records (memento) and a scoped undo step
//   Distribution.*      placement strategies for roof and ridge tiles
//   RoofDesignerMod.*   the modifier
//   RoofUI.*            rollout: dialog proc, pick modes, Direction panel
//   RoofDesigner.cpp    class descriptor, parameter block, DLL entry points
//**************************************************************************

#include "RoofDesignerMod.h"

HINSTANCE hInstance = nullptr;

const MCHAR* GetString(int id)
{
    static MCHAR buf[256];
    if (hInstance && LoadString(hInstance, id, buf, _countof(buf)))
        return buf;
    return _T("");
}

//--------------------------------------------------------------------------
// Class descriptor + param block
//--------------------------------------------------------------------------
class RoofDesignerClassDesc : public ClassDesc2
{
public:
    int IsPublic() override { return TRUE; }
    void* Create(BOOL) override { return new RoofDesignerMod(); }
    const MCHAR* ClassName() override { return GetString(IDS_CLASS_NAME); }
    const MCHAR* NonLocalizedClassName() override { return _T("Roof Designer"); }
    SClass_ID SuperClassID() override { return OSM_CLASS_ID; }
    Class_ID ClassID() override { return ROOFDESIGNER_CLASS_ID; }
    const MCHAR* Category() override { return _T("Admonte"); }
    const MCHAR* InternalName() override { return _T("RoofDesigner"); }
    HINSTANCE HInstance() override { return hInstance; }
};

static RoofDesignerClassDesc roofDesc;
ClassDesc2* GetRoofDesignerDesc() { return &roofDesc; }

static ParamBlockDesc2 roof_param_blk(
    roof_params, _T("params"), 0, &roofDesc, P_AUTO_CONSTRUCT | P_AUTO_UI, PBLOCK_REF,
    // rollout
    IDD_ROOF_PANEL, IDS_PARAMS, 0, 0, RoofUI::DlgProc(),
    // params
    pb_distribution, _T("distributionObject"), TYPE_INODE, 0, IDS_DISTRIBUTION,
    p_end,
    // Object placed along the selected edges (ridge / hip caps)
    pb_ridge, _T("ridgeObject"), TYPE_INODE, 0, IDS_RIDGE,
    p_end,
    // Rotation of the ridge object around its own pivot, applied before it is placed
    pb_ridge_rot_x, _T("ridgeRotateX"), TYPE_ANGLE, P_ANIMATABLE, IDS_RIDGE_ROT_X,
        p_default, 0.0f,
        p_range, -360.0f, 360.0f,
        p_ui, TYPE_SPINNER, EDITTYPE_FLOAT, IDC_RIDGE_ROTX_EDIT, IDC_RIDGE_ROTX_SPIN, 1.0f,
    p_end,
    pb_ridge_rot_y, _T("ridgeRotateY"), TYPE_ANGLE, P_ANIMATABLE, IDS_RIDGE_ROT_Y,
        p_default, 0.0f,
        p_range, -360.0f, 360.0f,
        p_ui, TYPE_SPINNER, EDITTYPE_FLOAT, IDC_RIDGE_ROTY_EDIT, IDC_RIDGE_ROTY_SPIN, 1.0f,
    p_end,
    pb_ridge_rot_z, _T("ridgeRotateZ"), TYPE_ANGLE, P_ANIMATABLE, IDS_RIDGE_ROT_Z,
        p_default, 0.0f,
        p_range, -360.0f, 360.0f,
        p_ui, TYPE_SPINNER, EDITTYPE_FLOAT, IDC_RIDGE_ROTZ_EDIT, IDC_RIDGE_ROTZ_SPIN, 1.0f,
    p_end,
    // Distance of the copies from the polygon, along its normal
    pb_offset, _T("offset"), TYPE_WORLD, P_ANIMATABLE, IDS_OFFSET,
        p_default, 0.0f,
        p_range, -1.0e6f, 1.0e6f,
        p_ui, TYPE_SPINNER, EDITTYPE_UNIVERSE, IDC_OFFSET_EDIT, IDC_OFFSET_SPIN, SPIN_AUTOSCALE,
    p_end,
    pb_keep_roof, _T("keepRoof"), TYPE_BOOL, 0, IDS_KEEP_ROOF,
        p_default, TRUE,
        p_ui, TYPE_SINGLECHECKBOX, IDC_KEEP_ROOF,
    p_end,
    p_end);

//--------------------------------------------------------------------------
// DLL entry points
//--------------------------------------------------------------------------
BOOL WINAPI DllMain(HINSTANCE hinstDLL, ULONG fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
    {
        MaxSDK::Util::UseLanguagePackLocale();
        hInstance = hinstDLL;
        DisableThreadLibraryCalls(hInstance);
    }
    return TRUE;
}

__declspec(dllexport) const MCHAR* LibDescription() { return GetString(IDS_LIBDESCRIPTION); }
__declspec(dllexport) int LibNumberClasses() { return 1; }
__declspec(dllexport) ClassDesc* LibClassDesc(int i) { return i == 0 ? GetRoofDesignerDesc() : nullptr; }
__declspec(dllexport) ULONG LibVersion() { return VERSION_3DSMAX; }
__declspec(dllexport) ULONG CanAutoDefer() { return 1; }
