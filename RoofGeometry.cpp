#include "RoofGeometry.h"

#include <algorithm>

namespace RoofGeometry
{
    Point3 DirectionVector(int dir)
    {
        const float s = dir < 0 ? -1.0f : 1.0f;
        switch (dir < 0 ? -dir : dir)
        {
        case 1: return Point3(s, 0.0f, 0.0f);
        case 2: return Point3(0.0f, s, 0.0f);
        case 3: return Point3(0.0f, 0.0f, s);
        }
        return Point3(0.0f, 0.0f, 0.0f);
    }

    Point3 FaceDirection(MNMesh& m, int face, int dir)
    {
        if (dir != 2 && dir != -2) return DirectionVector(dir);

        const Point3 n = m.GetFaceNormal(face, true);
        Point3 y = Point3(0, 0, 1) - n * n.z;  // object Z projected onto the polygon plane
        if (Length(y) < 1e-3f)
            y = Point3(0, 1, 0) - n * n.y;     // flat polygon: object Y projected instead
        if (Length(y) < 1e-6f) return DirectionVector(dir);
        return Normalize(y) * (dir < 0 ? -1.0f : 1.0f);
    }

    bool IsDirectable(const MNMesh& m, int face)
    {
        return face >= 0 && face < m.numf && !m.f[face].GetFlag(MN_DEAD) && m.f[face].deg >= 3;
    }

    bool PolygonCorners(MNMesh& m, int face, int dir, std::vector<Point3>& c, int& start)
    {
        if (dir == 0 || !IsDirectable(m, face)) return false;
        const MNFace& f = m.f[face];
        const int deg = f.deg;

        // Start edge: the edge whose midpoint is farthest behind along the direction
        const Point3 axis = FaceDirection(m, face, dir);
        start = 0;
        float best = 0.0f;
        for (int j = 0; j < deg; j++)
        {
            const Point3 mid = (m.v[f.vtx[j]].p + m.v[f.vtx[(j + 1) % deg]].p) * 0.5f;
            const float d = DotProd(mid, axis);
            if (j == 0 || d < best) { best = d; start = j; }
        }

        c.resize(deg);
        for (int j = 0; j < deg; j++) c[j] = m.v[f.vtx[(start + j) % deg]].p;
        return true;
    }

    const MCHAR* DirectionName(int dir)
    {
        static const MCHAR* names[] = { _T("-Z"), _T("-Y (down)"), _T("-X"), _T("none"),
                                        _T("+X"), _T("+Y (up)"), _T("+Z") };
        return (dir >= -3 && dir <= 3) ? names[dir + 3] : _T("?");
    }
}

namespace
{
    // Grows y0..y1 to include a..b
    struct Extent
    {
        float y0 = 0.0f, y1 = 0.0f;
        bool any = false;
        void Add(float a, float b)
        {
            y0 = any ? (std::min)(y0, (std::min)(a, b)) : (std::min)(a, b);
            y1 = any ? (std::max)(y1, (std::max)(a, b)) : (std::max)(a, b);
            any = true;
        }
    };

    // Newell normal of a closed polygon (follows its winding; robust for concave polygons)
    Point3 PolygonNormal(const std::vector<Point3>& c)
    {
        Point3 n(0, 0, 0);
        const int k = (int)c.size();
        for (int j = 0; j < k; j++)
            n += CrossProd(c[j], c[(j + 1) % k]);
        return n;
    }

    // Plane through a -> b, perpendicular to the polygon (normal n), keeping the side of 'inside'
    bool EdgePlane(const Point3& a, const Point3& b, const Point3& n, const Point3& inside, CutPlane& out)
    {
        Point3 N = CrossProd(b - a, n);
        if (Length(N) < 1e-6f) return false;
        N = Normalize(N);
        if (DotProd(N, inside - a) < 0.0f) N = -N;
        out.N = N;
        out.off = DotProd(N, a);
        return true;
    }
}

//--------------------------------------------------------------------------
// PolyFrame
//--------------------------------------------------------------------------
bool PolyFrame::Build(MNMesh& m, int face, int dir, float angleDeg, PolyFrame& q, const Matrix3* tm)
{
    int start = 0;
    if (!RoofGeometry::PolygonCorners(m, face, dir, q.c, start)) return false;
    const int k = q.Corners();

    // Normal (on the same side as the face normal, also when 'tm' mirrors)
    const Point3 faceNormal = m.GetFaceNormal(face, true);
    q.n = faceNormal;
    if (tm)
    {
        for (Point3& pt : q.c) pt = pt * (*tm);
        Point3 nw = PolygonNormal(q.c);
        if (Length(nw) < 1e-9f) return false;
        nw = Normalize(nw);
        if (DotProd(nw, VectorTransform(*tm, faceNormal)) < 0.0f) nw = -nw;
        q.n = nw;
    }

    q.o = Point3(0, 0, 0);
    for (const Point3& pt : q.c) q.o += pt;
    q.o /= (float)k;

    // Unrotated polygon vector
    Point3 v;
    if (k == 4)
        v = (q.c[3] + q.c[2]) * 0.5f - (q.c[0] + q.c[1]) * 0.5f;  // edge midpoint to edge midpoint
    else
    {
        v = CrossProd(q.n, q.c[1] - q.c[0]);  // perpendicular to the start edge...
        if (DotProd(v, q.o - q.c[0]) < 0.0f) v = -v;  // ...into the polygon
    }
    v -= q.n * DotProd(v, q.n);
    if (Length(v) < 1e-6f) return false;
    v = Normalize(v);

    const float a = angleDeg * PI / 180.0f;
    q.y = v * cosf(a) + CrossProd(q.n, v) * sinf(a);  // rotate around the normal
    q.x = CrossProd(q.y, q.n);

    q.p.resize(k);
    for (int j = 0; j < k; j++)
    {
        const Point3 d = q.c[j] - q.o;
        q.p[j] = Point2(DotProd(d, q.x), DotProd(d, q.y));
        if (j == 0 || q.p[j].x < q.minX) q.minX = q.p[j].x;
        if (j == 0 || q.p[j].x > q.maxX) q.maxX = q.p[j].x;
    }

    // Convex? (every corner turns the same way as the polygon's winding)
    Point3 wn = PolygonNormal(q.c);
    if (Length(wn) > 1e-12f) wn = Normalize(wn);
    q.convex = true;
    for (int j = 0; j < k && q.convex; j++)
    {
        const Point3 e0 = q.c[(j + 1) % k] - q.c[j];
        const Point3 e1 = q.c[(j + 2) % k] - q.c[(j + 1) % k];
        if (DotProd(CrossProd(e0, e1), wn) < -1e-6f * Length(e0) * Length(e1)) q.convex = false;
    }

    // Concave polygons are cut per triangle: take the face's own triangulation
    q.tris.clear();
    if (!q.convex)
    {
        Tab<int> tri;
        static_cast<const MNFace&>(m.f[face]).GetTriangles(tri);
        for (int t = 0; t + 2 < tri.Count(); t += 3)
        {
            std::array<int, 3> idx;
            for (int s = 0; s < 3; s++) idx[s] = (tri[t + s] - start + k) % k;  // face corner -> c index
            q.tris.push_back(idx);
        }
    }
    return q.maxX - q.minX > 1e-6f;
}

bool PolyFrame::Clip(float px, float& y0, float& y1) const
{
    Extent e;
    const int k = (int)p.size();
    for (int j = 0; j < k; j++)
    {
        const Point2& a = p[j];
        const Point2& b = p[(j + 1) % k];
        if ((a.x - px) * (b.x - px) > 0.0f) continue;  // edge doesn't cross the line
        if (fabsf(b.x - a.x) < 1e-9f) e.Add(a.y, b.y);
        else
        {
            const float t = (px - a.x) / (b.x - a.x);
            const float yy = a.y + t * (b.y - a.y);
            e.Add(yy, yy);
        }
    }
    y0 = e.y0;
    y1 = e.y1;
    return e.any && y1 - y0 > 1e-6f;
}

bool PolyFrame::StripExtent(float x0, float x1, float& y0, float& y1) const
{
    Extent e;
    const float probes[3] = { (std::max)(x0, minX), (x0 + x1) * 0.5f, (std::min)(x1, maxX) };
    float a, b;
    for (float px : probes)
        if (Clip(px, a, b)) e.Add(a, b);
    for (const Point2& c2 : p)
        if (c2.x >= x0 && c2.x <= x1) e.Add(c2.y, c2.y);
    y0 = e.y0;
    y1 = e.y1;
    return e.any && y1 - y0 > 1e-6f;
}

std::vector<std::vector<CutPlane>> PolyFrame::ConvexRegions() const
{
    std::vector<std::vector<CutPlane>> regions;
    CutPlane plane;
    if (convex)
    {
        std::vector<CutPlane> planes;
        const int k = Corners();
        for (int j = 0; j < k; j++)
            if (EdgePlane(c[j], c[(j + 1) % k], n, o, plane)) planes.push_back(plane);
        regions.push_back(std::move(planes));
        return regions;
    }
    for (const auto& t : tris)
    {
        const Point3 inside = (c[t[0]] + c[t[1]] + c[t[2]]) / 3.0f;
        std::vector<CutPlane> planes;
        for (int s = 0; s < 3; s++)
            if (EdgePlane(c[t[s]], c[t[(s + 1) % 3]], n, inside, plane)) planes.push_back(plane);
        if (planes.size() == 3) regions.push_back(std::move(planes));  // skip degenerate triangles
    }
    return regions;
}

bool PolyFrame::CenterLine(Point3& start, Point3& end) const
{
    const float px = (minX + maxX) * 0.5f;
    float y0, y1;
    if (!Clip(px, y0, y1)) return false;
    start = At(px, y0);
    end = At(px, y1);
    return true;
}
