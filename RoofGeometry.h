//**************************************************************************
// Roof Designer - polygon direction geometry
//
// Per-polygon direction code: 0 = none, 1/2/3 = +X/+Y/+Z, -1/-2/-3 = -X/-Y/-Z.
// X and Z are object axes; Y is relative to the polygon (up the slope).
// Works on any polygon with 3 or more corners (triangles, quads, n-gons, convex or not).
//**************************************************************************
#pragma once

#include "RoofCommon.h"

#include <array>
#include <vector>

namespace RoofGeometry
{
    // Unit axis for a direction code (object space)
    Point3 DirectionVector(int dir);

    // Direction for one polygon: X/Z are object axes; Y lies in the polygon plane and points up
    // the slope (object Z projected), or object Y projected when the polygon is flat.
    Point3 FaceDirection(MNMesh& m, int face, int dir);

    // True if the face can carry a direction (live, at least 3 corners)
    bool IsDirectable(const MNMesh& m, int face);

    // Corners of a polygon starting at its start edge: c[0]-c[1] is the start edge, the rest
    // follow in the face's order. The start edge is the one farthest "behind" along
    // FaceDirection. 'start' receives the face corner index of c[0].
    // False if the polygon has no direction or can't carry one.
    bool PolygonCorners(MNMesh& m, int face, int dir, std::vector<Point3>& c, int& start);

    // "+Y (up)", "-X", ... for the UI
    const MCHAR* DirectionName(int dir);
}

// A cutting plane: DotProd(N, X) = off, N pointing to the side that is kept
struct CutPlane
{
    Point3 N;
    float off;
};

// A polygon's distribution frame, in the polygon's plane:
//   y = the polygon vector, rotated by the polygon's angle around its normal. Quads: start edge
//       midpoint -> opposite edge midpoint. Other polygons: perpendicular to the start edge,
//       into the polygon.
//   x = across (y x n), n = polygon normal, o = center of the corners
//   p = the corners in (x, y) coordinates, used to clip rows to the polygon
class PolyFrame
{
public:
    Point3 o, x, y, n;
    std::vector<Point3> c;  // corners (object or 'tm' space), from the start edge
    std::vector<Point2> p;  // the same corners in frame coordinates
    std::vector<std::array<int, 3>> tris;  // triangulation (indices into c)
    bool convex = true;
    float minX = 0.0f, maxX = 0.0f;

    // Factory. 'tm' (optional) moves the frame out of object space (e.g. to world); the start
    // edge is still chosen from the object's own axes.
    static bool Build(MNMesh& m, int face, int dir, float angleDeg, PolyFrame& out,
                      const Matrix3* tm = nullptr);

    int Corners() const { return (int)c.size(); }
    Point3 At(float px, float py) const { return o + x * px + y * py; }

    // Extent along y of the polygon on the line "x = px", as y0..y1
    bool Clip(float px, float& y0, float& y1) const;

    // Y extent of the polygon within the strip x0..x1
    bool StripExtent(float x0, float x1, float& y0, float& y1) const;

    // The polygon as convex regions, each given by planes perpendicular to the polygon through
    // its edges: a convex polygon is one region, a concave one is split into its triangles
    std::vector<std::vector<CutPlane>> ConvexRegions() const;

    // The polygon vector as drawn: through the middle of the polygon, from where it enters the
    // polygon to where it leaves it
    bool CenterLine(Point3& start, Point3& end) const;
};
