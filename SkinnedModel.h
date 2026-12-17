// =====================================================================
//  SkinnedModel.h  -  textured character with a skeleton + animation clips
//
//  Needs two libraries (install with vcpkg):   assimp   and   stb
//
//  Files it looks for (see Renderer::loadCharacter):
//     models/character.fbx   the soldier (mesh + skeleton + textures)
//     models/idle.fbx  walk.fbx  shoot.fbx  melee.fbx  death.fbx
//                            animation clips (Mixamo "Without Skin" is fine)
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <fstream>
#include <cmath>
#include <cstddef>

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "FileUtil.h"

// The animated character needs the libraries "assimp" and "stb".
// If they are not installed the game still builds (the animated part is just switched off).
#ifndef HAS_SKINNED
  #if defined(__has_include)
    #if __has_include(<assimp/Importer.hpp>) && __has_include(<stb_image.h>)
      #define HAS_SKINNED 1
    #endif
  #endif
#endif
#ifndef HAS_SKINNED
  #define HAS_SKINNED 0
#endif

#if HAS_SKINNED
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/config.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

const int MAX_BONES = 100;

enum ClipId { CLIP_IDLE = 0, CLIP_WALK, CLIP_SHOOT, CLIP_MELEE, CLIP_DEATH, CLIP_COUNT };

struct SkinVertex
{
    float pos[3];
    float nrm[3];
    float uv[2];
    int   bone[4];
    float weight[4];
};

struct SkinMesh
{
    unsigned int vao = 0, vbo = 0, ebo = 0;
    int indexCount = 0;
    unsigned int texture = 0;
    bool hasTexture = false;
    float color[3] = { 0.8f, 0.8f, 0.8f };
    std::vector<SkinVertex> cpu;     // kept only until the model is normalized
};

struct SkelNode
{
    std::string name;
    int parent = -1;
    glm::mat4 local;
    glm::vec3 t;
    glm::quat r;
    glm::vec3 s;
    bool isBone = false;
};

struct KeyV { float time; glm::vec3 v; };
struct KeyQ { float time; glm::quat q; };

struct Channel
{
    int node = -1;
    std::vector<KeyV> pos;
    std::vector<KeyQ> rot;
};

struct Clip
{
    bool has = false;
    std::string name;
    float duration = 0.0f;
    std::vector<Channel> channels;
    std::vector<int> channelOfNode;   // node index -> channel index (or -1)
};

inline glm::mat4 aiToGlm(const aiMatrix4x4& m)
{
    return glm::mat4(m.a1, m.b1, m.c1, m.d1,
                     m.a2, m.b2, m.c2, m.d2,
                     m.a3, m.b3, m.c3, m.d3,
                     m.a4, m.b4, m.c4, m.d4);
}
inline glm::vec3 aiToGlm(const aiVector3D& v) { return glm::vec3(v.x, v.y, v.z); }
inline glm::quat aiToGlm(const aiQuaternion& q) { return glm::quat(q.w, q.x, q.y, q.z); }

inline void decomposeTRS(const glm::mat4& m, glm::vec3& t, glm::quat& r, glm::vec3& s)
{
    t = glm::vec3(m[3][0], m[3][1], m[3][2]);
    glm::vec3 c0(m[0][0], m[0][1], m[0][2]);
    glm::vec3 c1(m[1][0], m[1][1], m[1][2]);
    glm::vec3 c2(m[2][0], m[2][1], m[2][2]);
    s = glm::vec3(glm::length(c0), glm::length(c1), glm::length(c2));
    if (s.x < 1e-8f) s.x = 1.0f;
    if (s.y < 1e-8f) s.y = 1.0f;
    if (s.z < 1e-8f) s.z = 1.0f;
    glm::mat3 rot(c0 / s.x, c1 / s.y, c2 / s.z);
    r = glm::quat_cast(rot);
}

inline std::string lowerCase(std::string s)
{
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = (char)(s[i] - 'A' + 'a');
    return s;
}

inline bool endsWith(const std::string& s, const std::string& suffix)
{
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline std::string folderOf(const std::string& path)
{
    size_t p = path.find_last_of("/\\");
    return (p == std::string::npos) ? std::string("") : path.substr(0, p + 1);
}

inline std::string fileNameOf(const std::string& path)
{
    size_t p = path.find_last_of("/\\");
    return (p == std::string::npos) ? path : path.substr(p + 1);
}

inline bool fileExists(const std::string& path)
{
    std::ifstream f(path.c_str());
    return f.good();
}

class SkinnedModel
{
public:
    bool loaded = false;
    std::vector<SkinMesh> meshes;
    std::vector<SkelNode> nodes;
    std::map<std::string, int> nodeIndex;
    std::vector<glm::mat4> boneOffset;
    std::vector<int> boneNode;
    std::map<std::string, int> boneIndex;
    glm::mat4 normalize;        // moves the model so feet are on the ground, 1.4 tall, centered
    int rootBone = -1;          // node index of the root bone (hips)
    int rightHandNode = -1;     // used to put a rifle in the soldier's hands
    int leftHandNode = -1;
    float rootAncestorScale = 1.0f;
    glm::vec3 rootUp = glm::vec3(0.0f, 1.0f, 0.0f);   // "up" in the hip bone's own space
    Clip clips[CLIP_COUNT];

    // ------------------------------------------------------------------
    bool load(const std::string& path)
    {
        if (!fileExists(path)) return false;

        stbi_set_flip_vertically_on_load(1);

        Assimp::Importer importer;
        importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
        const aiScene* scene = importer.ReadFile(path.c_str(),
            aiProcess_Triangulate | aiProcess_GenSmoothNormals |
            aiProcess_LimitBoneWeights | aiProcess_JoinIdenticalVertices);

        if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
        {
            std::cout << "Could not read " << path << ": " << importer.GetErrorString() << std::endl;
            return false;
        }

        folder = folderOf(path);
        stem = fileNameOf(path);
        size_t dot = stem.find_last_of('.');
        if (dot != std::string::npos) stem = stem.substr(0, dot);

        nodes.clear(); nodeIndex.clear();
        meshes.clear(); boneOffset.clear(); boneNode.clear(); boneIndex.clear();

        flattenNodes(scene->mRootNode, -1);

        rightHandNode = leftHandNode = -1;
        for (size_t i = 0; i < nodes.size(); i++)
        {
            std::string n = lowerCase(nodes[i].name);
            if (rightHandNode < 0 && (endsWith(n, "righthand") || endsWith(n, "right_hand") || endsWith(n, "hand_r") ||
                                      endsWith(n, "hand.r") || endsWith(n, "r_hand") || endsWith(n, "hand_right")))
                rightHandNode = (int)i;
            if (leftHandNode < 0 && (endsWith(n, "lefthand") || endsWith(n, "left_hand") || endsWith(n, "hand_l") ||
                                     endsWith(n, "hand.l") || endsWith(n, "l_hand") || endsWith(n, "hand_left")))
                leftHandNode = (int)i;
        }

        processNode(scene, scene->mRootNode, glm::mat4(1.0f));

        // connect bones to skeleton nodes
        for (std::map<std::string, int>::iterator it = boneIndex.begin(); it != boneIndex.end(); ++it)
        {
            std::map<std::string, int>::iterator n = nodeIndex.find(it->first);
            if (n != nodeIndex.end())
            {
                boneNode[it->second] = n->second;
                nodes[n->second].isBone = true;
            }
            else
                std::cout << "Warning: bone '" << it->first << "' has no skeleton node" << std::endl;
        }

        // root bone = first bone whose parent is not a bone
        rootBone = -1;
        for (size_t i = 0; i < nodes.size(); i++)
        {
            if (nodes[i].isBone && (nodes[i].parent < 0 || !nodes[nodes[i].parent].isBone))
            {
                rootBone = (int)i;
                break;
            }
        }
        rootAncestorScale = 1.0f;
        if (rootBone >= 0)
            for (int p = nodes[rootBone].parent; p >= 0; p = nodes[p].parent)
                rootAncestorScale *= nodes[p].s.x;

        rootUp = glm::vec3(0.0f, 1.0f, 0.0f);
        if (rootBone >= 0 && nodes[rootBone].parent >= 0)
        {
            std::vector<glm::mat4> g(nodes.size());
            for (size_t i = 0; i < nodes.size(); i++)
                g[i] = (nodes[i].parent >= 0) ? g[nodes[i].parent] * nodes[i].local : nodes[i].local;
            glm::mat3 pm(g[nodes[rootBone].parent]);
            rootUp = glm::normalize(glm::inverse(pm) * glm::vec3(0.0f, 1.0f, 0.0f));
        }

        if ((int)boneOffset.size() > MAX_BONES)
            std::cout << "Warning: model has " << boneOffset.size() << " bones, only " << MAX_BONES << " are used" << std::endl;

        computeNormalization();
        loaded = true;

        // animations stored inside the model file itself (e.g. glTF / FBX with several clips)
        addAnimationsFromScene(scene);

        std::cout << "Loaded character " << path << ": " << meshes.size() << " meshes, "
                  << boneOffset.size() << " bones" << std::endl;
        return true;
    }

    // Loads a whole folder: the character file plus animation files, recognised by their NAMES
    // (idle / walk / shoot-fire-firing / melee-punch-attack / death-dying).
    bool loadFolder(const std::string& folder)
    {
        std::vector<std::string> files, dirs;
        listDir(folder, files, dirs);

        struct Item { std::string name; int slot; };
        std::vector<Item> items;
        for (size_t i = 0; i < files.size(); i++)
        {
            std::string low = lowerCase(files[i]);
            size_t dot = low.find_last_of('.');
            if (dot == std::string::npos) continue;
            std::string ext = low.substr(dot);
            if (ext != ".fbx" && ext != ".glb" && ext != ".gltf" && ext != ".dae") continue;
            Item it;
            it.name = files[i];
            it.slot = guessSlot(files[i].substr(0, dot));
            items.push_back(it);
        }
        if (items.empty()) return false;

        // the character = the biggest file that is not clearly an animation
        int pick = -1;
        long bestSize = -1;
        for (size_t i = 0; i < items.size(); i++)
        {
            if (items[i].slot >= 0) continue;
            long sz = fileSizeBytes(folder + "/" + items[i].name);
            if (sz > bestSize) { bestSize = sz; pick = (int)i; }
        }
        if (pick < 0)   // every file looks like an animation (downloaded "with skin"): use the idle one
        {
            for (size_t i = 0; i < items.size(); i++) if (items[i].slot == CLIP_IDLE) { pick = (int)i; break; }
            if (pick < 0) pick = 0;
        }

        bool ok = load(folder + "/" + items[pick].name);
        for (size_t i = 0; i < items.size() && !ok; i++)
            if ((int)i != pick && load(folder + "/" + items[i].name)) { pick = (int)i; ok = true; }
        if (!ok) return false;

        static const char* slotNames[CLIP_COUNT] = { "idle", "walk", "shoot", "melee", "death" };
        for (size_t i = 0; i < items.size(); i++)
        {
            int sl = items[i].slot;
            if (sl < 0 || clips[sl].has) continue;
            if (addClipFile(sl, folder + "/" + items[i].name))
                std::cout << "  " << items[i].name << "  ->  " << slotNames[sl] << std::endl;
        }
        for (int sl = 0; sl < CLIP_COUNT; sl++)
            if (!clips[sl].has)
                std::cout << "  (no '" << slotNames[sl] << "' animation found in " << folder << ")" << std::endl;
        return true;
    }

    // Loads the first animation of another file (the skeleton names must match the character)
    bool addClipFile(int slot, const std::string& path)
    {
        if (!loaded || !fileExists(path)) return false;

        Assimp::Importer importer;
        importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
        const aiScene* scene = importer.ReadFile(path.c_str(), 0);
        if (!scene || scene->mNumAnimations == 0)
        {
            std::cout << "No animation found in " << path << std::endl;
            return false;
        }
        addAnimation(slot, scene, scene->mAnimations[0]);
        std::cout << "Loaded animation " << path << " (" << clips[slot].duration << " s, "
                  << clips[slot].channels.size() << " bone tracks)" << std::endl;
        return true;
    }

    // Computes the final bone matrices for a clip at a time. slot < 0 or missing clip = bind pose.
    // handR / handL (optional) receive the hand positions of the posed skeleton (model space, before normalize)
    void pose(int slot, float time, bool loop, std::vector<glm::mat4>& out,
              glm::vec3* handR = NULL, glm::vec3* handL = NULL) const
    {
        poseBlend(slot, time, loop, -1, 0.0f, false, 0.0f, out, handR, handL);
    }

    // Smoothly mixes two animations: weightB 0 = only A, 1 = only B (used for smooth transitions).
    void poseBlend(int slotA, float timeA, bool loopA, int slotB, float timeB, bool loopB,
                   float weightB, std::vector<glm::mat4>& out,
                   glm::vec3* handR = NULL, glm::vec3* handL = NULL) const
    {
        const Clip* ca = clipPtr(slotA);
        const Clip* cb = clipPtr(slotB);
        float ta = clipLocalTime(ca, timeA, loopA);
        float tb = clipLocalTime(cb, timeB, loopB);
        if (weightB < 0.0f) weightB = 0.0f;
        if (weightB > 1.0f) weightB = 1.0f;

        std::vector<glm::mat4> global(nodes.size());
        for (size_t i = 0; i < nodes.size(); i++)
        {
            int cha = (ca && i < ca->channelOfNode.size()) ? ca->channelOfNode[i] : -1;
            int chb = (cb && i < cb->channelOfNode.size()) ? cb->channelOfNode[i] : -1;

            glm::mat4 local = nodes[i].local;
            if (cha >= 0 || chb >= 0)
            {
                glm::vec3 pa = nodes[i].t, pb = nodes[i].t;
                glm::quat qa = nodes[i].r, qb = nodes[i].r;
                if (cha >= 0)
                {
                    const Channel& ch = ca->channels[cha];
                    if (!ch.pos.empty()) pa = samplePos(ch.pos, ta);
                    if (!ch.rot.empty()) qa = sampleRot(ch.rot, ta);
                }
                if (chb >= 0)
                {
                    const Channel& ch = cb->channels[chb];
                    if (!ch.pos.empty()) pb = samplePos(ch.pos, tb);
                    if (!ch.rot.empty()) qb = sampleRot(ch.rot, tb);
                }
                glm::vec3 p = pa * (1.0f - weightB) + pb * weightB;
                glm::quat q = qa;
                if (weightB >= 1.0f) q = qb;
                else if (weightB > 0.0f) q = glm::normalize(glm::slerp(qa, qb, weightB));
                local = glm::translate(glm::mat4(1.0f), p) * glm::mat4_cast(q) *
                        glm::scale(glm::mat4(1.0f), nodes[i].s);
            }
            global[i] = (nodes[i].parent >= 0) ? global[nodes[i].parent] * local : local;
        }

        if (handR != NULL && rightHandNode >= 0)
            *handR = glm::vec3(global[rightHandNode][3][0], global[rightHandNode][3][1], global[rightHandNode][3][2]);
        if (handL != NULL && leftHandNode >= 0)
            *handL = glm::vec3(global[leftHandNode][3][0], global[leftHandNode][3][1], global[leftHandNode][3][2]);

        out.assign(boneOffset.size(), glm::mat4(1.0f));
        for (size_t b = 0; b < boneOffset.size(); b++)
            if (boneNode[b] >= 0)
                out[b] = global[boneNode[b]] * boneOffset[b];
    }

    void draw(int hasTexLoc, int baseColorLoc) const
    {
        for (size_t i = 0; i < meshes.size(); i++)
        {
            const SkinMesh& m = meshes[i];
            glUniform1i(hasTexLoc, m.hasTexture ? 1 : 0);
            glUniform3fv(baseColorLoc, 1, m.color);
            if (m.hasTexture)
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m.texture);
            }
            glBindVertexArray(m.vao);
            glDrawElements(GL_TRIANGLES, m.indexCount, GL_UNSIGNED_INT, 0);
        }
        glBindVertexArray(0);
    }

    void destroy()
    {
        for (size_t i = 0; i < meshes.size(); i++)
        {
            if (meshes[i].vao) glDeleteVertexArrays(1, &meshes[i].vao);
            if (meshes[i].vbo) glDeleteBuffers(1, &meshes[i].vbo);
            if (meshes[i].ebo) glDeleteBuffers(1, &meshes[i].ebo);
        }
        for (std::map<std::string, unsigned int>::iterator it = texCache.begin(); it != texCache.end(); ++it)
            glDeleteTextures(1, &it->second);
        meshes.clear();
        texCache.clear();
        loaded = false;
    }

private:
    std::string folder, stem;
    std::map<std::string, unsigned int> texCache;

    const Clip* clipPtr(int slot) const
    {
        return (slot >= 0 && slot < CLIP_COUNT && clips[slot].has) ? &clips[slot] : NULL;
    }

    static float clipLocalTime(const Clip* clip, float time, bool loop)
    {
        if (!clip || clip->duration <= 1e-5f) return 0.0f;
        float t;
        if (loop)
        {
            t = std::fmod(time, clip->duration);
            if (t < 0.0f) t += clip->duration;
        }
        else
            t = (time < clip->duration) ? time : clip->duration;
        return (t < 0.0f) ? 0.0f : t;
    }

    // ---------------- skeleton ----------------
    void flattenNodes(const aiNode* n, int parent)
    {
        SkelNode sn;
        sn.name = n->mName.C_Str();
        sn.parent = parent;
        sn.local = aiToGlm(n->mTransformation);
        decomposeTRS(sn.local, sn.t, sn.r, sn.s);
        int idx = (int)nodes.size();
        nodes.push_back(sn);
        if (nodeIndex.find(sn.name) == nodeIndex.end()) nodeIndex[sn.name] = idx;
        for (unsigned int i = 0; i < n->mNumChildren; i++)
            flattenNodes(n->mChildren[i], idx);
    }

    void processNode(const aiScene* scene, const aiNode* n, const glm::mat4& parentGlobal)
    {
        glm::mat4 global = parentGlobal * aiToGlm(n->mTransformation);
        for (unsigned int i = 0; i < n->mNumMeshes; i++)
            processMesh(scene, scene->mMeshes[n->mMeshes[i]], global);
        for (unsigned int i = 0; i < n->mNumChildren; i++)
            processNode(scene, n->mChildren[i], global);
    }

    // ---------------- meshes ----------------
    void processMesh(const aiScene* scene, const aiMesh* mesh, const glm::mat4& nodeGlobal)
    {
        SkinMesh sm;
        bool skinned = mesh->mNumBones > 0;
        glm::mat3 nrmMat(nodeGlobal);

        sm.cpu.resize(mesh->mNumVertices);
        for (unsigned int i = 0; i < mesh->mNumVertices; i++)
        {
            SkinVertex& v = sm.cpu[i];
            glm::vec3 p = aiToGlm(mesh->mVertices[i]);
            glm::vec3 n = mesh->HasNormals() ? aiToGlm(mesh->mNormals[i]) : glm::vec3(0.0f, 1.0f, 0.0f);
            if (!skinned)   // props without bones are placed by their node transform
            {
                p = glm::vec3(nodeGlobal * glm::vec4(p, 1.0f));
                n = glm::normalize(nrmMat * n);
            }
            v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
            v.nrm[0] = n.x; v.nrm[1] = n.y; v.nrm[2] = n.z;
            if (mesh->HasTextureCoords(0))
            {
                v.uv[0] = mesh->mTextureCoords[0][i].x;
                v.uv[1] = mesh->mTextureCoords[0][i].y;
            }
            else
                v.uv[0] = v.uv[1] = 0.0f;
            for (int k = 0; k < 4; k++) { v.bone[k] = 0; v.weight[k] = 0.0f; }
        }

        for (unsigned int b = 0; b < mesh->mNumBones; b++)
        {
            const aiBone* bone = mesh->mBones[b];
            std::string name = bone->mName.C_Str();
            int bi;
            std::map<std::string, int>::iterator it = boneIndex.find(name);
            if (it == boneIndex.end())
            {
                bi = (int)boneOffset.size();
                boneIndex[name] = bi;
                boneOffset.push_back(aiToGlm(bone->mOffsetMatrix));
                boneNode.push_back(-1);
            }
            else
                bi = it->second;

            for (unsigned int w = 0; w < bone->mNumWeights; w++)
            {
                unsigned int vid = bone->mWeights[w].mVertexId;
                float wt = bone->mWeights[w].mWeight;
                if (vid >= sm.cpu.size() || wt <= 0.0f) continue;
                SkinVertex& v = sm.cpu[vid];
                for (int k = 0; k < 4; k++)
                {
                    if (v.weight[k] == 0.0f) { v.bone[k] = bi; v.weight[k] = wt; break; }
                }
            }
        }

        std::vector<unsigned int> indices;
        for (unsigned int f = 0; f < mesh->mNumFaces; f++)
        {
            const aiFace& face = mesh->mFaces[f];
            if (face.mNumIndices != 3) continue;
            indices.push_back(face.mIndices[0]);
            indices.push_back(face.mIndices[1]);
            indices.push_back(face.mIndices[2]);
        }
        sm.indexCount = (int)indices.size();

        // material: texture or plain color
        if (mesh->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
            aiColor4D c(0.8f, 0.8f, 0.8f, 1.0f);
            if (mat->Get(AI_MATKEY_COLOR_DIFFUSE, c) == AI_SUCCESS)
            {
                sm.color[0] = c.r; sm.color[1] = c.g; sm.color[2] = c.b;
            }
            sm.texture = loadMaterialTexture(scene, mat);
            sm.hasTexture = (sm.texture != 0);
        }

        // upload
        glGenVertexArrays(1, &sm.vao);
        glGenBuffers(1, &sm.vbo);
        glGenBuffers(1, &sm.ebo);
        glBindVertexArray(sm.vao);
        glBindBuffer(GL_ARRAY_BUFFER, sm.vbo);
        glBufferData(GL_ARRAY_BUFFER, sm.cpu.size() * sizeof(SkinVertex), sm.cpu.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sm.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        const int stride = (int)sizeof(SkinVertex);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SkinVertex, pos));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SkinVertex, nrm));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SkinVertex, uv));
        glEnableVertexAttribArray(2);
        glVertexAttribIPointer(3, 4, GL_INT, stride, (void*)offsetof(SkinVertex, bone));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(SkinVertex, weight));
        glEnableVertexAttribArray(4);
        glBindVertexArray(0);

        meshes.push_back(sm);
    }

    // ---------------- textures ----------------
    unsigned int uploadTexture(unsigned char* data, int w, int h)
    {
        unsigned int tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        return tex;
    }

    unsigned int loadTextureFile(const std::string& path)
    {
        std::map<std::string, unsigned int>::iterator it = texCache.find(path);
        if (it != texCache.end()) return it->second;

        int w, h, ch;
        unsigned char* data = stbi_load(path.c_str(), &w, &h, &ch, 4);
        if (!data) return 0;
        unsigned int tex = uploadTexture(data, w, h);
        stbi_image_free(data);
        texCache[path] = tex;
        std::cout << "  texture " << path << " (" << w << "x" << h << ")" << std::endl;
        return tex;
    }

    unsigned int loadMaterialTexture(const aiScene* scene, const aiMaterial* mat)
    {
        aiTextureType type = aiTextureType_DIFFUSE;
        if (mat->GetTextureCount(type) == 0) type = aiTextureType_BASE_COLOR;
        if (mat->GetTextureCount(type) == 0) return 0;

        aiString str;
        if (mat->GetTexture(type, 0, &str) != AI_SUCCESS) return 0;
        std::string p = str.C_Str();

        // texture stored inside the model file
        const aiTexture* emb = scene->GetEmbeddedTexture(p.c_str());
        if (emb && emb->mHeight == 0)
        {
            std::string key = "embedded:" + p;
            std::map<std::string, unsigned int>::iterator it = texCache.find(key);
            if (it != texCache.end()) return it->second;
            int w, h, ch;
            unsigned char* data = stbi_load_from_memory((const unsigned char*)emb->pcData, (int)emb->mWidth, &w, &h, &ch, 4);
            if (!data) return 0;
            unsigned int tex = uploadTexture(data, w, h);
            stbi_image_free(data);
            texCache[key] = tex;
            std::cout << "  embedded texture " << p << " (" << w << "x" << h << ")" << std::endl;
            return tex;
        }

        // texture is a separate image file: try a few likely places
        for (size_t i = 0; i < p.size(); i++) if (p[i] == '\\') p[i] = '/';
        std::string base = fileNameOf(p);
        std::vector<std::string> tries;
        tries.push_back(folder + p);
        tries.push_back(folder + base);
        tries.push_back(folder + "textures/" + base);
        tries.push_back(folder + "Textures/" + base);
        tries.push_back(folder + stem + ".fbm/" + base);
        for (size_t i = 0; i < tries.size(); i++)
        {
            unsigned int tex = loadTextureFile(tries[i]);
            if (tex) return tex;
        }
        std::cout << "  texture not found: " << p << " (put the image next to the model or in a 'textures' folder)" << std::endl;
        return 0;
    }

    // ---------------- normalization ----------------
    void computeNormalization()
    {
        std::vector<glm::mat4> bones;
        pose(-1, 0.0f, false, bones);

        float mn[3] = { 1e30f, 1e30f, 1e30f };
        float mx[3] = { -1e30f, -1e30f, -1e30f };
        for (size_t m = 0; m < meshes.size(); m++)
        {
            for (size_t i = 0; i < meshes[m].cpu.size(); i++)
            {
                const SkinVertex& v = meshes[m].cpu[i];
                float total = v.weight[0] + v.weight[1] + v.weight[2] + v.weight[3];
                glm::mat4 skin(1.0f);
                if (total > 0.001f && !bones.empty())
                {
                    skin = glm::mat4(0.0f);
                    for (int k = 0; k < 4; k++)
                        if (v.weight[k] > 0.0f && v.bone[k] < (int)bones.size())
                            skin += bones[v.bone[k]] * v.weight[k];
                }
                glm::vec4 p = skin * glm::vec4(v.pos[0], v.pos[1], v.pos[2], 1.0f);
                if (p.x < mn[0]) mn[0] = p.x;
                if (p.x > mx[0]) mx[0] = p.x;
                if (p.y < mn[1]) mn[1] = p.y;
                if (p.y > mx[1]) mx[1] = p.y;
                if (p.z < mn[2]) mn[2] = p.z;
                if (p.z > mx[2]) mx[2] = p.z;
            }
            std::vector<SkinVertex>().swap(meshes[m].cpu);    // not needed any more
        }

        float height = mx[1] - mn[1];
        if (height < 1e-6f) { normalize = glm::mat4(1.0f); return; }
        float s = 1.4f / height;
        float cx = (mn[0] + mx[0]) * 0.5f;
        float cz = (mn[2] + mx[2]) * 0.5f;
        normalize = glm::scale(glm::mat4(1.0f), glm::vec3(s)) *
                    glm::translate(glm::mat4(1.0f), glm::vec3(-cx, -mn[1], -cz));
    }

    // ---------------- animation clips ----------------
    static float ancestorScale(const aiNode* n)
    {
        float f = 1.0f;
        for (const aiNode* p = n->mParent; p != NULL; p = p->mParent)
        {
            aiVector3D s, pos;
            aiQuaternion q;
            p->mTransformation.Decompose(s, q, pos);
            f *= s.x;
        }
        return f;
    }

    void addAnimation(int slot, const aiScene* scene, const aiAnimation* a)
    {
        Clip& c = clips[slot];
        c = Clip();
        c.has = true;
        c.name = a->mName.C_Str();
        double tps = (a->mTicksPerSecond > 0.0) ? a->mTicksPerSecond : 25.0;
        c.duration = (float)(a->mDuration / tps);
        c.channelOfNode.assign(nodes.size(), -1);

        // the clip file may use different units than the character file: rescale the hip movement
        float ratio = 1.0f;
        if (rootBone >= 0)
        {
            const aiNode* rn = scene->mRootNode->FindNode(nodes[rootBone].name.c_str());
            if (rn && rootAncestorScale > 1e-8f) ratio = ancestorScale(rn) / rootAncestorScale;
        }

        for (unsigned int i = 0; i < a->mNumChannels; i++)
        {
            const aiNodeAnim* ch = a->mChannels[i];
            std::map<std::string, int>::iterator it = nodeIndex.find(ch->mNodeName.C_Str());
            if (it == nodeIndex.end()) continue;

            Channel chn;
            chn.node = it->second;
            for (unsigned int k = 0; k < ch->mNumRotationKeys; k++)
            {
                KeyQ key;
                key.time = (float)(ch->mRotationKeys[k].mTime / tps);
                key.q = aiToGlm(ch->mRotationKeys[k].mValue);
                chn.rot.push_back(key);
            }
            if (chn.node == rootBone)     // only the hips move; other bones keep their bone length
            {
                for (unsigned int k = 0; k < ch->mNumPositionKeys; k++)
                {
                    KeyV key;
                    key.time = (float)(ch->mPositionKeys[k].mTime / tps);
                    key.v = aiToGlm(ch->mPositionKeys[k].mValue) * ratio;
                    chn.pos.push_back(key);
                }
                if (chn.pos.size() > 1)   // keep the soldier on its square: drop sideways movement, keep up/down
                {
                    glm::vec3 k0 = chn.pos[0].v;
                    for (size_t k = 0; k < chn.pos.size(); k++)
                    {
                        glm::vec3 d = chn.pos[k].v - k0;
                        chn.pos[k].v = k0 + rootUp * glm::dot(d, rootUp);
                    }
                }
            }
            c.channelOfNode[chn.node] = (int)c.channels.size();
            c.channels.push_back(chn);
        }
    }

    static int guessSlot(const std::string& rawName)
    {
        std::string n = lowerCase(rawName);
        if (n.find("death") != std::string::npos || n.find("dying") != std::string::npos ||
            n.find("die") != std::string::npos || n.find("dead") != std::string::npos) return CLIP_DEATH;
        if (n.find("idle") != std::string::npos) return CLIP_IDLE;
        if (n.find("walk") != std::string::npos || n.find("run") != std::string::npos) return CLIP_WALK;
        if (n.find("melee") != std::string::npos || n.find("punch") != std::string::npos ||
            n.find("kick") != std::string::npos || n.find("attack") != std::string::npos ||
            n.find("slash") != std::string::npos) return CLIP_MELEE;
        if (n.find("shoot") != std::string::npos || n.find("fire") != std::string::npos ||
            n.find("firing") != std::string::npos || n.find("shot") != std::string::npos ||
            n.find("rifle") != std::string::npos) return CLIP_SHOOT;
        return -1;
    }

    void addAnimationsFromScene(const aiScene* scene)
    {
        for (unsigned int i = 0; i < scene->mNumAnimations; i++)
        {
            int slot = guessSlot(scene->mAnimations[i]->mName.C_Str());
            if (slot >= 0 && !clips[slot].has)
            {
                addAnimation(slot, scene, scene->mAnimations[i]);
                std::cout << "Found animation '" << clips[slot].name << "' inside the character file" << std::endl;
            }
        }
    }

    static glm::vec3 samplePos(const std::vector<KeyV>& k, float t)
    {
        if (k.size() == 1 || t <= k.front().time) return k.front().v;
        if (t >= k.back().time) return k.back().v;
        size_t i = 0;
        while (i + 2 < k.size() && k[i + 1].time <= t) i++;
        float span = k[i + 1].time - k[i].time;
        float f = (span > 1e-9f) ? (t - k[i].time) / span : 0.0f;
        return k[i].v * (1.0f - f) + k[i + 1].v * f;
    }

    static glm::quat sampleRot(const std::vector<KeyQ>& k, float t)
    {
        if (k.size() == 1 || t <= k.front().time) return k.front().q;
        if (t >= k.back().time) return k.back().q;
        size_t i = 0;
        while (i + 2 < k.size() && k[i + 1].time <= t) i++;
        float span = k[i + 1].time - k[i].time;
        float f = (span > 1e-9f) ? (t - k[i].time) / span : 0.0f;
        return glm::normalize(glm::slerp(k[i].q, k[i + 1].q, f));
    }
};

#else  // ------------- assimp / stb not installed: harmless do-nothing version -------------

const int MAX_BONES = 100;

enum ClipId { CLIP_IDLE = 0, CLIP_WALK, CLIP_SHOOT, CLIP_MELEE, CLIP_DEATH, CLIP_COUNT };

struct Clip
{
    bool has = false;
    float duration = 0.0f;
};

class SkinnedModel
{
public:
    bool loaded = false;
    glm::mat4 normalize;
    Clip clips[CLIP_COUNT];
    int rightHandNode = -1;
    int leftHandNode = -1;

    bool loadFolder(const std::string&) { return false; }
    void pose(int, float, bool, std::vector<glm::mat4>&, glm::vec3* = NULL, glm::vec3* = NULL) const {}
    void poseBlend(int, float, bool, int, float, bool, float, std::vector<glm::mat4>&, glm::vec3* = NULL, glm::vec3* = NULL) const {}
    void draw(int, int) const {}
    void destroy() {}
};

#endif
