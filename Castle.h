// =====================================================================
//  Castle.h  -  the scene around the board: the chessboard is the floor
//  of a huge stone hall with pillars, torches, banners, statues and a
//  big wooden door (a bit like the giant chess room in the first
//  Harry Potter film). Everything is built from boxes.
// =====================================================================
#pragma once
#include <cmath>
#include "Renderer.h"

// one stone knight-statue standing on a pedestal; 'parent' places it (position + facing)
inline void drawStatue(Renderer& R, const glm::mat4& parent, const V3& shieldColor)
{
    V3 stone(0.34f, 0.33f, 0.36f), stoneDark(0.26f, 0.25f, 0.28f), ironDark(0.16f, 0.16f, 0.18f);
    R.box(parent, V3(0.0f, 0.5f, 0.0f), V3(1.9f, 1.0f, 1.9f), stoneDark);                  // pedestal
    R.box(parent, V3(0.0f, 1.05f, 0.0f), V3(2.1f, 0.12f, 2.1f), stone);
    R.box(parent, V3(-0.3f, 1.95f, 0.0f), V3(0.45f, 1.7f, 0.5f), stone);                   // legs
    R.box(parent, V3(0.3f, 1.95f, 0.0f), V3(0.45f, 1.7f, 0.5f), stone);
    R.box(parent, V3(0.0f, 3.5f, 0.0f), V3(1.25f, 1.7f, 0.8f), stone);                     // body
    R.box(parent, V3(0.0f, 2.85f, 0.0f), V3(1.3f, 0.2f, 0.85f), stoneDark);                // belt
    R.box(parent, V3(-0.85f, 3.55f, 0.0f), V3(0.4f, 1.5f, 0.45f), stone);                  // arms
    R.box(parent, V3(0.85f, 3.55f, 0.0f), V3(0.4f, 1.5f, 0.45f), stone);
    R.box(parent, V3(0.0f, 4.65f, 0.0f), V3(0.55f, 0.6f, 0.55f), stone);                   // head
    R.box(parent, V3(0.0f, 5.05f, 0.0f), V3(0.72f, 0.36f, 0.72f), stoneDark);              // helmet
    R.box(parent, V3(0.0f, 5.5f, -0.1f), V3(0.12f, 0.5f, 0.55f), stoneDark);               // plume
    R.box(parent, V3(-1.15f, 3.4f, 0.25f), V3(0.14f, 1.5f, 1.0f), shieldColor);            // shield
    R.box(parent, V3(1.05f, 4.2f, 0.3f), V3(0.1f, 6.0f, 0.1f), ironDark);                  // spear
    R.box(parent, V3(1.05f, 7.3f, 0.3f), V3(0.24f, 0.55f, 0.24f), stone);
}

inline void drawCastle(Renderer& R, float t)
{
    glm::mat4 id(1.0f);

    // ------------------------------------------------------------------
    // Floor: the chessboard sits in the middle, stone slabs everywhere else
    // ------------------------------------------------------------------
    R.box(id, V3(0.0f, -0.55f, 0.0f), V3(60.0f, 1.0f, 60.0f), V3(0.08f, 0.08f, 0.10f));     // floor top is at y = -0.05

    for (int i = -7; i <= 6; i++)
    {
        for (int j = -7; j <= 6; j++)
        {
            float cx = i * 3.0f + 1.5f;
            float cz = j * 3.0f + 1.5f;
            if (std::fabs(cx) < 2.0f && std::fabs(cz) < 2.0f) continue;       // hidden under the board
            bool alt = ((i + j) & 1) != 0;
            V3 col = alt ? V3(0.19f, 0.19f, 0.22f) : V3(0.14f, 0.14f, 0.17f);
            R.box(id, V3(cx, -0.035f, cz), V3(2.94f, 0.03f, 2.94f), col);
        }
    }

    // golden edge around the board
    V3 gold(0.58f, 0.44f, 0.16f);
    R.box(id, V3(0.0f, -0.03f, -4.3f), V3(9.2f, 0.1f, 0.6f), gold);
    R.box(id, V3(0.0f, -0.03f, 4.3f), V3(9.2f, 0.1f, 0.6f), gold);
    R.box(id, V3(-4.3f, -0.03f, 0.0f), V3(0.6f, 0.1f, 9.2f), gold);
    R.box(id, V3(4.3f, -0.03f, 0.0f), V3(0.6f, 0.1f, 9.2f), gold);

    // ------------------------------------------------------------------
    // Four walls (each one built once and turned): local -z is "the wall"
    // ------------------------------------------------------------------
    const float H = 21.0f;                         // distance from the center to the wall face
    V3 wall(0.20f, 0.19f, 0.22f);
    V3 band(0.13f, 0.12f, 0.15f);
    V3 pillar(0.30f, 0.29f, 0.32f);
    V3 pillarDark(0.22f, 0.21f, 0.24f);
    V3 blue(0.14f, 0.24f, 0.70f), red(0.72f, 0.14f, 0.14f);

    for (int w = 0; w < 4; w++)
    {
        glm::mat4 W = glm::rotate(id, w * 1.5707963f, V3(0.0f, 1.0f, 0.0f));
        bool doorWall = (w == 0);

        R.box(W, V3(0.0f, 12.0f, -H - 1.0f), V3(46.0f, 24.0f, 2.0f), wall);                 // the wall itself
        for (int k = 0; k < 8; k++)                                                      // stone course lines
            R.box(W, V3(0.0f, 2.0f + k * 3.0f, -H + 0.08f), V3(46.0f, 0.2f, 0.2f), band);

        for (int k = -3; k <= 3; k++)                                                    // pillars + torches
        {
            float x = k * 6.0f;
            if (doorWall && k == 0) continue;
            R.box(W, V3(x, 12.0f, -H + 0.35f), V3(1.5f, 24.0f, 0.7f), pillar);
            R.box(W, V3(x, 0.6f, -H + 0.45f), V3(2.0f, 1.2f, 1.0f), pillarDark);           // base
            R.box(W, V3(x, 11.0f, -H + 0.45f), V3(2.0f, 0.8f, 1.0f), pillarDark);          // capital

            float flick = 0.12f * std::sin(t * 9.0f + x * 1.7f + w * 2.3f);
            R.box(W, V3(x, 3.0f, -H + 1.0f), V3(0.2f, 0.5f, 0.2f), V3(0.10f, 0.10f, 0.11f));
            R.box(W, V3(x, 3.6f, -H + 1.0f), V3(0.34f, 0.5f + flick, 0.34f), V3(1.0f, 0.55f, 0.15f), 1.0f);
            R.box(W, V3(x, 3.95f + flick, -H + 1.0f), V3(0.18f, 0.3f, 0.18f), V3(1.0f, 0.85f, 0.35f), 1.0f);
        }

        for (int k = -3; k < 3; k++)                                                     // banners + windows between pillars
        {
            float x = k * 6.0f + 3.0f;
            if (doorWall && std::fabs(x) < 4.5f) continue;
            V3 bc = ((k + w) & 1) ? blue : red;
            R.box(W, V3(x, 8.0f, -H + 0.12f), V3(1.8f, 6.0f, 0.08f), bc);                  // banner
            R.box(W, V3(x, 11.1f, -H + 0.14f), V3(2.0f, 0.2f, 0.12f), gold);
            R.box(W, V3(x, 4.9f, -H + 0.14f), V3(0.9f, 0.5f, 0.1f), gold);

            R.box(W, V3(x, 17.5f, -H + 0.06f), V3(2.2f, 7.0f, 0.12f), V3(0.10f, 0.17f, 0.36f), 1.0f);   // moonlit window
            R.box(W, V3(x, 17.5f, -H + 0.12f), V3(0.14f, 7.0f, 0.12f), V3(0.07f, 0.07f, 0.09f));
            R.box(W, V3(x, 17.5f, -H + 0.12f), V3(2.2f, 0.14f, 0.12f), V3(0.07f, 0.07f, 0.09f));
        }
    }

    // ------------------------------------------------------------------
    // The big wooden door in the far wall (local wall 0 = the -z side)
    // ------------------------------------------------------------------
    V3 woodDoor(0.30f, 0.18f, 0.09f), iron(0.08f, 0.08f, 0.09f);
    R.box(id, V3(0.0f, 5.0f, -H + 0.2f), V3(6.8f, 10.0f, 0.5f), V3(0.10f, 0.08f, 0.07f));
    R.box(id, V3(0.0f, 4.5f, -H + 0.5f), V3(5.8f, 9.0f, 0.3f), woodDoor);
    for (int k = -2; k <= 2; k++)
        R.box(id, V3(k * 1.15f, 4.5f, -H + 0.68f), V3(0.07f, 9.0f, 0.1f), V3(0.18f, 0.1f, 0.05f));
    for (int k = 0; k < 3; k++)
        R.box(id, V3(0.0f, 1.5f + k * 3.0f, -H + 0.72f), V3(6.0f, 0.35f, 0.14f), iron);
    R.box(id, V3(0.8f, 4.0f, -H + 0.8f), V3(0.5f, 0.5f, 0.1f), gold);
    R.box(id, V3(-0.8f, 4.0f, -H + 0.8f), V3(0.5f, 0.5f, 0.1f), gold);
    for (int s = -1; s <= 1; s += 2)                                                   // torches beside the door
    {
        float flick = 0.12f * std::sin(t * 8.0f + s * 2.0f);
        R.box(id, V3(s * 4.3f, 3.0f, -H + 1.0f), V3(0.2f, 0.5f, 0.2f), V3(0.10f, 0.10f, 0.11f));
        R.box(id, V3(s * 4.3f, 3.6f, -H + 1.0f), V3(0.34f, 0.5f + flick, 0.34f), V3(1.0f, 0.55f, 0.15f), 1.0f);
        R.box(id, V3(s * 4.3f, 3.95f + flick, -H + 1.0f), V3(0.18f, 0.3f, 0.18f), V3(1.0f, 0.85f, 0.35f), 1.0f);
    }

    // ------------------------------------------------------------------
    // Stone knights guarding the hall (facing the board)
    // ------------------------------------------------------------------
    for (int k = 0; k < 4; k++)
    {
        float z = -13.5f + k * 9.0f;
        glm::mat4 left = glm::translate(id, V3(-H + 2.6f, 0.0f, z));
        left = glm::rotate(left, 1.5707963f, V3(0.0f, 1.0f, 0.0f));          // faces +x
        drawStatue(R, left, (k & 1) ? blue : red);

        glm::mat4 right = glm::translate(id, V3(H - 2.6f, 0.0f, z));
        right = glm::rotate(right, -1.5707963f, V3(0.0f, 1.0f, 0.0f));       // faces -x
        drawStatue(R, right, (k & 1) ? red : blue);
    }
    for (int k = 0; k < 2; k++)
    {
        float x = (k == 0) ? -10.0f : 10.0f;
        glm::mat4 far_ = glm::translate(id, V3(x, 0.0f, -H + 2.6f));            // faces +z
        drawStatue(R, far_, (k == 0) ? blue : red);
    }
}
