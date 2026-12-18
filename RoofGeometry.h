//**************************************************************************
// Roof Designer - polygon direction geometry
//
// Per-polygon direction code: 0 = none, 1/2/3 = +X/+Y/+Z, -1/-2/-3 = -X/-Y/-Z.
// X and Z are object axes; Y is relative to the polygon (up the slope).
//**************************************************************************
#pragma once

#include "RoofCommon.h"

namespace RoofGeometry
{
    // Unit axis for a direction code (object space)
    Point3 DirectionVector(int dir);

    // Direction for one polygon: X/Z are object axes; Y lies in the polygon plane and points up
    // the slope (object Z projected), or object Y projected when the polygon is flat.
    Point3 FaceDirection(MNMesh& m, int face, int dir);

    // Corners of a quad ordered from its start edge: c[0]-c[1] is the start edge, c[3]-c[2] the
    // opposite edge. The start edge is the one farthest "behind" along FaceDirection.
    // False if the polygon has no direction or isn't a quad.
    bool QuadCorners(MNMesh& m, int face, int dir, Point3 c[4]);

    // "+Y (up)", "-X", ... for the UI
    const MCHAR* DirectionName(int dir);
}

// A quad's distribution frame, in the polygon's plane:
//   y = the polygon vector: start edge midpoint -> opposite edge midpoint, rotated by the
//       polygon's angle around its normal
//   x = across (y x n), n = polygon normal, o = center of the four corners
//   p = the corners in (x, y) coordinates, used to clip rows to the polygon
class QuadFrame
{
public:
    Point3 o, x, y, n;
    Point2 p[4];
    float minX = 0.0f, maxX = 0.0f;

    // Factory. 'tm' (optional) moves the frame out of object space (e.g. to world); the start
    // edge is still chosen from the object's own axes.
    static bool Build(MNMesh& m, int face, int dir, float angleDeg, QuadFrame& out,
                      const Matrix3* tm = nullptr);

    Point3 At(float px, float py) const { return o + x * px + y * py; }
    Point3 Corner(int j) const { return At(p[j].x, p[j].y); }

    // Part of the line "x = px" inside the quad, as y0..y1
    bool Clip(float px, float& y0, float& y1) const;

    // Y extent of the quad within the strip x0..x1
    bool StripExtent(float x0, float x1, float& y0, float& y1) const;

    // Plane through edge j (corner j -> j+1), perpendicular to the polygon, normal pointing
    // into the quad: DotProd(N, X) = off on the plane
    bool EdgePlane(int j, Point3& N, float& off) const;

    // The polygon vector as drawn: through the middle of the quad, from where it enters the
    // polygon to where it leaves it
    bool CenterLine(Point3& start, Point3& end) const;
};
