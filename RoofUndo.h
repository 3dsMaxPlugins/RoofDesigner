//**************************************************************************
// Roof Designer - undo
//
// Memento pattern: a memento captures one part of a RoofLocalData's state and can put it back.
// MementoRestore<M> turns any memento into an undo record. After undo/redo it tells an
// IRoofEditListener (observer) so the modifier can refresh, without the undo code depending on
// the modifier class.
//**************************************************************************
#pragma once

#include "RoofLocalData.h"

#include <hold.h>
#include <vector>

// Observer of state changes made by undo/redo
class IRoofEditListener
{
public:
    virtual ~IRoofEditListener() = default;
    virtual void SelectionChanged() = 0;
    virtual void DirectionsChanged() = 0;
};

// Memento: the edge or polygon selection of one level
class SelectionMemento
{
    int level;
    BitArray sel;

public:
    SelectionMemento(const RoofLocalData& d, int lvl) : level(lvl), sel(d.Sel(lvl)) {}
    void Capture(const RoofLocalData& d) { sel = d.Sel(level); }
    void ApplyTo(RoofLocalData& d) const { d.Sel(level) = sel; }
    static void Notify(IRoofEditListener& l) { l.SelectionChanged(); }
    static const MCHAR* Name() { return _T("Roof Designer Selection"); }
    int Size() const { return (int)sizeof(*this) + sel.GetSize() / 8; }
};

// Memento: the per-polygon directions and vector angles
class DirectionMemento
{
    std::vector<signed char> dir;
    std::vector<float> angle;

public:
    explicit DirectionMemento(const RoofLocalData& d) { Capture(d); }
    void Capture(const RoofLocalData& d) { dir = d.faceDir; angle = d.faceAngle; }
    void ApplyTo(RoofLocalData& d) const { d.faceDir = dir; d.faceAngle = angle; }
    bool SameAs(const RoofLocalData& d) const { return dir == d.faceDir && angle == d.faceAngle; }
    static void Notify(IRoofEditListener& l) { l.DirectionsChanged(); }
    static const MCHAR* Name() { return _T("Roof Designer Direction"); }
    int Size() const { return (int)(sizeof(*this) + dir.size() + angle.size() * sizeof(float)); }
};

// Undo record built from a memento: holds the "before" state, captures the "after" state on undo
template <typename Memento>
class MementoRestore : public RestoreObj
{
    IRoofEditListener& listener;
    RoofLocalData& data;
    Memento undo;
    Memento redo;

public:
    template <typename... Args>
    MementoRestore(IRoofEditListener& l, RoofLocalData& d, Args&&... args)
        : listener(l), data(d), undo(d, args...), redo(undo) {}

    const Memento& Before() const { return undo; }

    void Restore(int isUndo) override
    {
        if (isUndo) redo.Capture(data);
        undo.ApplyTo(data);
        Memento::Notify(listener);
    }
    void Redo() override
    {
        redo.ApplyTo(data);
        Memento::Notify(listener);
    }
    int Size() override { return (int)sizeof(*this) + undo.Size() + redo.Size(); }
    MSTR Description() override { return Memento::Name(); }
};

using SelectionRestore = MementoRestore<SelectionMemento>;
using DirectionRestore = MementoRestore<DirectionMemento>;

// Scoped undo step (RAII): opens a hold if none is open and accepts it when it goes out of
// scope. Inside a hold opened by someone else (e.g. a spinner drag) it does nothing.
class UndoScope
{
    const bool owns;
    const MCHAR* name;

public:
    explicit UndoScope(const MCHAR* undoName) : owns(!theHold.Holding()), name(undoName)
    {
        if (owns) theHold.Begin();
    }
    ~UndoScope()
    {
        if (owns) theHold.Accept(name);
    }
    bool Owns() const { return owns; }
    UndoScope(const UndoScope&) = delete;
    UndoScope& operator=(const UndoScope&) = delete;
};
