//**************************************************************************
// Roof Designer - rollout UI
//
// The modifier owns the state; this file only shows it (DirectionPanel, labels) and turns
// user input into calls on the modifier (dialog proc, pick modes).
//**************************************************************************
#pragma once

#include "RoofCommon.h"

// RAII handle for 3ds Max custom controls: Get... on construction, Release... on destruction
template <typename T, typename Traits>
class ControlHandle
{
    T* ptr;

public:
    ControlHandle(HWND dlg, int id) : ptr(Traits::Get(GetDlgItem(dlg, id))) {}
    explicit ControlHandle(T* p) : ptr(p) {}
    ~ControlHandle() { if (ptr) Traits::Release(ptr); }
    ControlHandle(const ControlHandle&) = delete;
    ControlHandle& operator=(const ControlHandle&) = delete;

    explicit operator bool() const { return ptr != nullptr; }
    T* operator->() const { return ptr; }
};

struct CustButtonTraits
{
    static ICustButton* Get(HWND h) { return GetICustButton(h); }
    static void Release(ICustButton* p) { ReleaseICustButton(p); }
};
struct SpinnerTraits
{
    static ISpinnerControl* Get(HWND h) { return GetISpinner(h); }
    static void Release(ISpinnerControl* p) { ReleaseISpinner(p); }
};
using CustButtonHandle = ControlHandle<ICustButton, CustButtonTraits>;
using SpinnerHandle = ControlHandle<ISpinnerControl, SpinnerTraits>;

// What the Polygon Direction group shows: a summary of the selected polygons
struct DirectionSummary
{
    bool polyLevel = false;   // at Polygon level
    int polygons = 0;         // selected polygons that can have a direction
    int unsupported = 0;      // selected polygons that can't (degenerate)
    int dir = 0;              // common direction code of the selected polygons
    bool mixedDir = false;
    float angle = 0.0f;       // common vector angle
    bool mixedAngle = false;
    bool reverse = false;     // "Reverse orientation" checkbox
};

namespace RoofUI
{
    ParamMap2UserDlgProc* DlgProc();

    // View updates
    void ShowDirections(HWND hWnd, const DirectionSummary& s);
    void ShowPickedNames(HWND hWnd, INode* tile, INode* ridge);

    // Ends a pick mode started from this modifier's rollout
    void ClearPickModes(RoofDesignerMod* mod, IObjParam* ip);
}
