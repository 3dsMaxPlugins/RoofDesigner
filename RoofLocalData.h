//**************************************************************************
// Roof Designer - per-object data
//
// The stored edge/polygon selections and per-polygon directions of one object the modifier
// is applied to, plus a copy of its roof mesh for hit testing while the modifier is edited.
//**************************************************************************
#pragma once

#include "RoofCommon.h"

#include <vector>

class RoofLocalData : public LocalModData
{
public:
    BitArray edgeSel;
    BitArray faceSel;
    std::vector<signed char> faceDir;  // per polygon direction code (see RoofGeometry.h)
    std::vector<float> faceAngle;      // per polygon vector rotation, degrees around the normal
    MNMesh* cache = nullptr;           // roof mesh, only while the modifier is being edited

    ~RoofLocalData() override { FreeCache(); }
    LocalModData* Clone() override;

    int Dir(int face) const { return face < (int)faceDir.size() ? faceDir[face] : 0; }
    float Angle(int face) const { return face < (int)faceAngle.size() ? faceAngle[face] : 0.0f; }
    BitArray& Sel(int level) { return level == SL_EDGE ? edgeSel : faceSel; }
    const BitArray& Sel(int level) const { return level == SL_EDGE ? edgeSel : faceSel; }

    // Any live polygon with 3+ corners can have a direction (triangles, quads, n-gons).
    // Without a mesh cache we can't tell, so allow it.
    bool CanHaveDirection(int face) const;

    // Makes the per-polygon arrays at least 'numFaces' long
    void FitDirections(int numFaces);

    // Puts the stored selections on the mesh (copies sized to it, so the stored selection
    // survives temporary topology changes) and sizes the direction arrays to it
    void ApplyTo(MNMesh& mesh);

    // Calls f(face, canHaveDirection) for every selected polygon
    template <typename F>
    void ForEachSelectedFace(F f) const
    {
        for (int i = 0; i < faceSel.GetSize(); i++)
            if (faceSel[i]) f(i, CanHaveDirection(i));
    }

    // Element count of a level, from the cache (-1 if unknown)
    int LevelSize(int level) const;

    void SetCache(const MNMesh& mesh);
    void FreeCache();

    IOResult Save(ISave* isave) const;
    IOResult Load(ILoad* iload);
};
