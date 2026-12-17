// =====================================================================
//  ModelLoader.h  -  puts a loaded .obj on the graphics card.
//  Every model is automatically: centered on its square, feet on the
//  ground, and scaled to the same height as the block soldiers (1.4).
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <cctype>

#include <glad/glad.h>
#include "ObjLoader.h"

struct ModelPart
{
    int first;
    int count;
    bool hasColor;
    bool isTeam;        // material name contains "team" -> painted in the army color
    float color[3];
};

class Model
{
public:
    bool loaded = false;
    bool hasTeamMaterial = false;
    std::vector<ModelPart> parts;
    unsigned int vao = 0, vbo = 0;

    bool load(const std::string& path, bool zUp)
    {
        if (!loadObj(path, raw)) return false;
        loaded = true;

        hasTeamMaterial = false;
        parts.clear();
        for (size_t i = 0; i < raw.parts.size(); i++)
        {
            ModelPart mp;
            mp.first = raw.parts[i].first;
            mp.count = raw.parts[i].count;
            mp.hasColor = raw.parts[i].hasColor;
            mp.color[0] = raw.parts[i].color[0];
            mp.color[1] = raw.parts[i].color[1];
            mp.color[2] = raw.parts[i].color[2];

            std::string name = raw.parts[i].material;
            for (size_t k = 0; k < name.size(); k++)
                name[k] = (char)std::tolower((unsigned char)name[k]);
            mp.isTeam = (name.find("team") != std::string::npos);
            if (mp.isTeam) hasTeamMaterial = true;
            parts.push_back(mp);
        }

        build(zUp);
        std::cout << "Loaded model " << path << "  (" << raw.data.size() / 18 << " triangles, "
                  << raw.parts.size() << " materials)" << std::endl;
        return true;
    }

    // (Re)builds the GPU buffer. zUp = the model was made with Z pointing up (Blender default export is Y-up).
    void build(bool zUp)
    {
        if (!loaded) return;

        std::vector<float> d = raw.data;
        size_t n = d.size() / 6;

        if (zUp)
        {
            for (size_t i = 0; i < n; i++)
            {
                float y = d[i * 6 + 1], z = d[i * 6 + 2];
                d[i * 6 + 1] = z;  d[i * 6 + 2] = -y;                 // position
                float ny = d[i * 6 + 4], nz = d[i * 6 + 5];
                d[i * 6 + 4] = nz; d[i * 6 + 5] = -ny;                // normal
            }
        }

        float mn[3] = { 1e30f, 1e30f, 1e30f };
        float mx[3] = { -1e30f, -1e30f, -1e30f };
        for (size_t i = 0; i < n; i++)
            for (int k = 0; k < 3; k++)
            {
                float v = d[i * 6 + k];
                if (v < mn[k]) mn[k] = v;
                if (v > mx[k]) mx[k] = v;
            }

        float height = mx[1] - mn[1];
        if (height < 1e-6f) height = 1.0f;
        float s = 1.4f / height;
        float cx = (mn[0] + mx[0]) * 0.5f;
        float cz = (mn[2] + mx[2]) * 0.5f;

        for (size_t i = 0; i < n; i++)
        {
            d[i * 6 + 0] = (d[i * 6 + 0] - cx) * s;
            d[i * 6 + 1] = (d[i * 6 + 1] - mn[1]) * s;
            d[i * 6 + 2] = (d[i * 6 + 2] - cz) * s;
        }

        destroy();
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, d.size() * sizeof(float), d.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    void destroy()
    {
        if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
        if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    }

private:
    ObjMesh raw;
};
