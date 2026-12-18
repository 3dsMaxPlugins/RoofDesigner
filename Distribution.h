//**************************************************************************
// Roof Designer - distribution of the picked objects over the roof
//
// Strategy pattern: each IPlacementStrategy fills a MeshBatch with copies in its own way
// (roof tiles on polygons, ridge tiles on edges). RoofDistributor builds the strategies from the
// settings, runs them in world space and returns the merged copies in roof object space.
//**************************************************************************
#pragma once

#include "RoofLocalData.h"

#include <memory>
#include <vector>

// A picked object prepared for placing: its mesh (scene scale kept), its size, and a transform
// that centers it in X and puts its Y extent at 0..length. Z: bottom at 0 or pivot kept.
class TileSource
{
public:
    enum class Anchor { Bottom, Pivot };

    MNMesh mesh;
    Matrix3 pre;
    float length = 0.0f;  // Y size
    float width = 0.0f;   // X size

    // Factory. 'rotation' turns the object around its pivot before it is measured.
    static bool Load(TimeValue t, INode* node, Interval& valid, Anchor anchor,
                     const Matrix3* rotation, TileSource& out);

    // Object transform that places a copy: its X/Y/Z along the given axes, its origin
    // (see 'pre') at 'origin'
    Matrix3 PlaceAt(const Point3& x, const Point3& y, const Point3& z, const Point3& origin) const;

    bool HasSize() const { return width > 1e-4f && length > 1e-4f; }
};

// Collects transformed copies with a safety limit on their number, then merges them
class MeshBatch
{
    std::vector<MNMesh> pieces;
    int budget;

public:
    explicit MeshBatch(int maxCopies) : budget(maxCopies) {}

    int Remaining() const { return budget; }
    bool Full() const { return budget <= 0; }
    bool Empty() const { return pieces.empty(); }

    // Adds one copy of 'src' transformed by 'tm' (counts against the limit)
    bool AddCopy(const MNMesh& src, const Matrix3& tm);
    // Adds a finished mesh; 'Spend' counts the copies it was made of against the limit
    void Add(MNMesh&& mesh);
    void Spend(int copies) { budget -= copies; }

    MNMesh Merge();
};

// What the strategies work on: the roof in object space (indices, directions) and in world space
struct DistributionContext
{
    MNMesh& roof;            // object space
    mutable MNMesh roofWorld;  // world space copy (mutable: MNMesh normal queries aren't const)
    Matrix3 toWorld;
    const RoofLocalData& data;
    float offset = 0.0f;

    DistributionContext(MNMesh& m, const Matrix3& tm, const RoofLocalData& d, float off);
};

class IPlacementStrategy
{
public:
    virtual ~IPlacementStrategy() = default;
    virtual void Place(const DistributionContext& ctx, MeshBatch& out) const = 0;
};

// Roof tiles: every polygon with a direction is covered by parallel columns along its (rotated)
// polygon vector. Columns are as wide as the tile (X size) and tiles follow one another at
// their Y size, each column starting where it enters the polygon. Everything outside the
// polygon is cut off on its edges. The tile's bottom sits on the polygon + Offset.
class PolygonTileFill : public IPlacementStrategy
{
    const TileSource& tile;

public:
    explicit PolygonTileFill(const TileSource& t) : tile(t) {}
    void Place(const DistributionContext& ctx, MeshBatch& out) const override;
};

// Ridge tiles: every selected edge gets a row from one end to the other, the fewest copies that
// cover it, first flush with the start and last flush with the end. Y follows the edge, Z the
// average normal of the edge's faces; the ridge object's pivot sits on the edge.
class RidgeEdgeRow : public IPlacementStrategy
{
    const TileSource& ridge;

public:
    explicit RidgeEdgeRow(const TileSource& r) : ridge(r) {}
    void Place(const DistributionContext& ctx, MeshBatch& out) const override;
};

// Everything the distribution reads from the parameter block
struct DistributionSettings
{
    INode* tileNode = nullptr;
    INode* ridgeNode = nullptr;
    Matrix3 ridgeRotation;
    float offset = 0.0f;
};

class RoofDistributor
{
    const DistributionSettings& settings;

public:
    static constexpr int MaxCopies = 200000;  // safety limit per object

    explicit RoofDistributor(const DistributionSettings& s) : settings(s) {}

    // The copies for 'roof' (object space of 'node'); false if there is nothing to place
    bool Build(TimeValue t, MNMesh& roof, const RoofLocalData& data, INode* node,
               Interval& valid, MNMesh& copies) const;
};
