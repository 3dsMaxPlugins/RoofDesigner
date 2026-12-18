#include "RoofDesignerMod.h"
#include "Distribution.h"
#include "MeshUtils.h"
#include "RoofGeometry.h"

#include <modstack.h>
#include <memory>
#include <set>

IObjParam* RoofDesignerMod::ip = nullptr;
RoofDesignerMod* RoofDesignerMod::editMod = nullptr;
SelectModBoxCMode* RoofDesignerMod::selectMode = nullptr;
bool RoofDesignerMod::reverseDirection = false;

namespace
{
    GenSubObjType SOT_Edge(2);
    GenSubObjType SOT_Poly(4);

    // Bounding box (world space) of the vertices used by the selection of 'level'
    bool SelectionBox(const RoofLocalData* d, int level, const Matrix3& tm, Box3& box)
    {
        const MNMesh* m = d ? d->cache : nullptr;
        if (!m) return false;
        box.Init();
        const BitArray& sel = d->Sel(level);
        if (level == SL_EDGE)
        {
            for (int i = 0; i < m->nume && i < sel.GetSize(); i++)
            {
                if (!sel[i] || m->e[i].GetFlag(MN_DEAD)) continue;
                box += m->v[m->e[i].v1].p * tm;
                box += m->v[m->e[i].v2].p * tm;
            }
        }
        else if (level == SL_POLY)
        {
            for (int i = 0; i < m->numf && i < sel.GetSize(); i++)
            {
                if (!sel[i] || m->f[i].GetFlag(MN_DEAD)) continue;
                for (int j = 0; j < m->f[i].deg; j++)
                    box += m->v[m->f[i].vtx[j]].p * tm;
            }
        }
        return !box.IsEmpty();
    }

    // The arrow drawn for a polygon vector: shaft + head
    void DrawArrow(GraphicsWindow* gw, const Point3& start, const Point3& end, const Point3& normal)
    {
        const float len = Length(end - start);
        const Point3 axis = (end - start) / len;

        // Side vector for the head, perpendicular to the arrow, in the polygon if possible
        Point3 side = CrossProd(normal, axis);
        if (Length(side) < 1e-4f) side = CrossProd(Point3(0, 0, 1), axis);
        if (Length(side) < 1e-4f) side = Point3(1, 0, 0);
        side = Normalize(side);

        const float headLen = len * 0.15f;
        const Point3 back = end - axis * headLen;
        Point3 shaft[2] = { start, end };
        Point3 head[3] = { back + side * (headLen * 0.5f), end, back - side * (headLen * 0.5f) };
        gw->polyline(2, shaft, nullptr, FALSE, nullptr);
        gw->polyline(3, head, nullptr, FALSE, nullptr);
    }
}

RoofDesignerMod::RoofDesignerMod()
{
    GetRoofDesignerDesc()->MakeAutoParamBlocks(this);
}

void RoofDesignerMod::GetClassName(MSTR& s, bool localized) const
{
    s = localized ? GetString(IDS_CLASS_NAME) : _T("Roof Designer");
}

MSTR RoofDesignerMod::SubAnimName(int, bool localized)
{
    return localized ? GetString(IDS_PARAMS) : _T("Parameters");
}

const MCHAR* RoofDesignerMod::GetObjectName(bool localized) const
{
    return localized ? GetString(IDS_CLASS_NAME) : _T("Roof Designer");
}

ISubObjType* RoofDesignerMod::GetSubObjType(int i)
{
    static bool named = false;
    if (!named)
    {
        named = true;
        SOT_Edge.SetName(GetString(IDS_EDGE));
        SOT_Poly.SetName(GetString(IDS_POLYGON));
    }
    switch (i)
    {
    case -1: return selLevel > 0 ? GetSubObjType(selLevel - 1) : nullptr;
    case 0:  return &SOT_Edge;
    case 1:  return &SOT_Poly;
    }
    return nullptr;
}

//--------------------------------------------------------------------------
// Evaluation
//--------------------------------------------------------------------------
void RoofDesignerMod::ModifyObject(TimeValue t, ModContext& mc, ObjectState* os, INode* node)
{
    if (!os->obj->IsSubClassOf(polyObjectClassID)) return;
    PolyObject* pobj = static_cast<PolyObject*>(os->obj);
    MNMesh& mesh = pobj->GetMesh();
    if (!mesh.GetFlag(MN_MESH_FILLED_IN)) mesh.FillInMesh();

    RoofLocalData* d = static_cast<RoofLocalData*>(mc.localData);
    if (!d) mc.localData = d = new RoofLocalData();
    d->ApplyTo(mesh);

    switch (selLevel)
    {
    case SL_EDGE: mesh.selLevel = MNM_SL_EDGE;   mesh.dispFlags = MNDISP_SELEDGES; break;
    case SL_POLY: mesh.selLevel = MNM_SL_FACE;   mesh.dispFlags = MNDISP_SELFACES; break;
    default:      mesh.selLevel = MNM_SL_OBJECT; mesh.dispFlags = 0;               break;
    }

    // Roof mesh for viewport hit testing while edited (before the copies are added, so face
    // indices match the stored selection/directions)
    if (editMod == this) d->SetCache(mesh);

    Interval valid = FOREVER;
    Distribute(t, *d, mesh, valid, node);

    pobj->UpdateValidity(SELECT_CHAN_NUM, FOREVER);
    pobj->UpdateValidity(SUBSEL_TYPE_CHAN_NUM, FOREVER);
    pobj->UpdateValidity(GEOM_CHAN_NUM, valid);
    pobj->UpdateValidity(TOPO_CHAN_NUM, valid);
    pobj->UpdateValidity(TEXMAP_CHAN_NUM, valid);
    pobj->UpdateValidity(VERT_COLOR_CHAN_NUM, valid);
}

// A picked object, unless it's missing or is the object this modifier is on
INode* RoofDesignerMod::PickedNode(ParamID param, TimeValue t)
{
    INode* node = pblock ? pblock->GetINode(param, t) : nullptr;
    return (node && !IsAppliedTo(node)) ? node : nullptr;
}

Interval RoofDesignerMod::LocalValidity(TimeValue t)
{
    Interval valid = FOREVER;
    if (pblock) pblock->GetValidity(t, valid);
    for (ParamID param : { pb_distribution, pb_ridge })
        if (INode* node = PickedNode(param, t))
            valid &= node->EvalWorldState(t).Validity(t);
    return valid;
}

DistributionSettings RoofDesignerMod::ReadSettings(TimeValue t, Interval& valid)
{
    DistributionSettings s;
    s.tileNode = PickedNode(pb_distribution, t);
    s.ridgeNode = PickedNode(pb_ridge, t);

    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    pblock->GetValue(pb_ridge_rot_x, t, rx, valid);
    pblock->GetValue(pb_ridge_rot_y, t, ry, valid);
    pblock->GetValue(pb_ridge_rot_z, t, rz, valid);
    s.ridgeRotation.IdentityMatrix();
    s.ridgeRotation.RotateX(rx);
    s.ridgeRotation.RotateY(ry);
    s.ridgeRotation.RotateZ(rz);

    pblock->GetValue(pb_offset, t, s.offset, valid);
    return s;
}

void RoofDesignerMod::Distribute(TimeValue t, RoofLocalData& d, MNMesh& mesh, Interval& valid, INode* node)
{
    const DistributionSettings settings = ReadSettings(t, valid);
    MNMesh copies;
    if (!RoofDistributor(settings).Build(t, mesh, d, node, valid, copies)) return;

    int keepRoof = TRUE;
    pblock->GetValue(pb_keep_roof, t, keepRoof, valid);

    // While selecting Edges/Polygons the roof stays visible, even if Keep Roof is off
    const bool showRoof = keepRoof || (editMod == this && selLevel != SL_OBJECT);
    if (showRoof) MeshUtils::Append(mesh, copies);
    else          mesh = copies;
    mesh.InvalidateTopoCache();
    mesh.InvalidateGeomCache();
}

void RoofDesignerMod::NotifyInputChanged(const Interval&, PartID partID, RefMessage, ModContext* mc)
{
    if (!mc->localData || partID == PART_SELECT) return;
    static_cast<RoofLocalData*>(mc->localData)->FreeCache();
}

//--------------------------------------------------------------------------
// Sub-object selection
//--------------------------------------------------------------------------
int RoofDesignerMod::HitTest(TimeValue t, INode* inode, int type, int crossing, int flags,
                             IPoint2* p, ViewExp* vpt, ModContext* mc)
{
    if (!vpt || !vpt->IsAlive() || selLevel == SL_OBJECT || !mc->localData) return 0;
    RoofLocalData* d = static_cast<RoofLocalData*>(mc->localData);
    if (!d->cache) return 0;

    GraphicsWindow* gw = vpt->getGW();
    HitRegion hr;
    const int radius = static_cast<ViewExp22*>(vpt)->GetPickingSelectionRadius();
    MakeHitRegion(hr, type, crossing, radius, p);
    gw->setHitRegion(&hr);
    gw->setTransform(inode->GetObjectTM(t));
    const int savedLimits = gw->getRndLimits();
    gw->setRndLimits((savedLimits | GW_PICK) & ~GW_ILLUM);
    gw->clearHitCode();

    const DWORD hitLevel = (selLevel == SL_EDGE) ? SUBHIT_MNEDGES : SUBHIT_MNFACES;
    SubObjHitList hitList;
    const int res = d->cache->SubObjectHitTest(gw, gw->getMaterial(), &hr, flags | hitLevel, hitList);
    for (const MeshSubHitRec& rec : hitList)
        vpt->LogHit(inode, mc, rec.dist, rec.index, nullptr);

    gw->setRndLimits(savedLimits);
    return res;
}

void RoofDesignerMod::SelectSubComponent(HitRecord* hitRec, BOOL selected, BOOL all, BOOL invert)
{
    if (selLevel == SL_OBJECT) return;
    std::set<RoofLocalData*> held;
    for (HitRecord* hr = hitRec; hr; hr = all ? hr->Next() : nullptr)
    {
        RoofLocalData* d = static_cast<RoofLocalData*>(hr->modContext->localData);
        if (!d) continue;
        if (theHold.Holding() && held.insert(d).second)
            theHold.Put(new SelectionRestore(*this, *d, selLevel));

        BitArray& sel = d->Sel(selLevel);
        const int idx = static_cast<int>(hr->hitInfo);
        if (idx >= sel.GetSize()) sel.SetSize(idx + 1, TRUE);
        sel.Set(idx, invert ? !sel[idx] : selected);
    }
    SelectionChanged();
}

template <typename F>
void RoofDesignerMod::EditSelection(F edit)
{
    if (selLevel == SL_OBJECT) return;
    ForEachLocalData([&](RoofLocalData& d) {
        if (theHold.Holding()) theHold.Put(new SelectionRestore(*this, d, selLevel));
        BitArray& sel = d.Sel(selLevel);
        const int size = d.LevelSize(selLevel);
        edit(sel, size);
    });
    SelectionChanged();
}

void RoofDesignerMod::ClearSelection(int)
{
    EditSelection([](BitArray& sel, int) { sel.ClearAll(); });
}

void RoofDesignerMod::SelectAll(int)
{
    EditSelection([](BitArray& sel, int size) {
        if (size >= 0) sel.SetSize(size, TRUE);
        sel.SetAll();
    });
}

void RoofDesignerMod::InvertSelection(int)
{
    EditSelection([](BitArray& sel, int size) {
        if (size >= 0) sel.SetSize(size, TRUE);
        sel = ~sel;
    });
}

void RoofDesignerMod::SelectionChanged()
{
    // Geometry too: the edge selection places the ridge tiles
    NotifyDependents(FOREVER, PART_GEOM | PART_TOPO | PART_TEXMAP | PART_SELECT, REFMSG_CHANGE);
    if (ip) ip->RedrawViews(ip->GetTime());
    UpdateDirectionUI();
}

void RoofDesignerMod::ActivateSubobjSel(int level, XFormModes& modes)
{
    selLevel = level;
    if (level != SL_OBJECT)
        modes = XFormModes(nullptr, nullptr, nullptr, nullptr, nullptr, selectMode);
    if (ip) ip->PipeSelLevelChanged();
    // Geometry too: the roof may be shown/hidden depending on the level (Keep Roof)
    NotifyDependents(FOREVER, PART_GEOM | PART_TOPO | PART_SELECT | PART_DISPLAY | PART_SUBSEL_TYPE, REFMSG_CHANGE);
    UpdateDirectionUI();
}

void RoofDesignerMod::GetSubObjectCenters(SubObjAxisCallback* cb, TimeValue t, INode* node, ModContext* mc)
{
    Box3 box;
    if (SelectionBox(static_cast<RoofLocalData*>(mc->localData), selLevel, node->GetObjectTM(t), box))
        cb->Center(box.Center(), 0);
}

void RoofDesignerMod::GetSubObjectTMs(SubObjAxisCallback* cb, TimeValue t, INode* node, ModContext* mc)
{
    Box3 box;
    if (SelectionBox(static_cast<RoofLocalData*>(mc->localData), selLevel, node->GetObjectTM(t), box))
    {
        Matrix3 ctm;
        ctm.SetTrans(box.Center());
        cb->TM(ctm, 0);
    }
}

//--------------------------------------------------------------------------
// Polygon direction commands
//--------------------------------------------------------------------------
template <typename F>
void RoofDesignerMod::EditSelectedPolygons(const MCHAR* undoName, bool record, F edit)
{
    if (selLevel != SL_POLY) return;
    UndoScope undo(undoName);
    ForEachLocalData([&](RoofLocalData& d) {
        if (!d.faceSel.AnyBitSet()) return;
        auto restore = std::make_unique<DirectionRestore>(*this, d);
        d.FitDirections(d.faceSel.GetSize());
        d.ForEachSelectedFace([&](int face, bool ok) {
            if (ok) edit(d, face);  // degenerate polygons can't have a direction
        });
        if (record && theHold.Holding() && !restore->Before().SameAs(d))
            theHold.Put(restore.release());
    });
    DirectionsChanged();
}

void RoofDesignerMod::SetSelectedDirection(int axis)
{
    const signed char dir = static_cast<signed char>(reverseDirection ? -axis : axis);
    EditSelectedPolygons(_T("Set Roof Direction"), true,
                      [dir](RoofLocalData& d, int face) { d.faceDir[face] = dir; });
}

void RoofDesignerMod::ClearSelectedDirection()
{
    EditSelectedPolygons(_T("Clear Roof Direction"), true,
                      [](RoofLocalData& d, int face) { d.faceDir[face] = 0; });
}

void RoofDesignerMod::SetReverse(bool reverse)
{
    reverseDirection = reverse;
    // Flip the selected polygons that already have a direction
    EditSelectedPolygons(_T("Reverse Roof Direction"), true, [reverse](RoofLocalData& d, int face) {
        signed char& dir = d.faceDir[face];
        if (dir != 0 && (dir < 0) != reverse) dir = static_cast<signed char>(-dir);
    });
}

void RoofDesignerMod::SetSelectedAngle(float degrees, bool record)
{
    EditSelectedPolygons(_T("Set Roof Vector Angle"), record,
                      [degrees](RoofLocalData& d, int face) { d.faceAngle[face] = degrees; });
}

void RoofDesignerMod::DirectionsChanged()
{
    SetSaveRequiredFlag(TRUE);
    // Directions drive the distributed copies, so the geometry changes too
    NotifyDependents(FOREVER, PART_GEOM | PART_TOPO | PART_TEXMAP | PART_DISPLAY, REFMSG_CHANGE);
    if (ip) ip->RedrawViews(ip->GetTime());
    UpdateDirectionUI();
}

DirectionSummary RoofDesignerMod::SummarizeDirections()
{
    DirectionSummary s;
    s.polyLevel = (selLevel == SL_POLY);
    if (s.polyLevel)
    {
        ForEachLocalData([&](RoofLocalData& d) {
            d.ForEachSelectedFace([&](int face, bool ok) {
                if (!ok) { s.unsupported++; return; }
                const int dir = d.Dir(face);
                const float angle = d.Angle(face);
                if (s.polygons == 0) { s.dir = dir; s.angle = angle; }
                else
                {
                    if (dir != s.dir) s.mixedDir = true;
                    if (fabsf(angle - s.angle) > 1e-4f) s.mixedAngle = true;
                }
                s.polygons++;
            });
        });
    }
    // If the selection shares one direction, the checkbox mirrors it
    if (s.polygons > 0 && !s.mixedDir && s.dir != 0) reverseDirection = s.dir < 0;
    s.reverse = reverseDirection;
    return s;
}

void RoofDesignerMod::UpdateDirectionUI()
{
    HWND hWnd = RolloutHWnd();
    if (!hWnd || editMod != this) return;
    RoofUI::ShowDirections(hWnd, SummarizeDirections());
}

void RoofDesignerMod::UpdateDistributionLabel(HWND hWnd)
{
    if (!hWnd || !pblock) return;
    RoofUI::ShowPickedNames(hWnd, pblock->GetINode(pb_distribution), pblock->GetINode(pb_ridge));
}

//--------------------------------------------------------------------------
// Viewport: polygon vector arrows
//--------------------------------------------------------------------------
int RoofDesignerMod::Display(TimeValue t, INode* inode, ViewExp* vpt, int, ModContext* mc)
{
    if (editMod != this || !vpt || !vpt->IsAlive() || !mc->localData) return 0;
    RoofLocalData* d = static_cast<RoofLocalData*>(mc->localData);
    MNMesh* m = d->cache;
    if (!m) return 0;

    GraphicsWindow* gw = vpt->getGW();
    gw->setTransform(inode->GetObjectTM(t));
    const DWORD savedLimits = gw->getRndLimits();
    gw->setRndLimits(savedLimits & ~GW_ILLUM & ~GW_Z_BUFFER);

    for (int i = 0; i < m->numf; i++)
    {
        PolyFrame q;
        Point3 start, end;
        if (!PolyFrame::Build(*m, i, d->Dir(i), d->Angle(i), q) || !q.CenterLine(start, end)) continue;
        const bool selected = i < d->faceSel.GetSize() && d->faceSel[i];
        gw->setColor(LINE_COLOR, selected ? Point3(1.0f, 0.9f, 0.0f) : Point3(0.0f, 0.75f, 1.0f));
        DrawArrow(gw, start, end, q.n);
    }

    gw->setRndLimits(savedLimits);
    return 0;
}

void RoofDesignerMod::GetWorldBoundBox(TimeValue t, INode* inode, ViewExp*, Box3& box, ModContext* mc)
{
    box.Init();
    if (editMod != this || !mc->localData) return;
    RoofLocalData* d = static_cast<RoofLocalData*>(mc->localData);
    MNMesh* m = d->cache;
    if (!m) return;
    // Arrows lie inside their polygons, so the box of those polygons covers them
    const Matrix3 tm = inode->GetObjectTM(t);
    for (int i = 0; i < m->numf; i++)
    {
        PolyFrame q;
        Point3 start, end;
        if (!PolyFrame::Build(*m, i, d->Dir(i), d->Angle(i), q) || !q.CenterLine(start, end)) continue;
        for (const Point3& corner : q.c) box += corner * tm;
    }
}

//--------------------------------------------------------------------------
// Edit session
//--------------------------------------------------------------------------
void RoofDesignerMod::BeginEditParams(IObjParam* iparam, ULONG flags, Animatable* prev)
{
    ip = iparam;
    editMod = this;
    GetRoofDesignerDesc()->BeginEditParams(ip, this, flags, prev);
    selectMode = new SelectModBoxCMode(this, ip);

    ip->SetSubObjectLevel(selLevel);

    const TimeValue t = ip->GetTime();
    NotifyDependents(Interval(t, t), PART_ALL, REFMSG_BEGIN_EDIT);
    NotifyDependents(Interval(t, t), PART_ALL, REFMSG_MOD_DISPLAY_ON);
    SetAFlag(A_MOD_BEING_EDITED);

    // Re-evaluate so the hit-test cache gets built
    NotifyDependents(FOREVER, PART_SELECT, REFMSG_CHANGE);
}

void RoofDesignerMod::EndEditParams(IObjParam* iparam, ULONG flags, Animatable* next)
{
    RoofUI::ClearPickModes(this, iparam);

    iparam->DeleteMode(selectMode);
    delete selectMode;
    selectMode = nullptr;

    ForEachLocalData([](RoofLocalData& d) { d.FreeCache(); });

    GetRoofDesignerDesc()->EndEditParams(iparam, this, flags, next);

    const TimeValue t = iparam->GetTime();
    ClearAFlag(A_MOD_BEING_EDITED);
    NotifyDependents(Interval(t, t), PART_ALL, REFMSG_END_EDIT);
    NotifyDependents(Interval(t, t), PART_ALL, REFMSG_MOD_DISPLAY_OFF);
    // Re-evaluate: the roof may now be hidden (Keep Roof off)
    NotifyDependents(FOREVER, PART_GEOM | PART_TOPO, REFMSG_CHANGE);

    ip = nullptr;
    editMod = nullptr;
}

bool RoofDesignerMod::IsAppliedTo(INode* node)
{
    Object* obj = node ? node->GetObjectRef() : nullptr;
    while (obj && obj->SuperClassID() == GEN_DERIVOB_CLASS_ID)
    {
        IDerivedObject* dobj = static_cast<IDerivedObject*>(obj);
        for (int i = 0; i < dobj->NumModifiers(); i++)
            if (dobj->GetModifier(i) == this) return true;
        obj = dobj->GetObjRef();
    }
    return false;
}

//--------------------------------------------------------------------------
// References, cloning, save/load
//--------------------------------------------------------------------------
RefResult RoofDesignerMod::NotifyRefChanged(const Interval&, RefTargetHandle hTarget,
                                            PartID&, RefMessage message, BOOL)
{
    if (hTarget == pblock && message == REFMSG_CHANGE)
        if (IParamMap2* map = pblock->GetMap()) UpdateDistributionLabel(map->GetHWnd());
    return REF_SUCCEED;
}

RefTargetHandle RoofDesignerMod::Clone(RemapDir& remap)
{
    RoofDesignerMod* mod = new RoofDesignerMod();
    mod->ReplaceReference(PBLOCK_REF, remap.CloneRef(pblock));
    mod->selLevel = selLevel;
    BaseClone(this, mod, remap);
    return mod;
}

IOResult RoofDesignerMod::Save(ISave* isave)
{
    IOResult res = Modifier::Save(isave);
    if (res != IO_OK) return res;
    ULONG nb;
    isave->BeginChunk(RoofChunk::SelLevel);
    isave->Write(&selLevel, sizeof(int), &nb);
    isave->EndChunk();
    return IO_OK;
}

IOResult RoofDesignerMod::Load(ILoad* iload)
{
    IOResult res = Modifier::Load(iload);
    if (res != IO_OK) return res;
    ULONG nb;
    while ((res = iload->OpenChunk()) == IO_OK)
    {
        if (iload->CurChunkID() == RoofChunk::SelLevel)
            res = iload->Read(&selLevel, sizeof(int), &nb);
        iload->CloseChunk();
        if (res != IO_OK) return res;
    }
    return IO_OK;
}

IOResult RoofDesignerMod::SaveLocalData(ISave* isave, LocalModData* ld)
{
    return static_cast<RoofLocalData*>(ld)->Save(isave);
}

IOResult RoofDesignerMod::LoadLocalData(ILoad* iload, LocalModData** pld)
{
    RoofLocalData* d = new RoofLocalData();
    *pld = d;
    return d->Load(iload);
}
