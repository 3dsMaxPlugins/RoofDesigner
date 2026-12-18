#include "Distribution.h"
#include "MeshUtils.h"
#include "RoofGeometry.h"

#include <decomp.h>
#include <algorithm>

namespace
{
    // Rows of a transform: X, Y, Z axes and origin
    Matrix3 Frame(const Point3& x, const Point3& y, const Point3& z, const Point3& origin)
    {
        Matrix3 m;
        m.SetRow(0, x);
        m.SetRow(1, y);
        m.SetRow(2, z);
        m.SetRow(3, origin);
        return m;
    }

    // The stretch part of a transform (scale/skew), without position and rotation
    Matrix3 StretchOf(Matrix3 tm)
    {
        tm.NoTrans();
        AffineParts ap;
        decomp_affine(tm, &ap);
        Matrix3 rot;
        ap.q.MakeMatrix(rot);
        return tm * Inverse(rot);  // tm = stretch * rotation
    }

    // The picked object's mesh in its own object space (pivot = origin) with its scene scale,
    // selection flags cleared
    bool EvalPickedMesh(TimeValue t, INode* node, MNMesh& out, Interval& valid)
    {
        ObjectState os = node->EvalWorldState(t);
        if (!os.obj || os.obj->SuperClassID() != GEOMOBJECT_CLASS_ID) return false;
        if (!os.obj->CanConvertToType(polyObjectClassID)) return false;
        valid &= os.Validity(t);

        PolyObject* poly = static_cast<PolyObject*>(os.obj->ConvertToType(t, polyObjectClassID));
        if (!poly) return false;
        out = poly->GetMesh();
        if (poly != os.obj) poly->MaybeAutoDelete();

        MeshUtils::TransformKeepOutward(out, StretchOf(node->GetObjectTM(t, &valid)));

        if (!out.GetFlag(MN_MESH_FILLED_IN)) out.FillInMesh();
        out.ClearVFlags(MN_SEL);
        out.ClearEFlags(MN_SEL);
        out.ClearFFlags(MN_SEL);
        return out.numf > 0;
    }

    // Fewest copies of 'size' covering 'len' without gaps, first flush with the start and last
    // flush with the end; returns the count and the distance between copies
    int FitCount(float len, float size, float& step)
    {
        step = 0.0f;
        if (size <= 1e-4f || len <= size) return 1;
        const int count = (std::min)((int)ceilf(len / size - 1e-4f), 10000);
        if (count < 2) return 1;
        step = (len - size) / (float)(count - 1);
        return count;
    }
}

//--------------------------------------------------------------------------
// TileSource
//--------------------------------------------------------------------------
bool TileSource::Load(TimeValue t, INode* node, Interval& valid, Anchor anchor,
                      const Matrix3* rotation, TileSource& out)
{
    if (!node || !EvalPickedMesh(t, node, out.mesh, valid)) return false;
    if (rotation) out.mesh.Transform(*rotation);
    Box3 box;
    out.mesh.BBox(box);
    out.length = box.pmax.y - box.pmin.y;
    out.width = box.pmax.x - box.pmin.x;
    out.pre = TransMatrix(Point3(-(box.pmin.x + box.pmax.x) * 0.5f, -box.pmin.y,
                                 anchor == Anchor::Bottom ? -box.pmin.z : 0.0f));
    return true;
}

Matrix3 TileSource::PlaceAt(const Point3& x, const Point3& y, const Point3& z, const Point3& origin) const
{
    return pre * Frame(x, y, z, origin);
}

//--------------------------------------------------------------------------
// MeshBatch
//--------------------------------------------------------------------------
bool MeshBatch::AddCopy(const MNMesh& src, const Matrix3& tm)
{
    if (budget <= 0) return false;
    pieces.emplace_back(src);
    pieces.back().Transform(tm);
    budget--;
    return true;
}

void MeshBatch::Add(MNMesh&& mesh)
{
    if (mesh.numf > 0) pieces.push_back(std::move(mesh));
}

MNMesh MeshBatch::Merge()
{
    return MeshUtils::Merge(pieces);
}

//--------------------------------------------------------------------------
// DistributionContext
//--------------------------------------------------------------------------
DistributionContext::DistributionContext(MNMesh& m, const Matrix3& tm, const RoofLocalData& d, float off)
    : roof(m), roofWorld(m), toWorld(tm), data(d), offset(off)
{
    roofWorld.Transform(toWorld);
}

//--------------------------------------------------------------------------
// Strategies
//--------------------------------------------------------------------------
void PolygonTileFill::Place(const DistributionContext& ctx, MeshBatch& out) const
{
    if (!tile.HasSize()) return;
    const float tw = tile.width, tl = tile.length;

    for (int i = 0; i < ctx.roof.numf && !out.Full(); i++)
    {
        PolyFrame q;
        if (!PolyFrame::Build(ctx.roof, i, ctx.data.Dir(i), ctx.data.Angle(i), q, &ctx.toWorld)) continue;

        // Columns of tiles over the polygon, in its own batch so it can be cut alone
        MeshBatch polygon(out.Remaining());
        const int cols = (std::min)((int)ceilf((q.maxX - q.minX) / tw - 1e-4f), 10000);
        for (int col = 0; col < cols && !polygon.Full(); col++)
        {
            const float x0 = q.minX + col * tw, xc = x0 + tw * 0.5f;
            float y0, y1;
            if (!q.StripExtent(x0, x0 + tw, y0, y1)) continue;

            const int rows = (int)ceilf((y1 - y0) / tl - 1e-4f);
            for (int r = 0; r < rows; r++)
                if (!polygon.AddCopy(tile.mesh, tile.PlaceAt(q.x, q.y, q.n, q.At(xc, y0 + r * tl) + q.n * ctx.offset)))
                    break;
        }
        if (polygon.Empty()) continue;
        const int used = out.Remaining() - polygon.Remaining();

        // Cut away everything outside the polygon with planes through its edges, perpendicular to
        // it. Planes only describe convex shapes, so a concave polygon is cut per triangle.
        MNMesh tiles = polygon.Merge();
        const auto regions = q.ConvexRegions();
        for (size_t r = 0; r < regions.size(); r++)
        {
            MNMesh cut = (r + 1 < regions.size()) ? tiles : std::move(tiles);
            for (const CutPlane& plane : regions[r]) MeshUtils::CutAway(cut, plane.N, plane.off);
            cut.CollapseDeadStructs();
            out.Add(std::move(cut));
        }
        out.Spend(used);
    }
}

void RidgeEdgeRow::Place(const DistributionContext& ctx, MeshBatch& out) const
{
    MNMesh& roof = ctx.roofWorld;
    const BitArray& sel = ctx.data.edgeSel;
    const int numEdges = (std::min)((int)roof.nume, (int)sel.GetSize());

    for (int i = 0; i < numEdges && !out.Full(); i++)
    {
        if (!sel[i]) continue;
        const MNEdge& e = roof.e[i];
        if (e.GetFlag(MN_DEAD)) continue;

        Point3 up(0, 0, 0);
        if (e.f1 >= 0) up += roof.GetFaceNormal(e.f1, true);
        if (e.f2 >= 0) up += roof.GetFaceNormal(e.f2, true);
        if (Length(up) < 1e-6f) up = Point3(0, 0, 1);
        if (ctx.toWorld.Parity()) up = -up;  // mirrored roof: its world normals point inward

        const Point3 start = roof.v[e.v1].p;
        const Point3 end = roof.v[e.v2].p;
        const float len = Length(end - start);
        if (len < 1e-6f) continue;
        const Point3 yAxis = (end - start) / len;
        Point3 zAxis = up - yAxis * DotProd(up, yAxis);
        if (Length(zAxis) < 1e-6f) continue;
        zAxis = Normalize(zAxis);
        const Point3 xAxis = CrossProd(yAxis, zAxis);

        float step;
        const int count = FitCount(len, ridge.length, step);
        for (int k = 0; k < count; k++)
            if (!out.AddCopy(ridge.mesh, ridge.PlaceAt(xAxis, yAxis, zAxis, start + yAxis * (k * step))))
                break;
    }
}

//--------------------------------------------------------------------------
// RoofDistributor
//--------------------------------------------------------------------------
bool RoofDistributor::Build(TimeValue t, MNMesh& roof, const RoofLocalData& data, INode* node,
                            Interval& valid, MNMesh& copies) const
{
    TileSource tile, ridge;
    std::vector<std::unique_ptr<IPlacementStrategy>> strategies;
    if (TileSource::Load(t, settings.tileNode, valid, TileSource::Anchor::Bottom, nullptr, tile))
        strategies.push_back(std::make_unique<PolygonTileFill>(tile));
    if (TileSource::Load(t, settings.ridgeNode, valid, TileSource::Anchor::Pivot, &settings.ridgeRotation, ridge))
        strategies.push_back(std::make_unique<RidgeEdgeRow>(ridge));
    if (strategies.empty()) return false;

    // Placed in world space, so a scaled roof object doesn't stretch the copies
    Matrix3 toWorld;  // identity
    if (node) toWorld = node->GetObjectTM(t, &valid);
    const DistributionContext ctx(roof, toWorld, data, settings.offset);

    MeshBatch batch(MaxCopies);
    for (const auto& strategy : strategies)
        strategy->Place(ctx, batch);
    if (batch.Empty()) return false;

    copies = batch.Merge();
    if (copies.numf == 0) return false;
    MeshUtils::TransformKeepOutward(copies, Inverse(toWorld));  // back into roof object space
    return true;
}
