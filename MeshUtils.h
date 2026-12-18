//**************************************************************************
// Roof Designer - MNMesh helpers
//**************************************************************************
#pragma once

#include "RoofCommon.h"

#include <vector>

namespace MeshUtils
{
    // Safe "into += from": MNMesh::operator+= crashes when the two meshes differ in map
    // channels, vertex/edge data or specified normals, so they are matched first
    // ('from' may be modified). An empty 'into' is simply assigned.
    void Append(MNMesh& into, MNMesh& from);

    // Merges meshes in pairs (balanced), much faster than appending one by one.
    // Consumes 'pieces'.
    MNMesh Merge(std::vector<MNMesh>& pieces);

    // Flips every face (after a mirroring transform, to keep faces pointing outward)
    void FlipAllFaces(MNMesh& m);

    // Transform that also keeps faces outward when the matrix mirrors
    void TransformKeepOutward(MNMesh& m, const Matrix3& tm);

    // Removes everything on the outer side of the plane DotProd(N, X) = off
    // (N points to the side that is kept)
    void CutAway(MNMesh& m, const Point3& N, float off);
}
