#include "RoofUI.h"
#include "RoofDesignerMod.h"
#include "RoofGeometry.h"

namespace
{
    //----------------------------------------------------------------------
    // Pick modes for "Pick object to distribute" and "Pick ridge tile"
    //----------------------------------------------------------------------
    class NodePickMode : public PickModeCallback, public PickNodeCallback
    {
    public:
        RoofDesignerMod* mod = nullptr;
        HWND hWnd = nullptr;
        const ParamID param;   // node parameter to set
        const int buttonId;    // pick button in the rollout
        const MCHAR* undoName;

        NodePickMode(ParamID p, int id, const MCHAR* undo) : param(p), buttonId(id), undoName(undo) {}

        void Start(RoofDesignerMod* m, HWND dlg, IObjParam* ip)
        {
            mod = m;
            hWnd = dlg;
            ip->SetPickMode(this);
        }
        void Detach()
        {
            hWnd = nullptr;
            mod = nullptr;
        }

        BOOL HitTest(IObjParam* ip, HWND hwnd, ViewExp*, IPoint2 m, int) override
        {
            return ip->PickNode(hwnd, m, this) != nullptr;
        }
        BOOL Pick(IObjParam*, ViewExp* vpt) override
        {
            INode* node = vpt->GetClosestHit();
            if (node && mod && mod->pblock)
            {
                UndoScope undo(undoName);
                mod->pblock->SetValue(param, 0, node);
            }
            return TRUE;  // end pick mode
        }
        // Not the object the modifier is on (dependency loop)
        BOOL Filter(INode* node) override { return node && mod && !mod->IsAppliedTo(node); }
        BOOL RightClick(IObjParam*, ViewExp*) override { return TRUE; }
        void EnterMode(IObjParam*) override { SetButtonCheck(true); }
        void ExitMode(IObjParam*) override { SetButtonCheck(false); }
        PickNodeCallback* GetFilter() override { return this; }

    private:
        void SetButtonCheck(bool on)
        {
            if (!hWnd) return;
            if (CustButtonHandle but{ hWnd, buttonId }) but->SetCheck(on);
        }
    };

    NodePickMode theTilePickMode(pb_distribution, IDC_PICK_DIST, _T("Pick Distribution Object"));
    NodePickMode theRidgePickMode(pb_ridge, IDC_PICK_RIDGE, _T("Pick Ridge Tile"));
    NodePickMode* const pickModes[] = { &theTilePickMode, &theRidgePickMode };

    //----------------------------------------------------------------------
    // Vector angle spinner drag: one undo step per drag
    //----------------------------------------------------------------------
    class SpinnerDrag
    {
        bool active = false;
        bool recorded = false;

    public:
        void Begin()
        {
            theHold.Begin();
            active = true;
            recorded = false;
        }
        // True the first time during a drag (and always outside one): record the undo state
        bool TakeRecord()
        {
            if (!active) return true;
            const bool first = !recorded;
            recorded = true;
            return first;
        }
        void End(bool accept, const MCHAR* undoName)
        {
            if (active && theHold.Holding())
            {
                if (accept) theHold.Accept(undoName);
                else
                {
                    theHold.Restore();
                    theHold.Cancel();
                }
            }
            active = false;
        }
    };

    SpinnerDrag theAngleDrag;

    //----------------------------------------------------------------------
    // Rollout dialog proc: translates control messages into modifier commands
    //----------------------------------------------------------------------
    class RoofDlgProc : public ParamMap2UserDlgProc
    {
    public:
        INT_PTR DlgProc(TimeValue, IParamMap2* map, HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) override
        {
            RoofDesignerMod* mod = static_cast<RoofDesignerMod*>(map->GetParamBlock()->GetOwner());
            const int id = LOWORD(wParam);
            switch (msg)
            {
            case WM_INITDIALOG:
                InitControls(hWnd);
                if (mod)
                {
                    mod->UpdateDistributionLabel(hWnd);
                    mod->UpdateDirectionUI();
                }
                return TRUE;

            case WM_DESTROY:
                for (NodePickMode* pm : pickModes)
                {
                    if (pm->hWnd != hWnd) continue;
                    if (RoofDesignerMod::ip) RoofDesignerMod::ip->ClearPickMode();
                    pm->Detach();
                }
                break;

            case CC_SPINNER_BUTTONDOWN:
                if (id != IDC_DIR_ANGLE_SPIN) break;
                theAngleDrag.Begin();
                return TRUE;

            case CC_SPINNER_CHANGE:
                if (id != IDC_DIR_ANGLE_SPIN || !mod) break;
                mod->SetSelectedAngle(reinterpret_cast<ISpinnerControl*>(lParam)->GetFVal(), theAngleDrag.TakeRecord());
                return TRUE;

            case CC_SPINNER_BUTTONUP:
                if (id != IDC_DIR_ANGLE_SPIN) break;
                theAngleDrag.End(HIWORD(wParam) != 0, _T("Set Roof Vector Angle"));
                if (mod) mod->DirectionsChanged();
                return TRUE;

            case WM_COMMAND:
                if (!mod) break;
                for (NodePickMode* pm : pickModes)
                    if (id == pm->buttonId && RoofDesignerMod::ip)
                    {
                        pm->Start(mod, hWnd, RoofDesignerMod::ip);
                        return TRUE;
                    }
                switch (id)
                {
                case IDC_DIR_X: mod->SetSelectedDirection(1); return TRUE;
                case IDC_DIR_Y: mod->SetSelectedDirection(2); return TRUE;
                case IDC_DIR_NONE: mod->ClearSelectedDirection(); return TRUE;
                case IDC_DIR_REVERSE:
                    if (HIWORD(wParam) == BN_CLICKED)
                        mod->SetReverse(IsDlgButtonChecked(hWnd, IDC_DIR_REVERSE) == BST_CHECKED);
                    return TRUE;
                }
                break;
            }
            return FALSE;
        }
        void DeleteThis() override {}

    private:
        static void InitControls(HWND hWnd)
        {
            for (int id : { IDC_PICK_DIST, IDC_PICK_RIDGE })
                if (CustButtonHandle but{ hWnd, id })
                {
                    but->SetType(CBT_CHECK);
                    but->SetHighlightColor(GREEN_WASH);
                }
            // Axis buttons show the current direction of the selected polygons
            for (int id : { IDC_DIR_X, IDC_DIR_Y })
                if (CustButtonHandle but{ hWnd, id })
                    but->SetType(CBT_CHECK);
            if (SpinnerHandle spin{ hWnd, IDC_DIR_ANGLE_SPIN })
            {
                spin->LinkToEdit(GetDlgItem(hWnd, IDC_DIR_ANGLE_EDIT), EDITTYPE_FLOAT);
                spin->SetLimits(-180.0f, 180.0f, FALSE);
                spin->SetScale(1.0f);
                spin->SetValue(0.0f, FALSE);
            }
        }
    };

    RoofDlgProc theRoofDlgProc;
}

namespace RoofUI
{
    ParamMap2UserDlgProc* DlgProc() { return &theRoofDlgProc; }

    void ShowDirections(HWND hWnd, const DirectionSummary& s)
    {
        const bool enable = s.polyLevel && s.polygons > 0;

        if (SpinnerHandle spin{ hWnd, IDC_DIR_ANGLE_SPIN })
        {
            spin->Enable(enable);
            spin->SetValue(s.polygons > 0 ? s.angle : 0.0f, FALSE);
            spin->SetIndeterminate(s.polygons > 0 && s.mixedAngle);
        }
        EnableWindow(GetDlgItem(hWnd, IDC_DIR_ANGLE_EDIT), enable);

        const int axisIds[] = { IDC_DIR_X, IDC_DIR_Y };
        for (int k = 0; k < 2; k++)
            if (CustButtonHandle but{ hWnd, axisIds[k] })
            {
                but->Enable(enable);
                but->SetCheck(enable && !s.mixedDir && (s.dir == k + 1 || s.dir == -(k + 1)));
            }
        if (CustButtonHandle none{ hWnd, IDC_DIR_NONE })
            none->Enable(enable);
        EnableWindow(GetDlgItem(hWnd, IDC_DIR_REVERSE), s.polyLevel);
        CheckDlgButton(hWnd, IDC_DIR_REVERSE, s.reverse ? BST_CHECKED : BST_UNCHECKED);

        MSTR info;
        if (!s.polyLevel)         info = _T("Go to Polygon level to set.");
        else if (s.polygons == 0) info = s.unsupported ? _T("Selected polygons are degenerate.") : _T("No polygons selected.");
        else if (s.mixedDir)      info.printf(_T("%d polygons: mixed"), s.polygons);
        else                      info.printf(_T("%d polygon%s: %s"), s.polygons, s.polygons == 1 ? _T("") : _T("s"),
                                              RoofGeometry::DirectionName(s.dir));
        SetWindowText(GetDlgItem(hWnd, IDC_DIR_INFO), info.data());
    }

    void ShowPickedNames(HWND hWnd, INode* tile, INode* ridge)
    {
        MSTR text = _T("Distribute: ");
        text += tile ? tile->GetName() : _T("<None>");
        SetWindowText(GetDlgItem(hWnd, IDC_DIST_LABEL), text.data());

        text = _T("Ridge: ");
        text += ridge ? ridge->GetName() : _T("<None>");
        SetWindowText(GetDlgItem(hWnd, IDC_RIDGE_LABEL), text.data());
    }

    void ClearPickModes(RoofDesignerMod* mod, IObjParam* ip)
    {
        for (NodePickMode* pm : pickModes)
            if (pm->mod == mod) ip->ClearPickMode();
    }
}
