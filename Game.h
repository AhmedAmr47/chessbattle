// =====================================================================
//  Game.h  -  the game itself: whose turn, selection, move animations
//  (idle, walking, shooting, melee fighting, dying, castling) and the
//  computer opponent thread.
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>

#include "Renderer.h"      // includes glad, so it must come before GLFW
#include <GLFW/glfw3.h>
#include "ChessLogic.h"
#include <cstdio>
#include "ChessAI.h"
#include "Castle.h"
#include "KeyBattle.h"

class Game
{
public:
    bool vsComputer = true;
    int aiLevel = 1;               // computer level 0..2 = hill climbing / minimax / alpha-beta (see ChessAI.h)
    bool cinematic = true;         // camera zooms in on captures + slow motion (key C)
    bool keyBattleOn = true;       // every capture is decided by a keyboard battle (menu option)

    // What the camera should do right now (only during captures)
    struct Shot
    {
        float weight;      // 0..1 how much of the cinematic camera to use
        V3 focus;          // point to look at (between the two fighters)
        V3 fightDir;       // unit vector from attacker to victim
        float distance;    // how far the camera stays from the focus
        float fov;         // field of view in degrees
        float shake;       // 0..1 camera shake right after a hit
    };

    bool inMenu = true;            // the start screen is showing

    // ---- called by main.cpp every frame ----
    void setView(const glm::mat4& view, const glm::mat4& proj, int winW, int winH, float fovDegrees)
    {
        viewProj = proj * view;
        invViewProj = glm::inverse(viewProj);
        vw = (float)winW;
        vh = (float)winH;
        vfov = fovDegrees;
    }

    // ---- keyboard battle (used by main.cpp and the HUD) ----
    bool isBattling() const { return battleActive; }
    const KeyBattle& battleInfo() const { return battle; }
    void battleKey(int glfwKey) { if (battleActive) battle.onKey(glfwKey); }   // main.cpp's key callback

    // mouse moved: remember which square a click would act on (shown as a bright square)
    void hoverAt(double mx, double my)
    {
        hoverR = hoverC = -1;
        if (!humanCanMove()) return;
        PickInfo pk = decide((float)mx, (float)my);
        if (pk.action != PICK_NONE) { hoverR = pk.r; hoverC = pk.c; }
    }

    void clearHover() { hoverR = hoverC = -1; }

    // left click on the board
    void clickAt(double mxd, double myd)
    {
        if (inMenu || animActive || battleActive || legal.empty()) return;
        if (vsComputer && state.turn == aiColor)
        {
            say("PLEASE WAIT", std::string("The computer is thinking (") + aiAlgorithmName(aiLevel) + ").", 0, 3.0f);
            return;
        }

        float mx = (float)mxd, my = (float)myd;
        PickInfo pk = decide(mx, my);

        // what the game saw (shows in the black console window)
        std::cout << "[click] soldier: ";
        if (pk.sR >= 0) std::cout << pieceName(state.sq[pk.sR][pk.sC].type) << " on " << squareName(pk.sR, pk.sC);
        else std::cout << "none";
        std::cout << "   floor: " << (pk.gR >= 0 ? squareName(pk.gR, pk.gC) : std::string("none")) << std::endl;

        if (pk.action == PICK_MOVE) { playMoveTo(pk.r, pk.c); return; }
        if (pk.action == PICK_SELECT) { selectPiece(pk.r, pk.c); return; }
        if (pk.action == PICK_DESELECT) { clearSelection(); return; }

        // nothing happened: explain why
        if (selR >= 0)
        {
            int tr = -1, tc = -1;
            if (pk.sR >= 0) { tr = pk.sR; tc = pk.sC; }
            else if (pk.gR >= 0) { tr = pk.gR; tc = pk.gC; }
            if (tr >= 0) explainIllegalTarget(tr, tc);
            else clearSelection();
        }
        else if (pk.sR >= 0 || (pk.gR >= 0 && state.sq[pk.gR][pk.gC].type != PIECE_NONE))
        {
            say("SELECT YOUR OWN SOLDIER",
                std::string("It is the ") + armyWord(state.turn) + " army's turn. Click one of your own soldiers first, then click the square where it should go.", 0);
        }
    }

    // right mouse button: forget the selected soldier
    void deselect()
    {
        if (animActive || battleActive) return;
        clearSelection();
    }

    // ---- start screen ----
    void showMenu()
    {
        inMenu = true;
        newGame(false, aiLevel);       // a fresh board as the backdrop of the menu
    }

    void startPlaying(bool vs, int depth)
    {
        inMenu = false;
        newGame(vs, depth);
    }

    // ---- information for the on-screen panels (Hud.h) ----
    bool isGameOver() const { return !inMenu && (kingSlain >= 0 || legal.empty()); }
    bool isAnimating() const { return animActive; }
    bool isThinking() const { return aiThinking; }
    int currentTurn() const { return state.turn; }
    bool isInCheck() const { return !inMenu && !animActive && !battleActive && kingSlain < 0 && !legal.empty() && inCheck(state, state.turn); }
    bool vsAI() const { return vsComputer; }
    int level() const { return aiLevel; }
    const char* levelText() const { return aiLevelName(aiLevel); }
    const char* algorithmText() const { return aiAlgorithmName(aiLevel); }

    const std::string& sideTitle() const { return msgTitle; }
    const std::string& sideText() const { return msgText; }
    int sideKind() const { return msgKind; }
    float sideAlpha() const
    {
        if (msgLeft <= 0.0f) return 0.0f;
        return glm::clamp(msgAge / 0.25f, 0.0f, 1.0f) * glm::clamp(msgLeft / 0.6f, 0.0f, 1.0f);
    }

    std::string resultHeadline() const
    {
        if (kingSlain >= 0)
            return std::string("THE ") + (kingSlain == TEAM_WHITE ? "BLUE" : "RED") + " KING IS DEAD - " +
                   (kingSlain == TEAM_WHITE ? "RED" : "BLUE") + " ARMY WINS!";
        if (legal.empty() == false) return "";
        if (inCheck(state, state.turn))
            return std::string("CHECKMATE - ") + (state.turn == TEAM_WHITE ? "RED" : "BLUE") + " ARMY WINS!";
        return "STALEMATE - THE GAME IS A DRAW";
    }

    std::string resultReason() const
    {
        if (kingSlain >= 0) return kingReason;
        if (legal.empty() == false) return "";
        std::string loser = (state.turn == TEAM_WHITE) ? "Blue" : "Red";
        if (inCheck(state, state.turn))
            return "The " + loser + " king is under attack and there is no way out: it cannot move to a safe square, "
                   "no soldier can block the attack, and none can capture the attacker.";
        return "The " + loser + " army has no legal move, but its king is not under attack. "
               "That is a stalemate, so nobody wins.";
    }

    bool cinematicShot(Shot& s) const
    {
        if (!cinematic) return false;

        float w;
        if (animActive && animCapture)
        {
            float in = animFromBattle ? 1.0f : smooth01(animT / 0.8f);      // already zoomed in after a keyboard battle
            float out;
            if (animLose) out = 1.0f - smooth01((animT - (attackPhase - 0.5f)) / 0.5f);   // nobody walks: leave earlier
            else out = 1.0f - smooth01((animT - attackPhase) / (moveDur * 0.9f));          // fades out while the winner walks in
            w = in * out;
        }
        else if (battleActive || battleCamW > 0.001f)
            w = smooth01(battleCamW);                                       // zoom in on the two fighters during the keyboard battle
        else
            return false;
        if (w < 0.001f) return false;

        const Move& cm = animActive ? animMove : battleMove;
        V3 from(cm.c1 - 3.5f, 0.0f, cm.r1 - 3.5f);
        V3 to(cm.capC - 3.5f, 0.0f, cm.capR - 3.5f);
        V3 diff = to - from;
        float sep = glm::length(diff);
        if (sep < 1e-4f) return false;

        s.weight = w;
        s.focus = (from + to) * 0.5f + V3(0.0f, 0.85f, 0.0f);
        s.fightDir = glm::normalize(diff);
        s.distance = glm::clamp(3.4f + sep * 1.15f, 4.2f, 11.0f);
        s.fov = 36.0f;
        s.shake = 0.0f;
        if (animActive && animT > hitT && animT < hitT + 0.4f) s.shake = 1.0f - (animT - hitT) / 0.4f;
        return true;
    }

    void init(GLFWwindow* w, Renderer* renderer)
    {
        window = w;
        rd = renderer;
        newGame(vsComputer, aiLevel);
    }

    void restart() { newGame(vsComputer, aiLevel); }

    void newGame(bool vs, int level)
    {
        vsComputer = vs;
        aiLevel = aiClampLevel(level);
        aiColor = TEAM_BLACK;               // you play Blue (white), the computer plays Red
        setupGame(state);
        animActive = false;
        hasLast = false;
        postMoveT = 10.0f;
        aiGeneration++;                     // throw away any search that is still running
        battleActive = false;               // no keyboard battle in a new game
        battle.reset();
        battleCamW = 0.0f;
        animLose = false;
        animFromBattle = false;
        kingSlain = -1;
        easeR = easeC = -1;
        msgLeft = 0.0f;
        clearSelection();
        refreshLegal();
        announceState();
        maybeStartAI();
    }

    // Call once per frame
    void update(float dt)
    {
        gameTime += dt;

        if (aiThinking && aiDone)
        {
            aiThread.join();
            aiThinking = false;
            bool valid = (aiJobGen == aiGeneration) && vsComputer && !animActive && !battleActive &&
                         !legal.empty() && state.turn == aiColor;
            if (valid)
            {
                char info[160];
                std::snprintf(info, sizeof(info), "%s looked at %lld positions, %d move%s ahead.",
                              aiAlgorithmName(aiLevel), aiNodes, aiSearchDepth(aiLevel), aiSearchDepth(aiLevel) == 1 ? "" : "s");
                say("COMPUTER", info, 0, 6.0f);
                requestMove(aiResult);
            }
            else maybeStartAI();
        }

        // keyboard battle: runs while the pieces stand still, the camera zooms in on the fighters
        if (battleActive)
        {
            battle.update(dt);
            battleCamW = std::min(1.0f, battleCamW + dt / 0.8f);
            if (battle.finished()) endBattle();
        }
        else if (!animActive && battleCamW > 0.0f)
            battleCamW = std::max(0.0f, battleCamW - dt / 0.4f);

        postMoveT += dt;
        msgAge += dt;
        if (msgLeft > 0.0f) msgLeft -= dt;

        if (animActive)
        {
            float speed = 1.0f;     // slow motion around the moment of impact
            if (cinematic && animCapture && animT > hitT - 0.1f && animT < hitT + 0.7f) speed = 0.35f;
            animT += dt * speed;
            float total = (animCapture ? attackPhase : 0.0f) + (animLose ? 0.0f : moveDur);   // a lost attack ends with the death
            if (animT >= total) finishMove();
        }
    }

    // Must be called before the window closes (waits for the AI thread)
    void shutdown()
    {
        if (aiThread.joinable()) aiThread.join();
    }

    void draw(Renderer& r_)
    {
        Renderer& R = r_;
        glm::mat4 id(1.0f);

        V3 lightSquare(0.93f, 0.85f, 0.70f);
        V3 darkSquare(0.45f, 0.28f, 0.15f);
        V3 selectColor(0.30f, 0.80f, 0.35f);
        V3 moveColor(0.55f, 0.85f, 0.45f);
        V3 captureColor(0.95f, 0.30f, 0.25f);
        V3 lastColor(0.90f, 0.80f, 0.20f);
        V3 checkColor(0.95f, 0.15f, 0.15f);

        R.commitBlobs();          // shadows from the previous frame's soldier positions
        drawCastle(R, gameTime);

        bool kingInCheck = !animActive && inCheck(state, state.turn);

        // ---- the squares of the board (the floor of the hall) ----

        for (int r = 0; r < 8; r++)
        {
            for (int c = 0; c < 8; c++)
            {
                V3 color = ((r + c) % 2 == 0) ? lightSquare : darkSquare;

                if (hasLast && ((r == lastMove.r1 && c == lastMove.c1) || (r == lastMove.r2 && c == lastMove.c2)))
                    color = color * 0.6f + lastColor * 0.4f;

                if (kingInCheck && state.sq[r][c].type == PIECE_KING && state.sq[r][c].color == state.turn)
                    color = checkColor;

                if (r == selR && c == selC)
                    color = selectColor;
                else if (legalTarget[r][c])
                    color = captureTarget[r][c] ? captureColor : moveColor;

                if (battleActive)                                    // the two fighters of the keyboard battle
                {
                    float pulse = 0.8f + 0.2f * std::sin(gameTime * 6.0f);
                    if (r == battleMove.r1 && c == battleMove.c1) color = V3(1.0f, 0.55f, 0.10f) * pulse;
                    if (r == battleMove.capR && c == battleMove.capC) color = V3(0.95f, 0.15f, 0.15f) * pulse;
                }

                if (r == hoverR && c == hoverC)
                    color = color * 0.65f + V3(1.0f) * 0.35f;       // the square a click would act on

                R.box(id, V3(c - 3.5f, 0.0f, r - 3.5f), V3(1.0f, 0.1f, 1.0f), color);
            }
        }

        // ---- animation setup ----
        float fightEnd = (animActive && animCapture) ? attackPhase : 0.0f;   // fight happens first, then the walk
        float shootAngle = 0.0f, moveAngle = 0.0f, victimFace = 0.0f;
        V3 shootDir(0.0f, 0.0f, 1.0f);
        if (animActive)
        {
            float mdx = (float)(animMove.c2 - animMove.c1);
            float mdz = (float)(animMove.r2 - animMove.r1);
            moveAngle = std::atan2(mdx, mdz);
            if (animCapture)
            {
                float sdx = (float)(animMove.capC - animMove.c1);
                float sdz = (float)(animMove.capR - animMove.r1);
                shootAngle = std::atan2(sdx, sdz);
                victimFace = std::atan2(-sdx, -sdz);          // the victim turns to face the attacker
                shootDir = glm::normalize(V3(sdx, 0.0f, sdz));
            }
        }
        float walkTime = animT - fightEnd;
        float walkS = animActive ? glm::clamp(walkTime / moveDur, 0.0f, 1.0f) : 0.0f;

        // ---- pieces ----
        muzzleValid = false;
        for (int r = 0; r < 8; r++)
        {
            for (int c = 0; c < 8; c++)
            {
                Piece p = state.sq[r][c];
                if (p.type == PIECE_NONE) continue;

                V3 pos(c - 3.5f, 0.05f, r - 3.5f);
                float defaultAngle = (p.color == TEAM_WHITE) ? glm::radians(180.0f) : 0.0f;
                float angle = defaultAngle;
                glm::mat4 base(1.0f);

                // every soldier idles by default (each one a little out of sync)
                float idleT = gameTime + (float)(r * 8 + c) * 0.37f;
                int clip = CLIP_IDLE;
                float clipTime = idleT;
                // the animation we are blending away from (for smooth transitions)
                int prevClip = -1;
                float prevTime = 0.0f;
                float prevW = 0.0f;

                bool isMover = animActive && r == animMove.r1 && c == animMove.c1;
                bool isRook = animActive && animMove.rookFromC >= 0 && r == animMove.r1 && c == animMove.rookFromC;
                bool isVictim = animActive && animCapture && r == animMove.capR && c == animMove.capC;

                if (isMover)
                {
                    if (animT < fightEnd)
                    {
                        angle = angleLerp(defaultAngle, shootAngle, smooth01(animT / 0.30f));   // turn to the enemy
                        clip = attackClip;
                        clipTime = animT;
                        prevClip = CLIP_IDLE;
                        prevTime = idleT;
                        prevW = 1.0f - smooth01(animT / 0.25f);
                    }
                    else
                    {
                        float t = smooth01(walkTime / 0.25f);
                        float fromAngle = animCapture ? shootAngle : defaultAngle;
                        angle = angleLerp(fromAngle, moveAngle, t);                              // turn to walk
                        V3 target(animMove.c2 - 3.5f, 0.05f, animMove.r2 - 3.5f);
                        pos = pos + (target - pos) * walkS;
                        if (!R.hasClip(p.type, CLIP_WALK))
                        {
                            float hop = (p.type == PIECE_KNIGHT) ? 0.6f : 0.2f;
                            pos.y += std::sin(3.14159265f * walkS) * hop;
                        }
                        clip = CLIP_WALK;
                        clipTime = walkTime;
                        prevClip = animCapture ? attackClip : (int)CLIP_IDLE;
                        prevTime = animCapture ? 1000.0f : idleT;                                // end pose of the fight
                        prevW = 1.0f - t;
                    }
                    base = glm::translate(id, pos);
                    base = glm::rotate(base, angle, V3(0.0f, 1.0f, 0.0f));
                }
                else if (isRook)
                {
                    V3 target(animMove.rookToC - 3.5f, 0.05f, r - 3.5f);
                    pos = pos + (target - pos) * walkS;
                    if (!R.hasClip(p.type, CLIP_WALK)) pos.y += std::sin(3.14159265f * walkS) * 0.2f;
                    clip = CLIP_WALK;
                    clipTime = walkTime;
                    prevClip = CLIP_IDLE;
                    prevTime = idleT;
                    prevW = 1.0f - smooth01(walkTime / 0.25f);
                    base = glm::translate(id, pos);
                    base = glm::rotate(base, angle, V3(0.0f, 1.0f, 0.0f));
                }
                else if (isVictim)
                {
                    if (animT >= fightEnd) continue;             // removed once the winner starts walking

                    angle = angleLerp(defaultAngle, victimFace, smooth01((animT - 0.1f) / 0.4f));
                    if (animT < hitT)
                    {
                        base = glm::translate(id, pos);          // still standing, waiting to be hit
                        base = glm::rotate(base, angle, V3(0.0f, 1.0f, 0.0f));
                    }
                    else if (useDeathClip)
                    {
                        clip = CLIP_DEATH;                       // real death animation (stays on the ground)
                        clipTime = animT - hitT;
                        prevClip = CLIP_IDLE;
                        prevTime = idleT;
                        prevW = 1.0f - smooth01(clipTime / 0.2f);
                        base = glm::translate(id, pos);
                        base = glm::rotate(base, angle, V3(0.0f, 1.0f, 0.0f));
                    }
                    else
                    {
                        float f = glm::clamp((animT - hitT) / deathDur, 0.0f, 1.0f);   // simple tip-over
                        V3 axis(shootDir.z, 0.0f, -shootDir.x);
                        base = glm::translate(id, pos + V3(0.0f, 0.3f * f, 0.0f));
                        base = glm::rotate(base, glm::radians(90.0f) * f, axis);
                        base = glm::rotate(base, angle, V3(0.0f, 1.0f, 0.0f));
                    }
                }
                else
                {
                    // the winner of the last move eases back into its idle pose
                    if (!animActive && postMoveT < 0.4f && r == easeR && c == easeC)
                    {
                        float t = smooth01(postMoveT / 0.30f);
                        angle = angleLerp(easeAngle, defaultAngle, t);
                        prevClip = easeClip;
                        prevTime = easeTime;
                        prevW = 1.0f - t;
                    }
                    base = glm::translate(id, pos);
                    base = glm::rotate(base, angle, V3(0.0f, 1.0f, 0.0f));
                }

                R.addBlob(pos);
                bool wantMuzzle = isMover && animCapture && animT < fightEnd && !melee;
                V3 muzzleTmp(0.0f);
                bool gotMuzzle = R.soldier(p, base, clip, clipTime, prevClip, prevTime, prevW, wantMuzzle ? &muzzleTmp : NULL);
                if (wantMuzzle && gotMuzzle) { muzzleWorld = muzzleTmp; muzzleValid = true; }
            }
        }

        // ---- gunfire (shooting captures) and impact flash (melee captures) ----
        if (animActive && animCapture && animT < attackPhase)
        {
            Piece shooter = state.sq[animMove.r1][animMove.c1];
            float s = Renderer::pieceScale(shooter.type);
            V3 from(animMove.c1 - 3.5f, 0.05f, animMove.r1 - 3.5f);
            V3 victim(animMove.capC - 3.5f, 0.05f, animMove.capR - 3.5f);

            if (melee)
            {
                if (animT > hitT && animT < hitT + 0.12f)
                    R.box(glm::translate(id, victim + V3(0.0f, 0.8f, 0.0f)), V3(0.0f), V3(0.35f), V3(1.0f, 0.7f, 0.2f), 1.0f);
            }
            else
            {
                V3 mo = R.muzzleOffset();
                glm::mat4 rot = glm::rotate(id, shootAngle, V3(0.0f, 1.0f, 0.0f));
                glm::vec4 m4 = rot * glm::vec4(mo.x * s, mo.y * s, mo.z * s, 1.0f);
                V3 muzzle = muzzleValid ? muzzleWorld : from + V3(m4.x, m4.y, m4.z);   // the real gun barrel if we have it
                V3 hitPoint = victim + V3(0.0f, 0.7f, 0.0f);

                if (animT > fireT - 0.03f && animT < fireT + 0.12f)
                    R.box(glm::translate(id, muzzle), V3(0.0f), V3(0.2f), V3(1.0f, 0.85f, 0.2f), 1.0f);

                if (animT > fireT && animT < hitT)
                {
                    float tb = (animT - fireT) / (hitT - fireT);
                    V3 bpos = muzzle + (hitPoint - muzzle) * tb;
                    R.box(glm::translate(id, bpos) * rot, V3(0.0f), V3(0.06f, 0.06f, 0.30f), V3(1.0f, 0.9f, 0.3f), 1.0f);
                }
            }

            // sparks flying off the victim at the moment of impact
            float age = animT - hitT;
            if (age > 0.0f && age < 0.4f)
            {
                V3 hitP = victim + V3(0.0f, 0.8f, 0.0f);
                float size = 0.06f * (1.0f - age / 0.4f);
                for (int i = 0; i < 10; i++)
                {
                    float a = (float)i * 0.62832f;
                    V3 vel(std::cos(a) * 1.6f, 1.3f + 0.5f * std::sin((float)i * 1.7f), std::sin(a) * 1.6f);
                    V3 sp = hitP + vel * age - V3(0.0f, 4.0f * age * age, 0.0f);
                    R.box(glm::translate(id, sp), V3(0.0f), V3(size), V3(1.0f, 0.8f, 0.3f), 1.0f);
                }
            }
        }

        // ---- floating red marker above every enemy the selected soldier can capture ----
        if (!animActive)
        {
            float bob = std::sin(gameTime * 5.0f) * 0.08f;
            for (int r = 0; r < 8; r++)
                for (int c = 0; c < 8; c++)
                    if (captureTarget[r][c])
                        R.box(id, V3(c - 3.5f, 2.1f + bob, r - 3.5f), V3(0.24f), V3(1.0f, 0.15f, 0.10f), 1.0f);
        }
    }

private:
    GLFWwindow* window = NULL;
    Renderer* rd = NULL;
    float gameTime = 0.0f;
    // camera matrices of this frame (used to find what is under the mouse)
    glm::mat4 viewProj, invViewProj;
    float vw = 1200.0f, vh = 800.0f, vfov = 45.0f;

    // message shown on the side of the screen
    std::string msgTitle, msgText;
    int msgKind = 0;                         // 0 = information, 1 = warning
    float msgLeft = 0.0f, msgAge = 0.0f;
    int hoverR = -1, hoverC = -1;            // square under the cursor that a click would act on
    V3 muzzleWorld;                          // where the gun barrel is this frame (animated characters)
    bool muzzleValid = false;

    GameState state;
    std::vector<Move> legal;                 // legal moves for the side to move
    int selR = -1, selC = -1;
    bool legalTarget[8][8];
    bool captureTarget[8][8];

    // ---- the move being played ----
    bool animActive = false;
    bool animCapture = false;
    Move animMove;
    float animT = 0.0f;

    // timeline of a capture:  [0 .. attackPhase] fight, then [.. + moveDur] winner walks in
    //   fireT = bullet leaves the gun     hitT = victim is hit and starts to die
    bool melee = false;                      // close-range fight instead of shooting
    int attackClip = CLIP_SHOOT;
    bool useDeathClip = false;
    float attackPhase = 0.9f;
    float fireT = 0.15f;
    float hitT = 0.5f;
    float deathDur = 0.4f;
    float moveDur = 0.6f;

    // ---- keyboard battle state ----
    KeyBattle battle;
    bool battleActive = false;
    Move battleMove;                         // the capture that is being fought for
    float battleCamW = 0.0f;                 // 0..1 how far the camera has zoomed in on the fighters
    bool animLose = false;                   // the animation is "defender kills the attacker"
    bool animFromBattle = false;             // the animation follows a keyboard battle (camera is already zoomed in)
    Move animOrig;                           // lost battle: the attack that failed
    int kingSlain = -1;                      // colour of a king that died in a battle (-1 = none)
    std::string kingReason;

    // the soldier that eases back to idle after a move
    int easeR = -1, easeC = -1;
    int easeClip = CLIP_WALK;
    float easeTime = 0.0f, easeAngle = 0.0f;

    bool hasLast = false;
    Move lastMove;
    float postMoveT = 10.0f;                 // seconds since the last move finished (smooth arrival)
    float lastMoveAngle = 0.0f;
    float lastWalkTime = 0.0f;

    static float smooth01(float x)
    {
        x = glm::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    // turn from angle a to angle b the short way round
    static float angleLerp(float a, float b, float t)
    {
        float d = std::fmod(b - a, 6.2831853f);
        if (d > 3.14159265f) d -= 6.2831853f;
        if (d < -3.14159265f) d += 6.2831853f;
        return a + d * t;
    }

    // computer opponent runs on its own thread so the window never freezes
    int aiColor = TEAM_BLACK;
    std::thread aiThread;
    std::atomic<bool> aiDone{false};
    bool aiThinking = false;
    Move aiResult;
    long long aiNodes = 0;                   // positions the last search looked at
    int aiGeneration = 0;
    int aiJobGen = 0;

    bool humanCanMove() const
    {
        if (inMenu || animActive || battleActive || legal.empty()) return false;
        if (vsComputer && state.turn == aiColor) return false;
        return true;
    }

    void clearSelection()
    {
        selR = selC = -1;
        for (int r = 0; r < 8; r++)
            for (int c = 0; c < 8; c++)
            {
                legalTarget[r][c] = false;
                captureTarget[r][c] = false;
            }
    }

    void refreshLegal() { generateLegalMoves(state, legal); }

    static std::string squareName(int r, int c)
    {
        std::string s;
        s += (char)('a' + c);
        s += (char)('0' + (8 - r));
        return s;
    }

    static const char* pieceName(int type)
    {
        switch (type)
        {
        case PIECE_PAWN:   return "pawn";
        case PIECE_ROOK:   return "rook";
        case PIECE_KNIGHT: return "knight";
        case PIECE_BISHOP: return "bishop";
        case PIECE_QUEEN:  return "queen";
        case PIECE_KING:   return "king";
        }
        return "empty";
    }

    static const char* armyWord(int color) { return (color == TEAM_WHITE) ? "Blue" : "Red"; }

    enum PickAction { PICK_NONE = 0, PICK_SELECT, PICK_MOVE, PICK_DESELECT };

    struct PickInfo
    {
        int action;
        int r, c;          // the square the action is about
        int sR, sC;        // soldier under the cursor (-1 = none)
        int gR, gC;        // board square under the cursor (-1 = none)
    };

    // ---------- finding what is under the mouse ----------

    // screen position (pixels) of a point in the world; depth = distance from the camera
    bool project(const V3& p, float& sx, float& sy, float& depth) const
    {
        glm::vec4 cl = viewProj * glm::vec4(p.x, p.y, p.z, 1.0f);
        if (cl.w <= 0.001f) return false;
        sx = (cl.x / cl.w * 0.5f + 0.5f) * vw;
        sy = (1.0f - (cl.y / cl.w * 0.5f + 0.5f)) * vh;
        depth = cl.w;
        return true;
    }

    // the board square under the mouse (ray from the camera hitting the board)
    bool groundSquare(float mx, float my, int& r, int& c) const
    {
        float x = 2.0f * mx / vw - 1.0f;
        float y = 1.0f - 2.0f * my / vh;
        glm::vec4 n4 = invViewProj * glm::vec4(x, y, -1.0f, 1.0f);
        glm::vec4 f4 = invViewProj * glm::vec4(x, y, 1.0f, 1.0f);
        n4 /= n4.w;
        f4 /= f4.w;
        V3 o(n4.x, n4.y, n4.z);
        V3 d = V3(f4.x, f4.y, f4.z) - o;
        if (std::fabs(d.y) < 1e-6f) return false;
        float t = (0.05f - o.y) / d.y;
        if (t <= 0.0f) return false;
        V3 h = o + d * t;
        c = (int)std::floor(h.x + 4.0f);
        r = (int)std::floor(h.z + 4.0f);
        return r >= 0 && r < 8 && c >= 0 && c < 8;
    }

    static float distToSegment(float px, float py, float ax, float ay, float bx, float by)
    {
        float dx = bx - ax, dy = by - ay;
        float len2 = dx * dx + dy * dy;
        float t = (len2 > 1e-6f) ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0.0f;
        t = glm::clamp(t, 0.0f, 1.0f);
        float cx = ax + t * dx, cy = ay + t * dy;
        return std::sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy));
    }

    // The soldier you are pointing at, judged on the SCREEN: every soldier counts as a fat "capsule"
    // from its feet to its head, so you can click anywhere on its body (generous, and it matches what you see).
    // onlyTargets = look only at soldiers standing on highlighted squares (enemies you can capture).
    bool soldierAt(float mx, float my, bool onlyTargets, int& outR, int& outC) const
    {
        float bestScore = 1e30f, bestDepth = 1e30f;
        bool found = false;
        float tanHalf = std::tan(glm::radians(vfov * 0.5f));
        for (int r = 0; r < 8; r++)
        {
            for (int c = 0; c < 8; c++)
            {
                const Piece& p = state.sq[r][c];
                if (p.type == PIECE_NONE) continue;
                if (onlyTargets && !legalTarget[r][c]) continue;

                float ps = Renderer::pieceScale(p.type);
                V3 feet(c - 3.5f, 0.05f, r - 3.5f);
                V3 head(c - 3.5f, 0.05f + 1.5f * ps, r - 3.5f);
                float fx, fy, fd, hx, hy, hd;
                if (!project(feet, fx, fy, fd) || !project(head, hx, hy, hd)) continue;

                float pxPerUnit = 0.5f * vh / (tanHalf * fd);
                float radius = 0.45f * pxPerUnit;
                if (radius < 16.0f) radius = 16.0f;
                float dist = distToSegment(mx, my, fx, fy, hx, hy);
                if (dist > radius) continue;

                float score = dist / radius;
                if (score < bestScore - 0.12f || (score < bestScore + 0.12f && fd < bestDepth))
                {
                    bestScore = score;
                    bestDepth = fd;
                    outR = r;
                    outC = c;
                    found = true;
                }
            }
        }
        return found;
    }

    // What would a click at this screen position do?
    PickInfo decide(float mx, float my) const
    {
        PickInfo pk;
        pk.action = PICK_NONE;
        pk.r = pk.c = pk.sR = pk.sC = pk.gR = pk.gC = -1;

        groundSquare(mx, my, pk.gR, pk.gC);
        soldierAt(mx, my, false, pk.sR, pk.sC);

        if (selR >= 0)
        {
            int lR = -1, lC = -1;
            if (soldierAt(mx, my, true, lR, lC))                           // an enemy that can be captured
            { pk.action = PICK_MOVE; pk.r = lR; pk.c = lC; return pk; }
            if (pk.gR >= 0 && legalTarget[pk.gR][pk.gC])                   // a highlighted square
            { pk.action = PICK_MOVE; pk.r = pk.gR; pk.c = pk.gC; return pk; }
        }

        int sR = -1, sC = -1;                                              // one of my soldiers
        if (pk.sR >= 0 && state.sq[pk.sR][pk.sC].color == state.turn) { sR = pk.sR; sC = pk.sC; }
        else if (pk.gR >= 0 && state.sq[pk.gR][pk.gC].type != PIECE_NONE && state.sq[pk.gR][pk.gC].color == state.turn)
        { sR = pk.gR; sC = pk.gC; }
        if (sR >= 0)
        {
            pk.action = (sR == selR && sC == selC) ? PICK_DESELECT : PICK_SELECT;   // click the selected one again = deselect
            pk.r = sR; pk.c = sC;
        }
        return pk;
    }

    // ---------- messages on the side of the screen ----------
    void say(const std::string& title, const std::string& text, int kind, float seconds = 7.0f)
    {
        msgTitle = title;
        msgText = text;
        msgKind = kind;
        msgLeft = seconds;
        msgAge = 0.0f;
    }

    static std::string ruleText(int type)
    {
        switch (type)
        {
        case PIECE_PAWN:   return "Pawns move forward one square (two from their starting row) and capture one square diagonally forward. They cannot move or capture backwards.";
        case PIECE_ROOK:   return "Rooks move any number of squares in a straight line (forwards, backwards or sideways), but not through other soldiers.";
        case PIECE_KNIGHT: return "Knights move in an L shape: two squares in one direction and one square to the side. They are the only soldiers that can jump over others.";
        case PIECE_BISHOP: return "Bishops move any number of squares diagonally, but not through other soldiers.";
        case PIECE_QUEEN:  return "The queen moves any number of squares in a straight line or diagonally, but not through other soldiers.";
        case PIECE_KING:   return "The king moves one square in any direction, and never onto a square that is under attack.";
        }
        return "";
    }

    // you selected a soldier that has no legal move: say why
    void explainBlockedPiece(int r, int c)
    {
        std::string name = pieceName(state.sq[r][c].type);
        if (inCheck(state, state.turn))
        {
            say("YOUR KING IS IN CHECK",
                "You must move the king, block the attack, or capture the attacker. This " + name +
                " can do none of those, so it cannot move. Select a soldier that can.", 1, 9.0f);
            return;
        }
        std::vector<Move> pseudo;
        generatePseudoMoves(state, pseudo);
        bool hasPseudo = false;
        for (size_t i = 0; i < pseudo.size(); i++)
            if (pseudo[i].r1 == r && pseudo[i].c1 == c) hasPseudo = true;
        if (hasPseudo)
            say("THIS SOLDIER IS PINNED",
                "If this " + name + " moves, your king would be exposed to capture. Every move it has is illegal.", 1, 8.0f);
        else
            say("NO MOVES AVAILABLE", "This " + name + " is blocked and has no moves right now.", 0, 6.0f);
    }

    // you clicked a square that is not a legal target for the selected soldier: say why
    void explainIllegalTarget(int tr, int tc)
    {
        const Piece& sp = state.sq[selR][selC];
        std::string name = pieceName(sp.type);

        std::vector<Move> pseudo;
        generatePseudoMoves(state, pseudo);
        bool moveRule = false;
        for (size_t i = 0; i < pseudo.size(); i++)
            if (pseudo[i].r1 == selR && pseudo[i].c1 == selC && pseudo[i].r2 == tr && pseudo[i].c2 == tc) moveRule = true;

        if (moveRule)
        {
            if (inCheck(state, state.turn))
                say("YOUR KING IS STILL IN CHECK",
                    "That move does not stop the attack on your king. You must move the king, block the attack, or capture the attacker.", 1, 8.0f);
            else
                say("ILLEGAL MOVE", "That move would leave your king exposed to capture, so it is not allowed.", 1, 8.0f);
        }
        else
            say("THE " + upper(name) + " CANNOT GO THERE", ruleText(sp.type), 0, 9.0f);
    }

    static std::string upper(std::string s)
    {
        for (size_t i = 0; i < s.size(); i++)
            if (s[i] >= 'a' && s[i] <= 'z') s[i] = (char)(s[i] - 'a' + 'A');
        return s;
    }

    // checkmate / stalemate / check announcements
    void announceState()
    {
        if (inMenu || kingSlain >= 0) return;
        if (legal.empty())
        {
            say(inCheck(state, state.turn) ? "CHECKMATE" : "STALEMATE", resultReason(), inCheck(state, state.turn) ? 1 : 0, 600.0f);
            return;
        }
        if (inCheck(state, state.turn))
        {
            if (vsComputer && state.turn == aiColor)
                say("CHECK!", "The Red king is under attack.", 1, 6.0f);
            else
                say("CHECK!", std::string(armyWord(state.turn)) + " king is under attack. You must move the king, block the attack, or capture the attacker.", 1, 9.0f);
        }
    }

    void selectPiece(int r, int c)
    {
        clearSelection();
        selR = r; selC = c;
        int count = 0;
        for (size_t i = 0; i < legal.size(); i++)
        {
            if (legal[i].r1 == r && legal[i].c1 == c)
            {
                legalTarget[legal[i].r2][legal[i].c2] = true;
                if (legal[i].capR >= 0) captureTarget[legal[i].r2][legal[i].c2] = true;
                count++;
            }
        }
        if (count == 0) explainBlockedPiece(r, c);
    }

    void playMoveTo(int r, int c)
    {
        for (size_t i = 0; i < legal.size(); i++)
        {
            if (legal[i].r1 == selR && legal[i].c1 == selC && legal[i].r2 == r && legal[i].c2 == c)
            {
                requestMove(legal[i]);
                return;
            }
        }
        clearSelection();
    }

    // Works out how long each part of the move takes, from the real clip lengths
    void computeTimeline()
    {
        int moverType = state.sq[animMove.r1][animMove.c1].type;
        int victimType = animCapture ? state.sq[animMove.capR][animMove.capC].type : (int)PIECE_NONE;

        bool walkClip = (rd != NULL) && rd->hasClip(moverType, CLIP_WALK);
        moveDur = walkClip ? 0.9f : 0.6f;

        useDeathClip = animCapture && (rd != NULL) && rd->hasClip(victimType, CLIP_DEATH);
        melee = false;
        attackClip = CLIP_SHOOT;
        fireT = 0.15f; hitT = 0.5f; deathDur = 0.4f; attackPhase = 0.9f;
        if (!animCapture) return;

        int dist = std::abs(animMove.capR - animMove.r1);
        int distC = std::abs(animMove.capC - animMove.c1);
        if (distC > dist) dist = distC;
        melee = (dist <= 1) && (rd != NULL) && rd->hasClip(moverType, CLIP_MELEE);
        attackClip = melee ? CLIP_MELEE : CLIP_SHOOT;

        float attackDur = 0.9f;
        if (rd != NULL && rd->hasClip(moverType, attackClip))
        {
            attackDur = glm::clamp(rd->clipDuration(moverType, attackClip), 0.8f, 3.0f);
            fireT = attackDur * 0.40f;
            hitT = melee ? attackDur * 0.50f : fireT + 0.30f;
        }
        deathDur = useDeathClip ? glm::clamp(rd->clipDuration(victimType, CLIP_DEATH), 0.8f, 2.5f) : 0.4f;
        float deathShown = useDeathClip ? glm::min(deathDur, 1.6f) : 0.4f;
        attackPhase = glm::max(attackDur, hitT + deathShown);
    }

    void startMove(const Move& m, bool fromBattle = false)
    {
        animMove = m;
        animActive = true;
        animT = 0.0f;
        animCapture = (m.capR >= 0);
        animLose = false;
        animFromBattle = fromBattle;
        computeTimeline();
        clearSelection();
    }

    // The attacker LOST the keyboard battle: the defender kills him.
    // It is animated as "defender captures attacker" (the same shoot / melee / death animation),
    // but nobody walks afterwards - the defender stays on his square.
    void startLoseMove(const Move& m)
    {
        animOrig = m;
        animMove = makeMoveStruct(m.capR, m.capC, m.r1, m.c1, m.r1, m.c1);
        animActive = true;
        animT = 0.0f;
        animCapture = true;
        animLose = true;
        animFromBattle = true;
        computeTimeline();
        clearSelection();
    }

    void finishMove()
    {
        if (animLose) { finishLoseMove(); return; }

        lastMoveAngle = std::atan2((float)(animMove.c2 - animMove.c1), (float)(animMove.r2 - animMove.r1));
        lastWalkTime = moveDur;
        easeR = animMove.r2; easeC = animMove.c2;                 // the winner eases back into its idle pose
        easeClip = CLIP_WALK; easeTime = moveDur; easeAngle = lastMoveAngle;
        postMoveT = 0.0f;
        applyMove(state, animMove);
        lastMove = animMove;
        hasLast = true;
        animActive = false;
        animFromBattle = false;
        battleCamW = 0.0f;
        clearSelection();
        refreshLegal();
        announceState();
        maybeStartAI();
    }

    void finishLoseMove()
    {
        int ar = animMove.capR, ac = animMove.capC;               // the square of the dead attacker
        Piece dead = state.sq[ar][ac];
        Piece killer = state.sq[animMove.r1][animMove.c1];

        // the killer turns back to its idle pose
        easeR = animMove.r1; easeC = animMove.c1;
        easeClip = attackClip; easeTime = 1000.0f;                // end pose of its attack
        easeAngle = std::atan2((float)(ac - animMove.c1), (float)(ar - animMove.r1));
        postMoveT = 0.0f;

        // the attacker is gone, nobody moved, and the turn passes to the other army
        state.sq[ar][ac].type = PIECE_NONE;
        if (dead.type == PIECE_ROOK && ar == homeRow(dead.color))
        {
            if (ac == 7) state.castle[dead.color][0] = false;
            if (ac == 0) state.castle[dead.color][1] = false;
        }
        state.epR = state.epC = -1;
        state.turn = 1 - dead.color;

        lastMove = animOrig;
        hasLast = true;
        animActive = false;
        animLose = false;
        animFromBattle = false;
        battleCamW = 0.0f;
        clearSelection();

        // a king that dies = game over. A king left in check after its defender died is killed next move.
        kingSlain = -1;
        std::string who = std::string(armyWord(dead.color));
        std::string killerName = std::string(armyWord(killer.color)) + " " + pieceName(killer.type);
        if (dead.type == PIECE_KING)
        {
            kingSlain = dead.color;
            kingReason = "The " + who + " king attacked and lost the keyboard battle against the " + killerName + ".";
        }
        else if (inCheck(state, dead.color))
        {
            kingSlain = dead.color;
            kingReason = "The " + who + " " + pieceName(dead.type) + " lost its keyboard battle, and the " + who +
                         " king was still in check. The " + armyWord(killer.color) + " army takes the king.";
        }

        refreshLegal();
        if (kingSlain >= 0)
        {
            legal.clear();                                        // no more moves
            say("KING DOWN!", kingReason, 1, 600.0f);
            return;
        }

        say("ATTACK FAILED",
            std::string("The ") + who + " " + pieceName(dead.type) + " lost the keyboard battle and was killed by the " + killerName + ".",
            1, 7.0f);
        maybeStartAI();
    }

    // ---------- keyboard battle ----------
    static int battleLength(int victimType)       // more valuable target = longer sequence
    {
        switch (victimType)
        {
        case PIECE_PAWN:   return 4;
        case PIECE_KNIGHT: return 5;
        case PIECE_BISHOP: return 5;
        case PIECE_ROOK:   return 6;
        case PIECE_QUEEN:  return 7;
        }
        return 5;
    }

    // every move goes through here: a capture first needs a keyboard battle
    void requestMove(const Move& m)
    {
        if (keyBattleOn && m.capR >= 0) beginBattle(m);
        else startMove(m);
    }

    void beginBattle(const Move& m)
    {
        Piece atk = state.sq[m.r1][m.c1];
        Piece def = state.sq[m.capR][m.capC];
        // the computer plays its own side by itself; every human gets the keyboard
        bool atkHuman = !(vsComputer && atk.color == aiColor);
        bool defHuman = !(vsComputer && def.color == aiColor);
        float skill = glm::clamp(aiLevel / 2.0f, 0.0f, 1.0f);          // easy / medium / hard -> 0 / 0.5 / 1

        battle.start(atkHuman, defHuman, battleLength(def.type), skill);
        battle.attackerTeam = atk.color;
        battle.defenderTeam = def.color;
        battle.attackerName = upper(std::string(armyWord(atk.color)) + " " + pieceName(atk.type));
        battle.defenderName = upper(std::string(armyWord(def.color)) + " " + pieceName(def.type));
        if (vsComputer)
        {
            battle.attackerPlayer = atkHuman ? "YOU" : "THE COMPUTER";
            battle.defenderPlayer = defHuman ? "YOU" : "THE COMPUTER";
        }
        else
        {
            battle.attackerPlayer = upper(armyWord(atk.color)) + " PLAYER";
            battle.defenderPlayer = upper(armyWord(def.color)) + " PLAYER";
        }

        battleMove = m;
        battleActive = true;
        clearSelection();
        std::cout << "[battle] " << battle.attackerName << " attacks " << battle.defenderName
                  << " (" << battleLength(def.type) << " keys)" << std::endl;
    }

    void endBattle()
    {
        battleActive = false;
        if (battle.wasCancelled())               // the attacker chickened out: back to choosing a move
        {
            selectPiece(battleMove.r1, battleMove.c1);
            return;
        }
        bool attackerWins = battle.attackerWon();
        std::cout << "[battle] " << (attackerWins ? "attacker" : "defender") << " wins" << std::endl;
        if (attackerWins) startMove(battleMove, true);
        else startLoseMove(battleMove);
    }

    void maybeStartAI()
    {
        if (!vsComputer || aiThinking || animActive || battleActive || kingSlain >= 0) return;
        if (legal.empty() || state.turn != aiColor) return;

        if (aiThread.joinable()) aiThread.join();
        aiThinking = true;
        aiDone = false;
        aiJobGen = aiGeneration;

        GameState copy = state;
        int level = aiLevel;
        aiThread = std::thread([this, copy, level]()
        {
            long long nodes = 0;
            Move m = chooseMove(copy, level, &nodes);
            aiResult = m;
            aiNodes = nodes;
            aiDone = true;
        });
    }
};
