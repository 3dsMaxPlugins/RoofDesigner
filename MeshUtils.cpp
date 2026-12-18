#include "MeshUtils.h"

#include <algorithm>

namespace
{
    // Brings two meshes to a common channel setup, so operator+= can't read a missing channel
    void MatchChannels(MNMesh& a, MNMesh& b)
    {
        const int numMaps = (std::max)(a.MNum(), b.MNum());
        if (a.MNum() < numMaps) a.SetMapNum(numMaps);
        if (b.MNum() < numMaps) b.SetMapNum(numMaps);
        for (int mp = -NUM_HIDDENMAPS; mp < numMaps; mp++)
        {
            MNMap* ma = a.M(mp);
            MNMap* mb = b.M(mp);
            const bool liveA = ma && !ma->GetFlag(MN_DEAD);
            const bool liveB = mb && !mb->GetFlag(MN_DEAD);
            if (liveA && !liveB)      b.InitMap(mp);
            else if (liveB && !liveA) a.InitMap(mp);
        }

        const int numVD = (std::max)(a.VDNum(), b.VDNum());
        for (int vd = 0; vd < numVD; vd++)
            if (a.vDataSupport(vd) != b.vDataSupport(vd))
            {
                a.setVDataSupport(vd, TRUE);
                b.setVDataSupport(vd, TRUE);
            }

        const int numED = (std::max)(a.EDNum(), b.EDNum());
        for (int ed = 0; ed < numED; ed++)
            if (a.eDataSupport(ed) != b.eDataSupport(ed))
            {
                a.setEDataSupport(ed, TRUE);
                b.setEDataSupport(ed, TRUE);
            }

        if ((a.GetSpecifiedNormals() != nullptr) != (b.GetSpecifiedNormals() != nullptr))
        {
            a.ClearSpecifiedNormals();
            b.ClearSpecifiedNormals();
        }
    }
}

namespace MeshUtils
{
    void Append(MNMesh& into, MNMesh& from)
    {
        if (from.numf == 0) return;
        if (into.numv == 0 && into.numf == 0)
        {
            into = from;
            return;
        }
        MatchChannels(into, from);
        into += from;
    }

    MNMesh Merge(std::vector<MNMesh>& pieces)
    {
        if (pieces.empty()) return MNMesh();
        while (pieces.size() > 1)
        {
            std::vector<MNMesh> merged((pieces.size() + 1) / 2);
            for (size_t j = 0; j < merged.size(); j++)
            {
                merged[j] = pieces[2 * j];
                if (2 * j + 1 < pieces.size()) Append(merged[j], pieces[2 * j + 1]);
            }
            pieces.swap(merged);
        }
        MNMesh result = pieces[0];
        pieces.clear();
        return result;
    }

    void FlipAllFaces(MNMesh& m)
    {
        for (int f = 0; f < m.numf; f++) m.f[f].SetFlag(MN_USER);
        m.FlipElementNormals(MN_USER);
        m.ClearFFlags(MN_USER);
    }

    void TransformKeepOutward(MNMesh& m, const Matrix3& tm)
    {
        m.Transform(tm);
        if (tm.Parity()) FlipAllFaces(m);
    }

    void CutAway(MNMesh& m, const Point3& N, float off)
    {
        if (!m.GetFlag(MN_MESH_FILLED_IN)) m.FillInMesh();
        // With 'remove', Slice deletes the side where DotProd(N, X) < off (verified with a test
        // program; the SDK docs say the opposite)
        Point3 normal = N;
        m.Slice(normal, off, MNEPS, false, true);
    }
}
