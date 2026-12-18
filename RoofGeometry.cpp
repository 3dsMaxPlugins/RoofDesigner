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

    bool QuadCorners(MNMesh& m, int face, int dir, Point3 c[4])
    {
        if (dir == 0 || face < 0 || face >= m.numf) return false;
        const MNFace& f = m.f[face];
        if (f.GetFlag(MN_DEAD) || f.deg != 4) return false;

        const Point3 axis = FaceDirection(m, face, dir);
        Point3 mid[4];
        for (int j = 0; j < 4; j++)
            mid[j] = (m.v[f.vtx[j]].p + m.v[f.vtx[(j + 1) % 4]].p) * 0.5f;

        int s = 0;
        for (int j = 1; j < 4; j++)
            if (DotProd(mid[j], axis) < DotProd(mid[s], axis)) s = j;

        for (int j = 0; j < 4; j++) c[j] = m.v[f.vtx[(s + j) % 4]].p;
        return true;
    }

    const MCHAR* DirectionName(int dir)
    {
        static const MCHAR* names[] = { _T("-Z"), _T("-Y (down)"), _T("-X"), _T("none"),
                                        _T("+X"), _T("+Y (up)"), _T("+Z") };
        return (dir >= -3 && dir <= 3) ? names[dir + 3] : _T("?");
    }
}

//--------------------------------------------------------------------------
// QuadFrame
//--------------------------------------------------------------------------
bool QuadFrame::Build(MNMesh& m, int face, int dir, float angleDeg, QuadFrame& q, const Matrix3* tm)
{
    Point3 c[4];
    if (!RoofGeometry::QuadCorners(m, face, dir, c)) return false;
    q.n = m.GetFaceNormal(face, true);
    if (tm)
    {
        for (Point3& pt : c) pt = pt * (*tm);
        Point3 nw = CrossProd(c[1] - c[0], c[3] - c[0]) + CrossProd(c[3] - c[2], c[1] - c[2]);
        if (Length(nw) < 1e-9f) return false;
        nw = Normalize(nw);
        if (DotProd(nw, VectorTransform(*tm, q.n)) < 0.0f) nw = -nw;  // same side as the face normal
        q.n = nw;
    }

    Point3 v = (c[3] + c[2]) * 0.5f - (c[0] + c[1]) * 0.5f;
    v -= q.n * DotProd(v, q.n);
    if (Length(v) < 1e-6f) return false;
    v = Normalize(v);

    const float a = angleDeg * PI / 180.0f;
    q.y = v * cosf(a) + CrossProd(q.n, v) * sinf(a);  // rotate around the normal
    q.x = CrossProd(q.y, q.n);
    q.o = (c[0] + c[1] + c[2] + c[3]) * 0.25f;
    for (int j = 0; j < 4; j++)
    {
        const Point3 d = c[j] - q.o;
        q.p[j] = Point2(DotProd(d, q.x), DotProd(d, q.y));
        if (j == 0 || q.p[j].x < q.minX) q.minX = q.p[j].x;
        if (j == 0 || q.p[j].x > q.maxX) q.maxX = q.p[j].x;
    }
    return q.maxX - q.minX > 1e-6f;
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
}

bool QuadFrame::Clip(float px, float& y0, float& y1) const
{
    Extent e;
    for (int j = 0; j < 4; j++)
    {
        const Point2& a = p[j];
        const Point2& b = p[(j + 1) % 4];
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

bool QuadFrame::StripExtent(float x0, float x1, float& y0, float& y1) const
{
    Extent e;
    const float probes[3] = { (std::max)(x0, minX), (x0 + x1) * 0.5f, (std::min)(x1, maxX) };
    float a, b;
    for (float px : probes)
        if (Clip(px, a, b)) e.Add(a, b);
    for (const Point2& c : p)
        if (c.x >= x0 && c.x <= x1) e.Add(c.y, c.y);
    y0 = e.y0;
    y1 = e.y1;
    return e.any && y1 - y0 > 1e-6f;
}

bool QuadFrame::EdgePlane(int j, Point3& N, float& off) const
{
    const Point3 a = Corner(j);
    const Point3 b = Corner((j + 1) % 4);
    N = CrossProd(b - a, n);
    if (Length(N) < 1e-6f) return false;
    N = Normalize(N);
    if (DotProd(N, o - a) < 0.0f) N = -N;  // point into the quad
    off = DotProd(N, a);
    return true;
}

bool QuadFrame::CenterLine(Point3& start, Point3& end) const
{
    const float px = (minX + maxX) * 0.5f;
    float y0, y1;
    if (!Clip(px, y0, y1)) return false;
    start = At(px, y0);
    end = At(px, y1);
    return true;
}
