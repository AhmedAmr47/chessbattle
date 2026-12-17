// =====================================================================
//  Renderer.h  -  everything that talks to OpenGL drawing:
//  shaders, the cube mesh, boxes, block soldiers, .obj models and the
//  textured + animated skeleton character.
// =====================================================================
#pragma once
#include "FileUtil.h"      // must come before glad

#include <iostream>
#include <string>
#include <vector>

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "ChessLogic.h"
#include "ModelLoader.h"
#include "SkinnedModel.h"

typedef glm::vec3 V3;

class Renderer
{
public:
    bool init()
    {
        program = createProgram();

        std::vector<float> cube = makeCube();
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, cube.size() * sizeof(float), cube.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        glUseProgram(program);
        modelLoc = glGetUniformLocation(program, "model");
        viewLoc = glGetUniformLocation(program, "view");
        projLoc = glGetUniformLocation(program, "projection");
        colorLoc = glGetUniformLocation(program, "objectColor");
        emissiveLoc = glGetUniformLocation(program, "emissive");
        camLoc = glGetUniformLocation(program, "camPos");
        blobsLoc = glGetUniformLocation(program, "blobs");
        blobCountLoc = glGetUniformLocation(program, "blobCount");

        // second shader program: skinned (animated) characters with textures
        skinProgram = createProgramFrom(skinVertexSource(), skinFragmentSource());
        if (skinProgram != 0)
        {
            glUseProgram(skinProgram);
            sModelLoc = glGetUniformLocation(skinProgram, "model");
            sViewLoc = glGetUniformLocation(skinProgram, "view");
            sProjLoc = glGetUniformLocation(skinProgram, "projection");
            sBonesLoc = glGetUniformLocation(skinProgram, "bones");
            sTexLoc = glGetUniformLocation(skinProgram, "diffuseTex");
            sHasTexLoc = glGetUniformLocation(skinProgram, "hasTexture");
            sBaseColorLoc = glGetUniformLocation(skinProgram, "baseColor");
            sTeamLoc = glGetUniformLocation(skinProgram, "teamColor");
            sTintLoc = glGetUniformLocation(skinProgram, "teamTint");
            sCamLoc = glGetUniformLocation(skinProgram, "camPos");
            glUseProgram(program);
        }

        glEnable(GL_DEPTH_TEST);
        return program != 0;
    }

    void beginFrame(const glm::mat4& view, const glm::mat4& proj, const V3& camPos)
    {
        glClearColor(0.02f, 0.025f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(program);
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3fv(camLoc, 1, glm::value_ptr(camPos));
        if (skinProgram != 0)
        {
            glUseProgram(skinProgram);
            glUniformMatrix4fv(sViewLoc, 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(sProjLoc, 1, GL_FALSE, glm::value_ptr(proj));
            glUniform3fv(sCamLoc, 1, glm::value_ptr(camPos));
            glUseProgram(program);
        }
        glBindVertexArray(vao);
    }

    // Soft contact shadows: every soldier registers its position while it is drawn,
    // and the board is darkened around those positions on the next frame.
    void addBlob(const V3& p)
    {
        if (blobsNext.size() < 32) blobsNext.push_back(p);
    }

    void commitBlobs()
    {
        blobsNow = blobsNext;
        blobsNext.clear();
        int n = (int)blobsNow.size();
        glUniform1i(blobCountLoc, n);
        if (n > 0) glUniform3fv(blobsLoc, n, glm::value_ptr(blobsNow[0]));
    }

    // The ground, a border around the board, sandbag walls, crates and lamps
    void drawEnvironment()
    {
        glm::mat4 id(1.0f);
        box(id, V3(0.0f, -0.55f, 0.0f), V3(60.0f, 0.2f, 60.0f), V3(0.10f, 0.11f, 0.12f));       // ground
        box(id, V3(0.0f, -0.26f, 0.0f), V3(9.8f, 0.3f, 9.8f), V3(0.30f, 0.19f, 0.09f));         // wooden border

        // sandbag walls on the left, right and far side (the near side stays open for the camera)
        V3 bagA(0.62f, 0.55f, 0.38f), bagB(0.55f, 0.49f, 0.33f);
        for (int i = 0; i < 9; i++)
        {
            float z = -4.4f + i * 1.1f;
            V3 c1 = (i % 2) ? bagA : bagB;
            V3 c2 = (i % 2) ? bagB : bagA;
            box(id, V3(-5.95f, 0.14f, z), V3(0.55f, 0.28f, 1.0f), c1);
            box(id, V3(5.95f, 0.14f, z), V3(0.55f, 0.28f, 1.0f), c2);
            if (i > 0 && i < 8)
            {
                box(id, V3(-5.95f, 0.42f, z - 0.5f), V3(0.55f, 0.28f, 1.0f), c2);
                box(id, V3(5.95f, 0.42f, z - 0.5f), V3(0.55f, 0.28f, 1.0f), c1);
            }
        }
        for (int i = 0; i < 9; i++)
        {
            float x = -4.4f + i * 1.1f;
            V3 c1 = (i % 2) ? bagA : bagB;
            box(id, V3(x, 0.14f, -5.95f), V3(1.0f, 0.28f, 0.55f), c1);
            if (i > 0 && i < 8) box(id, V3(x - 0.5f, 0.42f, -5.95f), V3(1.0f, 0.28f, 0.55f), (i % 2) ? bagB : bagA);
        }

        // crates and barrels
        V3 wood(0.45f, 0.30f, 0.14f), woodDark(0.34f, 0.22f, 0.10f);
        box(id, V3(-7.3f, 0.5f, -6.6f), V3(1.0f, 1.0f, 1.0f), wood);
        box(id, V3(-7.2f, 1.3f, -6.5f), V3(0.7f, 0.6f, 0.7f), woodDark);
        box(id, V3(7.4f, 0.5f, -6.3f), V3(1.0f, 1.0f, 1.0f), woodDark);
        box(id, V3(7.0f, 0.4f, 6.6f), V3(0.6f, 0.8f, 0.6f), V3(0.20f, 0.30f, 0.22f));
        box(id, V3(7.7f, 0.4f, 6.1f), V3(0.6f, 0.8f, 0.6f), V3(0.35f, 0.15f, 0.12f));

        // lamp posts with a warm glow
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
            {
                box(id, V3(sx * 6.9f, 0.8f, sz * 6.9f), V3(0.14f, 1.6f, 0.14f), V3(0.18f, 0.18f, 0.2f));
                box(id, V3(sx * 6.9f, 1.7f, sz * 6.9f), V3(0.34f, 0.24f, 0.34f), V3(1.0f, 0.85f, 0.5f), 1.0f);
            }
    }

    void shutdown()
    {
        for (int t = 0; t < 7; t++) models[t].destroy();
        generic.destroy();
        for (int t = 0; t < 7; t++) characters[t].destroy();
        if (skinProgram) glDeleteProgram(skinProgram);
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteProgram(program);
    }

    // Draws one box. 'parent' is the transform it hangs from, 'offset' and 'size' are in that space.
    void box(const glm::mat4& parent, V3 offset, V3 size, V3 color, float emissive = 0.0f)
    {
        glm::mat4 m = glm::translate(parent, offset);
        m = glm::scale(m, size);
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(m));
        glUniform3fv(colorLoc, 1, glm::value_ptr(color));
        glUniform1f(emissiveLoc, emissive);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    static float pieceScale(int type)
    {
        switch (type)
        {
        case PIECE_PAWN:  return 0.80f;
        case PIECE_QUEEN: return 1.10f;
        case PIECE_KING:  return 1.20f;
        default:          return 1.00f;
        }
    }

    // ---------------- 3D models (see ModelLoader.h) ----------------
    // Looks for models/pawn.obj, rook.obj, knight.obj, bishop.obj, queen.obj, king.obj
    // and models/soldier.obj (used for any piece that has no model of its own).
    void loadModels(const std::string& folder)
    {
        static const char* names[7] = { "", "pawn", "rook", "knight", "bishop", "queen", "king" };
        int found = 0;
        for (int t = 1; t <= 6; t++)
            if (models[t].load(folder + "/" + names[t] + ".obj", modelZUp)) found++;
        if (generic.load(folder + "/soldier.obj", modelZUp)) found++;

        if (found == 0)
            std::cout << "No models found in the '" << folder << "' folder - using block soldiers." << std::endl;
        else
            std::cout << "Keys: M = switch character / .obj model / blocks, O = turn models 90 degrees, U = flip Z-up / Y-up" << std::endl;
        chooseBestMode();
    }

    // ---------------- textured + animated characters ----------------
    // One folder per piece type inside  <folder>/characters/ :
    //     swat (= pawns), rook, knight, bishop, queen, king
    // Each folder holds that character's .fbx and its animation .fbx files; the files are
    // recognised by NAME (idle / walk / shoot-firing / melee-punch / death-dying).
    bool loadCharacters(const std::string& folder)
    {
        std::string root = folder + "/characters";
        std::vector<std::string> files, dirs;
        listDir(root, files, dirs);
        if (files.empty() && dirs.empty()) return false;

#if !HAS_SKINNED
        std::cout << "Found models/characters, but animated characters need the assimp and stb libraries.\n"
                  << "Install them with:  vcpkg install assimp:x64-windows stb:x64-windows   then rebuild." << std::endl;
        return false;
#else
        struct Rule { int type; const char* name; const char* keys[3]; };
        static const Rule rules[6] = {
            { PIECE_PAWN,   "pawn",   { "swat", "pawn", "soldier" } },
            { PIECE_ROOK,   "rook",   { "rook", NULL, NULL } },
            { PIECE_KNIGHT, "knight", { "knig", NULL, NULL } },
            { PIECE_BISHOP, "bishop", { "bish", NULL, NULL } },
            { PIECE_QUEEN,  "queen",  { "quee", NULL, NULL } },
            { PIECE_KING,   "king",   { "king", NULL, NULL } }
        };

        for (int r = 0; r < 6; r++)
        {
            for (size_t d = 0; d < dirs.size() && !characters[rules[r].type].loaded; d++)
            {
                std::string low = lowerCase(dirs[d]);
                bool match = false;
                for (int k = 0; k < 3; k++)
                    if (rules[r].keys[k] != NULL && low.find(rules[r].keys[k]) != std::string::npos) match = true;
                if (!match) continue;

                std::cout << "Loading " << rules[r].name << " from " << root << "/" << dirs[d] << " ..." << std::endl;
                characters[rules[r].type].loadFolder(root + "/" + dirs[d]);
            }
        }

        // no recognised sub-folders: maybe the character files are directly in models/characters
        if (!anyCharacterLoaded())
            characters[0].loadFolder(root);

        if (!anyCharacterLoaded()) return false;

        int n = 0;
        for (int t = 1; t <= 6; t++) if (characters[t].loaded) n++;
        std::cout << "Animated characters ready: " << n << " of 6 piece types have their own character." << std::endl;
        chooseBestMode();
        return true;
#endif
    }

    // Does this piece type have this animation (only while the animated mode is active)?
    bool hasClip(int pieceType, int slot) const
    {
        const SkinnedModel* c = (renderMode == 0) ? characterFor(pieceType) : NULL;
        return c != NULL && slot >= 0 && slot < CLIP_COUNT && c->clips[slot].has;
    }

    float clipDuration(int pieceType, int slot) const
    {
        const SkinnedModel* c = characterFor(pieceType);
        return (c != NULL && slot >= 0 && slot < CLIP_COUNT) ? c->clips[slot].duration : 0.0f;
    }

    // where the bullet leaves the gun, relative to the soldier (before piece scale)
    V3 muzzleOffset() const
    {
        if (renderMode == 0 && anyCharacterLoaded()) return V3(0.12f, 1.0f, 0.75f);
        return V3(0.30f, 0.75f, 0.65f);
    }

    // M key: cycles animated character -> .obj models -> block soldiers (skips what is not available)
    void toggleModels()
    {
        for (int i = 0; i < 3; i++)
        {
            renderMode = (renderMode + 1) % 3;
            if (modeAvailable(renderMode)) break;
        }
        printMode();
    }

    void rotateModels()
    {
        modelYawStep = (modelYawStep + 1) % 4;
        std::cout << "Model facing turned to " << modelYawStep * 90 << " degrees" << std::endl;
    }

    void toggleZUp()
    {
        modelZUp = !modelZUp;
        for (int t = 1; t <= 6; t++) models[t].build(modelZUp);
        generic.build(modelZUp);       // (the animated character is not affected)
        std::cout << (modelZUp ? "Treating models as Z-up" : "Treating models as Y-up") << std::endl;
    }

    // Draws one soldier. 'base' places it on the board (position + rotation).
    // clip / time = which animation to show and how many seconds into it (animated character only)
    // prevClip / prevTime / prevWeight = the animation we are blending away from (weight 1 -> 0)
    // returns true if it wrote the gun-barrel position into muzzleOut (animated characters only)
    bool soldier(const Piece& p, glm::mat4 base, int clip = CLIP_IDLE, float time = 0.0f,
                 int prevClip = -1, float prevTime = 0.0f, float prevWeight = 0.0f, V3* muzzleOut = NULL)
    {
        base = glm::scale(base, V3(pieceScale(p.type)));

        if (renderMode == 0 && characterFor(p.type) != NULL)
        {
            return drawCharacter(p, base, clip, time, prevClip, prevTime, prevWeight, muzzleOut);
        }

        const Model* m = (renderMode == 1) ? modelFor(p.type) : NULL;
        if (m == NULL)
        {
            blockSoldier(p, base);
            return false;
        }
        if (m == &generic) accessories(p, base);    // the shared soldier gets crown / shield / antenna / launcher
        drawModel(*m, base, teamColor(p.color));
        return false;
    }

    static V3 teamColor(int color)
    {
        return (color == TEAM_WHITE) ? V3(0.20f, 0.45f, 0.95f) : V3(0.85f, 0.20f, 0.20f);
    }

    // The original block soldier (used when no model files exist, or when models are switched off)
    void blockSoldier(const Piece& p, const glm::mat4& base)
    {
        V3 team = teamColor(p.color);
        V3 teamDark = team * 0.55f;
        V3 skin(0.95f, 0.78f, 0.62f);
        V3 metal(0.15f, 0.15f, 0.17f);
        V3 grey(0.55f, 0.55f, 0.58f);
        V3 gold(1.0f, 0.82f, 0.2f);

        // legs
        box(base, V3(-0.12f, 0.225f, 0.0f), V3(0.18f, 0.45f, 0.20f), teamDark);
        box(base, V3(0.12f, 0.225f, 0.0f), V3(0.18f, 0.45f, 0.20f), teamDark);
        // torso + belt
        box(base, V3(0.0f, 0.725f, 0.0f), V3(0.50f, 0.55f, 0.30f), team);
        box(base, V3(0.0f, 0.50f, 0.0f), V3(0.52f, 0.08f, 0.32f), metal);
        // arms
        box(base, V3(-0.33f, 0.75f, 0.0f), V3(0.14f, 0.45f, 0.18f), team);
        box(base, V3(0.33f, 0.75f, 0.0f), V3(0.14f, 0.45f, 0.18f), team);
        // head + helmet
        box(base, V3(0.0f, 1.14f, 0.0f), V3(0.28f, 0.28f, 0.28f), skin);
        box(base, V3(0.0f, 1.32f, 0.0f), V3(0.34f, 0.14f, 0.34f), teamDark);
        // rifle (points forward = +z)
        box(base, V3(0.30f, 0.75f, 0.30f), V3(0.08f, 0.10f, 0.70f), metal);

        accessories(p, base);
    }

    // Role extras: shield, launcher, antenna, crowns, cape
    void accessories(const Piece& p, const glm::mat4& base)
    {
        V3 team = teamColor(p.color);
        V3 teamDark = team * 0.55f;
        V3 metal(0.15f, 0.15f, 0.17f);
        V3 grey(0.55f, 0.55f, 0.58f);
        V3 gold(1.0f, 0.82f, 0.2f);

        switch (p.type)
        {
        case PIECE_ROOK:   // heavy trooper with a riot shield
            box(base, V3(0.0f, 0.75f, 0.24f), V3(0.70f, 0.80f, 0.06f), grey);
            break;
        case PIECE_KNIGHT: // rocket launcher on the shoulder
            box(base, V3(-0.30f, 1.00f, 0.10f), V3(0.14f, 0.14f, 0.90f), metal);
            box(base, V3(-0.30f, 1.00f, 0.58f), V3(0.18f, 0.18f, 0.10f), V3(0.9f, 0.3f, 0.1f));
            break;
        case PIECE_BISHOP: // radio operator with antenna
            box(base, V3(-0.15f, 1.00f, -0.25f), V3(0.04f, 0.80f, 0.04f), metal);
            box(base, V3(-0.15f, 1.42f, -0.25f), V3(0.09f, 0.09f, 0.09f), gold);
            box(base, V3(0.0f, 0.80f, -0.22f), V3(0.36f, 0.40f, 0.14f), grey);
            break;
        case PIECE_QUEEN:  // officer: gold epaulets + crown
            box(base, V3(-0.33f, 1.00f, 0.0f), V3(0.20f, 0.08f, 0.22f), gold);
            box(base, V3(0.33f, 1.00f, 0.0f), V3(0.20f, 0.08f, 0.22f), gold);
            box(base, V3(0.0f, 1.44f, 0.0f), V3(0.24f, 0.10f, 0.24f), gold);
            break;
        case PIECE_KING:   // commander: big crown, cross and cape
            box(base, V3(0.0f, 1.45f, 0.0f), V3(0.30f, 0.12f, 0.30f), gold);
            box(base, V3(0.0f, 1.60f, 0.0f), V3(0.06f, 0.20f, 0.06f), gold);
            box(base, V3(0.0f, 1.62f, 0.0f), V3(0.18f, 0.06f, 0.06f), gold);
            box(base, V3(0.0f, 0.85f, -0.20f), V3(0.50f, 0.90f, 0.05f), teamDark);
            break;
        default:
            break;
        }
    }

private:
    Model models[7];
    Model generic;
    SkinnedModel characters[7];    // [1..6] = one per piece type, [0] = shared character

    bool anyCharacterLoaded() const
    {
        for (int t = 0; t < 7; t++) if (characters[t].loaded) return true;
        return false;
    }

    // the character that plays this piece (a piece without its own uses the first one that exists)
    const SkinnedModel* characterFor(int type) const
    {
        if (type >= 1 && type <= 6 && characters[type].loaded) return &characters[type];
        if (characters[0].loaded) return &characters[0];
        for (int t = 1; t <= 6; t++) if (characters[t].loaded) return &characters[t];
        return NULL;
    }
    unsigned int skinProgram = 0;
    int sModelLoc = 0, sViewLoc = 0, sProjLoc = 0, sBonesLoc = 0, sTexLoc = 0;
    int sHasTexLoc = 0, sBaseColorLoc = 0, sTeamLoc = 0, sTintLoc = 0;
    int renderMode = 2;            // 0 = animated character, 1 = .obj models, 2 = block soldiers
    int modelYawStep = 0;
    bool modelZUp = false;

    bool anyObjLoaded() const
    {
        if (generic.loaded) return true;
        for (int t = 1; t <= 6; t++) if (models[t].loaded) return true;
        return false;
    }

    bool modeAvailable(int m) const
    {
        if (m == 0) return anyCharacterLoaded();
        if (m == 1) return anyObjLoaded();
        return true;
    }

    void chooseBestMode()
    {
        renderMode = anyCharacterLoaded() ? 0 : (anyObjLoaded() ? 1 : 2);
        printMode();
    }

    void printMode() const
    {
        if (renderMode == 0) std::cout << "Showing: animated textured character" << std::endl;
        else if (renderMode == 1) std::cout << "Showing: .obj models" << std::endl;
        else std::cout << "Showing: block soldiers" << std::endl;
    }

    static int resolveClipFor(const SkinnedModel& c, int clip)
    {
        if (clip == CLIP_MELEE && !c.clips[CLIP_MELEE].has) clip = CLIP_SHOOT;
        if (clip < 0 || clip >= CLIP_COUNT || !c.clips[clip].has) clip = CLIP_IDLE;
        if (!c.clips[clip].has) return -1;
        return clip;
    }

    bool drawCharacter(const Piece& p, const glm::mat4& base0, int clip, float time,
                       int prevClip, float prevTime, float prevWeight, V3* muzzleOut)
    {
        V3 team = teamColor(p.color);
        const SkinnedModel* ch = characterFor(p.type);
        if (ch == NULL) return false;
        int use = resolveClipFor(*ch, clip);
        bool loop = (clip == CLIP_IDLE || clip == CLIP_WALK);

        std::vector<glm::mat4> bones;
        glm::vec3 handR(0.0f), handL(0.0f);
        if (prevClip >= 0 && prevWeight > 0.001f)
        {
            int usePrev = resolveClipFor(*ch, prevClip);
            bool loopPrev = (prevClip == CLIP_IDLE || prevClip == CLIP_WALK);
            ch->poseBlend(usePrev, prevTime, loopPrev, use, time, loop, 1.0f - prevWeight, bones, &handR, &handL);
        }
        else
            ch->pose(use, time, loop, bones, &handR, &handL);

        glm::mat4 base = glm::rotate(base0, glm::radians(90.0f * (float)modelYawStep), V3(0.0f, 1.0f, 0.0f));
        glm::mat4 model = base * ch->normalize;

        glUseProgram(skinProgram);
        glUniformMatrix4fv(sModelLoc, 1, GL_FALSE, glm::value_ptr(model));
        int n = (int)bones.size();
        if (n > MAX_BONES) n = MAX_BONES;
        if (n > 0) glUniformMatrix4fv(sBonesLoc, n, GL_FALSE, glm::value_ptr(bones[0]));
        glUniform3fv(sTeamLoc, 1, glm::value_ptr(team));
        glUniform1f(sTintLoc, 0.28f);
        glUniform1i(sTexLoc, 0);
        ch->draw(sHasTexLoc, sBaseColorLoc);

        glUseProgram(program);
        glBindVertexArray(vao);

        // flat plate in the army color so the two sides are easy to tell apart
        box(base0, V3(0.0f, 0.03f, 0.0f), V3(0.8f, 0.06f, 0.8f), team * 0.8f);

        return drawRifle(p, base, model, ch, handR, handL, muzzleOut);
    }

    // A rifle that follows the soldier's hands. The Mixamo characters come without a weapon.
    // Two-handed pose (hands one behind the other): the barrel points from the right hand through the left hand.
    // Otherwise the rifle is simply carried in the right hand, pointing forward and a little down.
    bool drawRifle(const Piece& p, const glm::mat4& base, const glm::mat4& model, const SkinnedModel* ch,
                   const glm::vec3& handR, const glm::vec3& handL, V3* muzzleOut)
    {
        float ps = pieceScale(p.type);
        glm::vec4 f4 = base * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f);
        V3 fwd = glm::normalize(V3(f4.x, 0.0f, f4.z));
        V3 carry = glm::normalize(fwd + V3(0.0f, -0.30f, 0.0f));

        V3 grip;
        V3 dir = carry;
        if (ch->rightHandNode >= 0 && ch->leftHandNode >= 0)
        {
            glm::vec4 rw = model * glm::vec4(handR.x, handR.y, handR.z, 1.0f);
            glm::vec4 lw = model * glm::vec4(handL.x, handL.y, handL.z, 1.0f);
            grip = V3(rw.x, rw.y, rw.z);
            V3 d = V3(lw.x, lw.y, lw.z) - grip;
            float len = glm::length(d);
            if (len > 1e-4f)
            {
                d = d / len;
                float along = glm::dot(d, fwd);
                if (std::fabs(along) > 0.45f)
                    dir = (along >= 0.0f) ? d : d * -1.0f;
            }
        }
        else
        {
            glm::vec4 g4 = base * glm::vec4(0.18f, 0.95f, 0.15f, 1.0f);   // no hand bones found: hold it at the hip
            grip = V3(g4.x, g4.y, g4.z);
        }

        V3 right = glm::cross(V3(0.0f, 1.0f, 0.0f), dir);
        if (glm::length(right) < 1e-4f) right = V3(1.0f, 0.0f, 0.0f);
        right = glm::normalize(right);
        V3 up = glm::cross(dir, right);

        glm::mat4 M(1.0f);
        M[0] = glm::vec4(right.x, right.y, right.z, 0.0f);
        M[1] = glm::vec4(up.x, up.y, up.z, 0.0f);
        M[2] = glm::vec4(dir.x, dir.y, dir.z, 0.0f);
        M[3] = glm::vec4(grip.x, grip.y, grip.z, 1.0f);
        M = glm::scale(M, V3(ps));

        V3 metal(0.12f, 0.12f, 0.14f), wood(0.35f, 0.22f, 0.10f);
        box(M, V3(0.0f, 0.02f, 0.10f), V3(0.05f, 0.07f, 0.38f), metal);      // body
        box(M, V3(0.0f, 0.03f, 0.42f), V3(0.025f, 0.025f, 0.40f), metal);    // barrel
        box(M, V3(0.0f, -0.01f, -0.18f), V3(0.045f, 0.09f, 0.22f), wood);    // stock
        box(M, V3(0.0f, -0.08f, 0.08f), V3(0.04f, 0.12f, 0.06f), metal);     // magazine
        box(M, V3(0.0f, 0.075f, 0.25f), V3(0.02f, 0.03f, 0.06f), metal);     // sight

        if (muzzleOut != NULL)
        {
            *muzzleOut = grip + dir * (0.62f * ps) + up * (0.03f * ps);
            return true;
        }
        return false;
    }

    static const char* skinVertexSource()
    {
        return R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in ivec4 aBoneIds;
layout (location = 4) in vec4 aWeights;

out vec3 Normal;
out vec2 UV;
out vec3 WorldPos;

uniform mat4 bones[100];
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    mat4 skin = mat4(1.0);
    float total = aWeights.x + aWeights.y + aWeights.z + aWeights.w;
    if (total > 0.001)
    {
        skin = aWeights.x * bones[aBoneIds.x] + aWeights.y * bones[aBoneIds.y]
             + aWeights.z * bones[aBoneIds.z] + aWeights.w * bones[aBoneIds.w];
    }
    vec4 p = skin * vec4(aPos, 1.0);
    vec3 n = mat3(skin) * aNormal;
    Normal = mat3(transpose(inverse(model))) * n;
    UV = aUV;
    vec4 world = model * p;
    WorldPos = world.xyz;
    gl_Position = projection * view * world;
}
)";
    }

    static const char* skinFragmentSource()
    {
        return R"(
#version 330 core
in vec3 Normal;
in vec2 UV;
in vec3 WorldPos;
out vec4 FragColor;

uniform sampler2D diffuseTex;
uniform bool hasTexture;
uniform vec3 baseColor;
uniform vec3 teamColor;
uniform float teamTint;
uniform vec3 camPos;

void main()
{
    vec4 tex = hasTexture ? texture(diffuseTex, UV) : vec4(baseColor, 1.0);
    if (tex.a < 0.1) discard;
    vec3 albedo = mix(tex.rgb, tex.rgb * teamColor * 1.8, teamTint);

    vec3 n = normalize(Normal);
    vec3 v = normalize(camPos - WorldPos);
    vec3 l1 = normalize(vec3(0.4, 1.0, 0.3));
    vec3 l2 = normalize(vec3(-0.6, 0.3, -0.5));
    float diff = max(dot(n, l1), 0.0);
    float fill = max(dot(n, l2), 0.0);
    vec3 ambient = mix(vec3(0.20, 0.16, 0.12), vec3(0.36, 0.40, 0.50), n.y * 0.5 + 0.5);
    vec3 h = normalize(l1 + v);
    float spec = pow(max(dot(n, h), 0.0), 40.0) * 0.12;
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0) * 0.16;

    vec3 lit = albedo * (ambient + vec3(1.0, 0.96, 0.88) * diff * 0.85 + vec3(0.5, 0.6, 0.9) * fill * 0.25)
             + vec3(spec) + vec3(rim) * vec3(0.7, 0.8, 1.0);
    float fog = clamp((length(camPos - WorldPos) - 18.0) / 26.0, 0.0, 1.0);
    lit = mix(lit, vec3(0.02, 0.025, 0.04), fog * 0.9);
    FragColor = vec4(lit, 1.0);
}
)";
    }

    const Model* modelFor(int type) const
    {
        if (type >= 1 && type <= 6 && models[type].loaded) return &models[type];
        if (generic.loaded) return &generic;
        return NULL;
    }

    void drawModel(const Model& m, const glm::mat4& base0, V3 team)
    {
        glm::mat4 base = glm::rotate(base0, glm::radians(90.0f * (float)modelYawStep), V3(0.0f, 1.0f, 0.0f));
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(base));
        glUniform1f(emissiveLoc, 0.0f);

        glBindVertexArray(m.vao);
        for (size_t i = 0; i < m.parts.size(); i++)
        {
            const ModelPart& part = m.parts[i];
            V3 kd(part.color[0], part.color[1], part.color[2]);
            V3 color;
            if (m.hasTeamMaterial)
                color = part.isTeam ? team : (part.hasColor ? kd : V3(0.6f));   // only "team..." materials get the army color
            else
                color = part.hasColor ? (kd * 0.55f + team * 0.45f) : team;     // no team materials: tint everything
            glUniform3fv(colorLoc, 1, glm::value_ptr(color));
            glDrawArrays(GL_TRIANGLES, part.first, part.count);
        }
        glBindVertexArray(vao);    // back to the cube for boxes
    }

    unsigned int program = 0, vao = 0, vbo = 0;
    int modelLoc = 0, viewLoc = 0, projLoc = 0, colorLoc = 0, emissiveLoc = 0;
    int camLoc = 0, blobsLoc = 0, blobCountLoc = 0, sCamLoc = 0;
    std::vector<V3> blobsNext, blobsNow;

    static const char* vertexSource()
    {
        return R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 Normal;
out vec3 WorldPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    Normal = mat3(transpose(inverse(model))) * aNormal;
    vec4 world = model * vec4(aPos, 1.0);
    WorldPos = world.xyz;
    gl_Position = projection * view * world;
}
)";
    }

    static const char* fragmentSource()
    {
        return R"(
#version 330 core
in vec3 Normal;
in vec3 WorldPos;
out vec4 FragColor;

uniform vec3 objectColor;
uniform float emissive;
uniform vec3 camPos;
uniform vec3 blobs[32];
uniform int blobCount;

void main()
{
    vec3 n = normalize(Normal);
    vec3 v = normalize(camPos - WorldPos);
    vec3 l1 = normalize(vec3(0.4, 1.0, 0.3));
    vec3 l2 = normalize(vec3(-0.6, 0.3, -0.5));
    float diff = max(dot(n, l1), 0.0);
    float fill = max(dot(n, l2), 0.0);
    vec3 ambient = mix(vec3(0.20, 0.16, 0.12), vec3(0.34, 0.38, 0.48), n.y * 0.5 + 0.5);
    vec3 h = normalize(l1 + v);
    float spec = pow(max(dot(n, h), 0.0), 48.0) * 0.22;
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0) * 0.14;

    // soft contact shadow of the soldiers on the board
    float shadow = 1.0;
    if (WorldPos.y < 0.075)
    {
        for (int i = 0; i < blobCount; i++)
        {
            vec2 d = WorldPos.xz - (blobs[i].xz + vec2(-0.12, -0.08));
            shadow -= 0.42 * (1.0 - smoothstep(0.12, 0.62, length(d)));
        }
        shadow = clamp(shadow, 0.35, 1.0);
    }

    vec3 lit = objectColor * (ambient + vec3(1.0, 0.96, 0.88) * diff * 0.85 * shadow + vec3(0.5, 0.6, 0.9) * fill * 0.25)
             + vec3(spec) * shadow + vec3(rim);
    vec3 color = mix(lit, objectColor, emissive);
    float fog = clamp((length(camPos - WorldPos) - 18.0) / 26.0, 0.0, 1.0);      // the far end of the hall fades into darkness
    color = mix(color, vec3(0.02, 0.025, 0.04), fog * 0.9);
    FragColor = vec4(color, 1.0);
}
)";
    }

    static unsigned int compile(unsigned int type, const char* source)
    {
        unsigned int shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, NULL);
        glCompileShader(shader);

        int success;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetShaderInfoLog(shader, 512, NULL, infoLog);
            std::cout << "Shader compilation error:\n" << infoLog << std::endl;
        }
        return shader;
    }

    static unsigned int createProgram()
    {
        return createProgramFrom(vertexSource(), fragmentSource());
    }

    static unsigned int createProgramFrom(const char* vsSrc, const char* fsSrc)
    {
        unsigned int vs = compile(GL_VERTEX_SHADER, vsSrc);
        unsigned int fs = compile(GL_FRAGMENT_SHADER, fsSrc);

        unsigned int prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);

        int success;
        glGetProgramiv(prog, GL_LINK_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetProgramInfoLog(prog, 512, NULL, infoLog);
            std::cout << "Shader linking error:\n" << infoLog << std::endl;
            prog = 0;
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        return prog;
    }

    // Unit cube: 36 vertices, each = position(3) + normal(3)
    static std::vector<float> makeCube()
    {
        std::vector<float> v;
        const V3 F[6][3] = {
            { V3(0, 0, 1),  V3(1, 0, 0), V3(0, 1, 0) },
            { V3(0, 0, -1), V3(1, 0, 0), V3(0, 1, 0) },
            { V3(1, 0, 0),  V3(0, 0, 1), V3(0, 1, 0) },
            { V3(-1, 0, 0), V3(0, 0, 1), V3(0, 1, 0) },
            { V3(0, 1, 0),  V3(1, 0, 0), V3(0, 0, 1) },
            { V3(0, -1, 0), V3(1, 0, 0), V3(0, 0, 1) }
        };
        const float A[6] = { -1, 1, 1, 1, -1, -1 };
        const float B[6] = { -1, -1, 1, 1, 1, -1 };
        for (int f = 0; f < 6; f++)
        {
            V3 n = F[f][0], u = F[f][1], w = F[f][2];
            for (int i = 0; i < 6; i++)
            {
                V3 p = n * 0.5f + u * (A[i] * 0.5f) + w * (B[i] * 0.5f);
                v.push_back(p.x); v.push_back(p.y); v.push_back(p.z);
                v.push_back(n.x); v.push_back(n.y); v.push_back(n.z);
            }
        }
        return v;
    }
};
