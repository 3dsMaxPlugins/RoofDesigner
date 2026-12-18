//**************************************************************************
// Roof Designer modifier
//
// A poly-based modifier with its own Edge and Polygon sub-object levels (like Poly Select).
// The selections and per-polygon directions are stored per object (RoofLocalData), saved with
// the scene, undoable, and passed up the stack. The picked objects are distributed over the
// roof (see Distribution.h).
//**************************************************************************
#pragma once

#include "RoofLocalData.h"
#include "RoofUndo.h"
#include "RoofUI.h"

#include <INodeTab.h>

struct DistributionSettings;

class RoofDesignerMod : public Modifier, public IRoofEditListener
{
public:
    IParamBlock2* pblock = nullptr;
    int selLevel = SL_OBJECT;

    // Edit session state (one modifier is edited at a time)
    static IObjParam* ip;
    static RoofDesignerMod* editMod;
    static SelectModBoxCMode* selectMode;
    static bool reverseDirection;  // state of the "Reverse orientation" checkbox

    RoofDesignerMod();

    // Animatable
    void GetClassName(MSTR& s, bool localized) const override;
    Class_ID ClassID() override { return ROOFDESIGNER_CLASS_ID; }
    SClass_ID SuperClassID() override { return OSM_CLASS_ID; }
    void DeleteThis() override { delete this; }
    int NumSubs() override { return 1; }
    Animatable* SubAnim(int) override { return pblock; }
    MSTR SubAnimName(int, bool localized) override;
    int NumParamBlocks() override { return 1; }
    IParamBlock2* GetParamBlock(int) override { return pblock; }
    IParamBlock2* GetParamBlockByID(BlockID id) override { return (pblock && pblock->ID() == id) ? pblock : nullptr; }
    void BeginEditParams(IObjParam* ip, ULONG flags, Animatable* prev) override;
    void EndEditParams(IObjParam* ip, ULONG flags, Animatable* next) override;

    // ReferenceMaker
    int NumRefs() override { return 1; }
    RefTargetHandle GetReference(int) override { return pblock; }
protected:
    void SetReference(int, RefTargetHandle rtarg) override { pblock = static_cast<IParamBlock2*>(rtarg); }
public:
    RefResult NotifyRefChanged(const Interval& changeInt, RefTargetHandle hTarget,
                               PartID& partID, RefMessage message, BOOL propagate) override;
    RefTargetHandle Clone(RemapDir& remap) override;
    IOResult Save(ISave* isave) override;
    IOResult Load(ILoad* iload) override;

    // BaseObject
    const MCHAR* GetObjectName(bool localized) const override;
    CreateMouseCallBack* GetCreateMouseCallBack() override { return nullptr; }
    int HitTest(TimeValue t, INode* inode, int type, int crossing, int flags,
                IPoint2* p, ViewExp* vpt, ModContext* mc) override;
    int Display(TimeValue t, INode* inode, ViewExp* vpt, int flags, ModContext* mc) override;
    void GetWorldBoundBox(TimeValue t, INode* inode, ViewExp* vpt, Box3& box, ModContext* mc) override;
    void SelectSubComponent(HitRecord* hitRec, BOOL selected, BOOL all, BOOL invert = FALSE) override;
    void ClearSelection(int level) override;
    void SelectAll(int level) override;
    void InvertSelection(int level) override;
    void ActivateSubobjSel(int level, XFormModes& modes) override;
    void GetSubObjectCenters(SubObjAxisCallback* cb, TimeValue t, INode* node, ModContext* mc) override;
    void GetSubObjectTMs(SubObjAxisCallback* cb, TimeValue t, INode* node, ModContext* mc) override;
    int NumSubObjTypes() override { return 2; }
    ISubObjType* GetSubObjType(int i) override;

    // Modifier
    ChannelMask ChannelsUsed() override { return ChannelsChanged(); }
    ChannelMask ChannelsChanged() override
    {
        return GEOM_CHANNEL | TOPO_CHANNEL | SELECT_CHANNEL | SUBSEL_TYPE_CHANNEL | TEXMAP_CHANNEL | VERTCOLOR_CHANNEL;
    }
    Class_ID InputType() override { return polyObjectClassID; }
    Interval LocalValidity(TimeValue t) override;
    BOOL DependOnTopology(ModContext&) override { return TRUE; }
    void ModifyObject(TimeValue t, ModContext& mc, ObjectState* os, INode* node) override;
    void NotifyInputChanged(const Interval& changeInt, PartID partID, RefMessage message, ModContext* mc) override;
    IOResult SaveLocalData(ISave* isave, LocalModData* ld) override;
    IOResult LoadLocalData(ILoad* iload, LocalModData** pld) override;

    // IRoofEditListener
    void SelectionChanged() override;
    void DirectionsChanged() override;

    // Commands from the rollout (each is one undo step)
    void SetSelectedDirection(int axis);  // axis 1/2 = X/Y
    void ClearSelectedDirection();        // no direction: the polygons get no tiles
    void SetReverse(bool reverse);
    // 'record' false: a spinner drag already recorded the state before the drag
    void SetSelectedAngle(float degrees, bool record = true);

    // Rollout
    HWND RolloutHWnd() const { return (pblock && pblock->GetMap()) ? pblock->GetMap()->GetHWnd() : nullptr; }
    void UpdateDistributionLabel(HWND hWnd);
    void UpdateDirectionUI();

    // The object a picked node can't be (dependency loop)
    bool IsAppliedTo(INode* node);

private:
    INode* PickedNode(ParamID param, TimeValue t);
    DistributionSettings ReadSettings(TimeValue t, Interval& valid);
    void Distribute(TimeValue t, RoofLocalData& d, MNMesh& mesh, Interval& valid, INode* node);
    DirectionSummary SummarizeDirections();

    // Runs edit(data, face) on every selected polygon as one undo step
    template <typename F> void EditSelectedPolygons(const MCHAR* undoName, bool record, F edit);
    // Runs edit(data) on the selection of the current level of every object, undoable
    template <typename F> void EditSelection(F edit);

    template <typename F>
    void ForEachLocalData(F f)
    {
        if (!ip) return;
        ModContextList list;
        INodeTabAutoDispose nodes;
        ip->GetModContexts(list, nodes);
        for (int i = 0; i < list.Count(); i++)
            if (list[i]->localData)
                f(*static_cast<RoofLocalData*>(list[i]->localData));
    }
};
