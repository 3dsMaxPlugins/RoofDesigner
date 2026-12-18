#include "RoofLocalData.h"

namespace
{
    // A chunk holding "int count" followed by 'count' raw elements
    template <typename T>
    void WriteArrayChunk(ISave* isave, USHORT id, const std::vector<T>& v)
    {
        if (v.empty()) return;
        ULONG nb;
        const int n = (int)v.size();
        isave->BeginChunk(id);
        isave->Write(&n, sizeof(int), &nb);
        // ISave::Write has typed overloads, some private: write the elements as raw bytes
        isave->Write(reinterpret_cast<const char*>(v.data()), (ULONG)(n * sizeof(T)), &nb);
        isave->EndChunk();
    }

    template <typename T>
    IOResult ReadArrayChunk(ILoad* iload, std::vector<T>& v)
    {
        ULONG nb;
        int n = 0;
        IOResult res = iload->Read(&n, sizeof(int), &nb);
        if (res == IO_OK && n > 0)
        {
            v.resize(n);
            res = iload->Read(reinterpret_cast<char*>(v.data()), (ULONG)(n * sizeof(T)), &nb);
        }
        return res;
    }
}

LocalModData* RoofLocalData::Clone()
{
    RoofLocalData* d = new RoofLocalData();
    d->edgeSel = edgeSel;
    d->faceSel = faceSel;
    d->faceDir = faceDir;
    d->faceAngle = faceAngle;
    return d;
}

bool RoofLocalData::IsQuad(int face) const
{
    if (!cache) return true;
    return face < cache->numf && !cache->f[face].GetFlag(MN_DEAD) && cache->f[face].deg == 4;
}

void RoofLocalData::FitDirections(int numFaces)
{
    if ((int)faceDir.size() < numFaces) faceDir.resize(numFaces, 0);
    if ((int)faceAngle.size() < numFaces) faceAngle.resize(numFaces, 0.0f);
}

void RoofLocalData::ApplyTo(MNMesh& mesh)
{
    BitArray esel = edgeSel;
    BitArray fsel = faceSel;
    esel.SetSize(mesh.nume, TRUE);
    fsel.SetSize(mesh.numf, TRUE);
    mesh.EdgeSelect(esel);
    mesh.FaceSelect(fsel);
    FitDirections(mesh.numf);
}

int RoofLocalData::LevelSize(int level) const
{
    if (!cache) return -1;
    return level == SL_EDGE ? (int)cache->nume : (int)cache->numf;
}

void RoofLocalData::SetCache(const MNMesh& mesh)
{
    FreeCache();
    cache = new MNMesh(mesh);
}

void RoofLocalData::FreeCache()
{
    delete cache;
    cache = nullptr;
}

IOResult RoofLocalData::Save(ISave* isave) const
{
    isave->BeginChunk(RoofChunk::EdgeSel);
    const_cast<BitArray&>(edgeSel).Save(isave);
    isave->EndChunk();
    isave->BeginChunk(RoofChunk::FaceSel);
    const_cast<BitArray&>(faceSel).Save(isave);
    isave->EndChunk();
    WriteArrayChunk(isave, RoofChunk::FaceDir, faceDir);
    WriteArrayChunk(isave, RoofChunk::FaceAngle, faceAngle);
    return IO_OK;
}

IOResult RoofLocalData::Load(ILoad* iload)
{
    IOResult res;
    while ((res = iload->OpenChunk()) == IO_OK)
    {
        switch (iload->CurChunkID())
        {
        case RoofChunk::EdgeSel:   res = edgeSel.Load(iload); break;
        case RoofChunk::FaceSel:   res = faceSel.Load(iload); break;
        case RoofChunk::FaceDir:   res = ReadArrayChunk(iload, faceDir); break;
        case RoofChunk::FaceAngle: res = ReadArrayChunk(iload, faceAngle); break;
        }
        iload->CloseChunk();
        if (res != IO_OK) return res;
    }
    return IO_OK;
}
