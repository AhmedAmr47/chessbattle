// =====================================================================
//  ObjLoader.h  -  reads Wavefront .obj (+ .mtl colors). No OpenGL here.
//  Handles: v, vn, f (triangles, quads, polygons, negative indices),
//           usemtl / mtllib (diffuse color Kd). Textures are not used yet.
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cmath>

struct ObjPart
{
    std::string material;
    int first;          // first vertex in ObjMesh::data (counted in vertices)
    int count;          // number of vertices (3 per triangle)
    bool hasColor;
    float color[3];
};

struct ObjMesh
{
    std::vector<float> data;     // 6 floats per vertex: position(3) + normal(3), triangles
    std::vector<ObjPart> parts;  // one part per material
};

inline std::string objFolder(const std::string& path)
{
    size_t s = path.find_last_of("/\\");
    return (s == std::string::npos) ? std::string("") : path.substr(0, s + 1);
}

inline std::string objRestOfLine(std::istringstream& ss)
{
    std::string rest;
    std::getline(ss >> std::ws, rest);
    while (!rest.empty() && (rest[rest.size() - 1] == '\r' || rest[rest.size() - 1] == ' '))
        rest.erase(rest.size() - 1);
    return rest;
}

// "v", "v/vt", "v//vn" or "v/vt/vn"  (0 = missing)
inline void objParseToken(const std::string& t, int& v, int& vt, int& vn)
{
    v = vt = vn = 0;
    size_t a = t.find('/');
    if (a == std::string::npos) { v = std::atoi(t.c_str()); return; }
    v = std::atoi(t.substr(0, a).c_str());
    size_t b = t.find('/', a + 1);
    if (b == std::string::npos) { vt = std::atoi(t.substr(a + 1).c_str()); return; }
    if (b > a + 1) vt = std::atoi(t.substr(a + 1, b - a - 1).c_str());
    vn = std::atoi(t.substr(b + 1).c_str());
}

inline int objIndex(int idx, int size)
{
    if (idx > 0) return idx - 1;
    if (idx < 0) return size + idx;
    return -1;
}

inline void objLoadMtl(const std::string& file, std::map<std::string, std::vector<float> >& colors)
{
    std::ifstream in(file.c_str());
    if (!in) return;
    std::string line, current;
    while (std::getline(in, line))
    {
        std::istringstream ss(line);
        std::string key;
        ss >> key;
        if (key == "newmtl")
            current = objRestOfLine(ss);
        else if (key == "Kd" && !current.empty())
        {
            float r, g, b;
            if (ss >> r >> g >> b)
            {
                std::vector<float> c(3);
                c[0] = r; c[1] = g; c[2] = b;
                colors[current] = c;
            }
        }
    }
}

inline bool loadObj(const std::string& path, ObjMesh& out)
{
    std::ifstream in(path.c_str());
    if (!in) return false;

    std::vector<float> P, N;
    std::map<std::string, std::vector<float> > mtl;
    std::string folder = objFolder(path);

    out.data.clear();
    out.parts.clear();

    ObjPart cur;
    cur.material = "";
    cur.first = 0;
    cur.count = 0;
    cur.hasColor = false;
    cur.color[0] = cur.color[1] = cur.color[2] = 0.8f;

    std::string line;
    while (std::getline(in, line))
    {
        std::istringstream ss(line);
        std::string key;
        ss >> key;

        if (key == "v")
        {
            float x, y, z;
            if (ss >> x >> y >> z) { P.push_back(x); P.push_back(y); P.push_back(z); }
        }
        else if (key == "vn")
        {
            float x, y, z;
            if (ss >> x >> y >> z) { N.push_back(x); N.push_back(y); N.push_back(z); }
        }
        else if (key == "mtllib")
        {
            objLoadMtl(folder + objRestOfLine(ss), mtl);
        }
        else if (key == "usemtl")
        {
            if (cur.count > 0) out.parts.push_back(cur);
            cur.material = objRestOfLine(ss);
            cur.first = (int)(out.data.size() / 6);
            cur.count = 0;
            std::map<std::string, std::vector<float> >::iterator it = mtl.find(cur.material);
            if (it != mtl.end())
            {
                cur.hasColor = true;
                cur.color[0] = it->second[0];
                cur.color[1] = it->second[1];
                cur.color[2] = it->second[2];
            }
            else
            {
                cur.hasColor = false;
                cur.color[0] = cur.color[1] = cur.color[2] = 0.8f;
            }
        }
        else if (key == "f")
        {
            int nPos = (int)(P.size() / 3);
            int nNor = (int)(N.size() / 3);
            std::vector<int> pi, ni;
            bool valid = true;
            std::string tok;
            while (ss >> tok)
            {
                int v, vt, vn;
                objParseToken(tok, v, vt, vn);
                int a = objIndex(v, nPos);
                int b = objIndex(vn, nNor);
                if (a < 0 || a >= nPos) { valid = false; break; }
                if (b >= nNor) b = -1;
                pi.push_back(a);
                ni.push_back(b);
            }
            if (!valid || pi.size() < 3) continue;

            // split polygon into triangles (fan)
            for (size_t i = 1; i + 1 < pi.size(); i++)
            {
                int idx[3] = { 0, (int)i, (int)i + 1 };

                const float* p0 = &P[pi[idx[0]] * 3];
                const float* p1 = &P[pi[idx[1]] * 3];
                const float* p2 = &P[pi[idx[2]] * 3];
                float e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
                float e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
                float fn[3] = { e1[1] * e2[2] - e1[2] * e2[1],
                                e1[2] * e2[0] - e1[0] * e2[2],
                                e1[0] * e2[1] - e1[1] * e2[0] };
                float len = std::sqrt(fn[0] * fn[0] + fn[1] * fn[1] + fn[2] * fn[2]);
                if (len > 1e-12f) { fn[0] /= len; fn[1] /= len; fn[2] /= len; }
                else { fn[0] = 0.0f; fn[1] = 1.0f; fn[2] = 0.0f; }

                for (int k = 0; k < 3; k++)
                {
                    const float* p = &P[pi[idx[k]] * 3];
                    out.data.push_back(p[0]); out.data.push_back(p[1]); out.data.push_back(p[2]);
                    int nIdx = ni[idx[k]];
                    if (nIdx >= 0)
                    {
                        out.data.push_back(N[nIdx * 3]); out.data.push_back(N[nIdx * 3 + 1]); out.data.push_back(N[nIdx * 3 + 2]);
                    }
                    else
                    {
                        out.data.push_back(fn[0]); out.data.push_back(fn[1]); out.data.push_back(fn[2]);
                    }
                    cur.count++;
                }
            }
        }
    }
    if (cur.count > 0) out.parts.push_back(cur);
    return !out.parts.empty();
}
