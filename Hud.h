// =====================================================================
//  Hud.h  -  everything drawn on top of the 3D scene:
//            the start menu (with the controls), the in-game panels,
//            the messages on the side and the game-over screen.
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

#include "UI.h"
#include "Game.h"
#include "BattleHud.h"

class Hud
{
public:
    enum MenuAction { MENU_NONE = 0, MENU_PLAY_AI, MENU_TWO_PLAYERS, MENU_DIFF_LEFT, MENU_DIFF_RIGHT, MENU_BATTLE_TOGGLE, MENU_QUIT };

    int menuIndex = 0;      // highlighted button: 0 play vs computer, 1 two players, 2 difficulty, 3 keyboard battle, 4 quit
    int difficulty = 1;     // computer level: 0 easy (hill climbing), 1 medium (minimax), 2 hard (alpha-beta)
    bool keyBattle = true;  // every capture starts a keyboard battle

    static int levelFor(int d) { return aiClampLevel(d); }

    void changeDifficulty(int delta)
    {
        difficulty = aiClampLevel(difficulty + delta);
    }

    // LEFT / RIGHT on the highlighted button
    void changeSelected(int delta)
    {
        if (menuIndex == 3) keyBattle = !keyBattle;
        else changeDifficulty(delta);
    }

    void menuMove(int delta) { menuIndex = (menuIndex + delta + 5) % 5; }

    // what pressing Enter does on the highlighted button
    int menuActivate() const
    {
        if (menuIndex == 0) return MENU_PLAY_AI;
        if (menuIndex == 1) return MENU_TWO_PLAYERS;
        if (menuIndex == 3) return MENU_BATTLE_TOGGLE;
        if (menuIndex == 4) return MENU_QUIT;
        return MENU_NONE;
    }

    // what a mouse click at (mx, my) does (uses the buttons drawn in the last frame)
    int menuActionAt(float mx, float my) const
    {
        for (int i = 0; i < 5; i++)
        {
            const Btn& b = btns[i];
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h)
            {
                if (i == 0) return MENU_PLAY_AI;
                if (i == 1) return MENU_TWO_PLAYERS;
                if (i == 2) return (mx < b.x + b.w * 0.5f) ? MENU_DIFF_LEFT : MENU_DIFF_RIGHT;
                if (i == 3) return MENU_BATTLE_TOGGLE;
                return MENU_QUIT;
            }
        }
        return MENU_NONE;
    }

    // ------------------------------------------------------------------
    //  START SCREEN
    // ------------------------------------------------------------------
    void drawMenu(UI& ui, int W, int H, float time, float mx, float my)
    {
        float u = (float)H / 800.0f;
        UIColor gold(1.0f, 0.82f, 0.30f), white(1.0f, 1.0f, 1.0f), lightBlue(0.65f, 0.80f, 1.0f);
        UIColor panel(0.04f, 0.05f, 0.09f, 0.86f);

        ui.rect(0.0f, 0.0f, (float)W, (float)H, UIColor(0.0f, 0.0f, 0.02f, 0.50f));

        float ts = S(9.0f, u);
        ui.textCentered(W * 0.5f, 34.0f * u, ts, "BATTLE CHESS 3D", gold);
        ui.textCentered(W * 0.5f, 34.0f * u + 9.0f * ts + 6.0f * u, S(3.0f, u), "THE WAR OF THE CASTLE", lightBlue);

        // ---- buttons (left) ----
        float bw = std::min(460.0f * u, W * 0.42f);
        float bh = 58.0f * u, gap = 14.0f * u;
        float bx = W * 0.05f, by = 235.0f * u;
        const char* labels[5] = { "PLAY VS COMPUTER", "TWO PLAYERS", "DIFFICULTY", "KEYBOARD BATTLE", "QUIT" };

        bool mouseMoved = (mx != lastMx || my != lastMy);
        lastMx = mx; lastMy = my;

        for (int i = 0; i < 5; i++)
        {
            btns[i].x = bx;
            btns[i].y = by + i * (bh + gap);
            btns[i].w = bw;
            btns[i].h = bh;
            if (mouseMoved && mx >= btns[i].x && mx <= btns[i].x + bw && my >= btns[i].y && my <= btns[i].y + bh)
                menuIndex = i;
        }

        for (int i = 0; i < 5; i++)
        {
            const Btn& b = btns[i];
            bool sel = (menuIndex == i);
            ui.rect(b.x, b.y, b.w, b.h, sel ? UIColor(0.22f, 0.17f, 0.05f, 0.93f) : panel);
            ui.frame(b.x, b.y, b.w, b.h, std::max(2.0f, 2.0f * u), sel ? gold : UIColor(0.45f, 0.38f, 0.18f, 0.9f));

            float sc = S(3.0f, u);
            float ty = b.y + (b.h - 7.0f * sc) * 0.5f;
            UIColor tc = sel ? gold : white;
            ui.text(b.x + 22.0f * u, ty, sc, labels[i], tc);

            if (i == 2)
            {
                std::string v = std::string("< ") + aiLevelName(difficulty) + " >";
                ui.text(b.x + b.w - ui.textWidth(v, sc) - 22.0f * u, ty, sc, v, sel ? gold : lightBlue);
            }
            if (i == 3)
            {
                std::string v = keyBattle ? "< ON >" : "< OFF >";
                ui.text(b.x + b.w - ui.textWidth(v, sc) - 22.0f * u, ty, sc, v, keyBattle ? UIColor(0.45f, 0.95f, 0.50f) : UIColor(1.0f, 0.5f, 0.45f));
            }
        }
        ui.text(bx, by + 5.0f * (bh + gap) + 6.0f * u, S(2.0f, u), "ARROWS + ENTER, OR THE MOUSE", UIColor(0.8f, 0.8f, 0.85f, 0.85f));

        // what the selected computer level does
        {
            float s2 = S(2.0f, u);
            float y = by + 5.0f * (bh + gap) + 32.0f * u;
            ui.text(bx, y, S(2.4f, u), std::string(aiLevelName(difficulty)) + ": " + aiAlgorithmName(difficulty), gold);
            y += 10.0f * S(2.4f, u) + 4.0f * u;
            std::vector<std::string> ls = UI::wrap(aiDescription(difficulty), (int)(bw / (6.0f * s2)));
            for (size_t i = 0; i < ls.size(); i++) { ui.text(bx, y, s2, ls[i], UIColor(0.8f, 0.8f, 0.85f, 0.9f)); y += 10.0f * s2; }
        }

        // ---- controls (right) ----
        float pw = std::min(620.0f * u, W - (bx + bw) - 70.0f * u);
        float px = W - pw - 40.0f * u, py = by;
        if (pw > 260.0f * u)
        {
            struct Row { const char* key; const char* what; };
            static const Row rows[] = {
                { "LEFT CLICK",  "SELECT / MOVE / CAPTURE" },
                { "RIGHT CLICK", "DESELECT" },
                { "DRAG MOUSE",  "ROTATE THE CAMERA" },
                { "MOUSE WHEEL", "ZOOM IN / OUT" },
                { "C",           "CINEMATIC CAMERA ON/OFF" },
                { "M",           "SWITCH SOLDIER MODELS" },
                { "ESC / R",     "BACK TO THIS MENU" },
                { "LETTER KEYS", "BATTLE: TYPE THE KEYS" },
                { "ENTER",       "BATTLE: START THE FIGHT" },
                { "BACKSPACE",   "BATTLE: CANCEL ATTACK" }
            };
            int nRows = (int)(sizeof(rows) / sizeof(rows[0]));
            const char* tipText = "YOU PLAY THE BLUE ARMY AND MOVE FIRST. CHECKMATE THE RED KING TO WIN.";

            // text size: as big as possible, but the panel must fit the width and the height of the window
            size_t widest = 0;
            for (int i = 0; i < nRows; i++) widest = std::max(widest, std::string(rows[i].what).size());
            float availH = H - py - 52.0f * u;
            float sc = S(2.2f, u), lineH = 0.0f, headH = 0.0f, keyCol = 0.0f, ph = 0.0f;
            std::vector<std::string> tip;
            for (;; sc -= 1.0f)
            {
                lineH = 12.0f * sc;
                headH = 54.0f * u;
                keyCol = 12.5f * 6.0f * sc;                         // room for the longest key name
                tip = UI::wrap(tipText, (int)((pw - 40.0f * u) / (6.0f * sc)));
                ph = headH + nRows * lineH + 24.0f * u + tip.size() * 10.0f * sc + 20.0f * u;
                bool fitsW = keyCol + widest * 6.0f * sc + 40.0f * u <= pw;
                if (sc <= 1.0f || (fitsW && ph <= availH)) break;
            }

            ui.rect(px, py, pw, ph, panel);
            ui.frame(px, py, pw, ph, std::max(2.0f, 2.0f * u), UIColor(0.45f, 0.38f, 0.18f, 0.9f));
            ui.text(px + 20.0f * u, py + 18.0f * u, S(3.4f, u), "CONTROLS", gold);

            for (int i = 0; i < nRows; i++)
            {
                float y = py + headH + i * lineH;
                ui.text(px + 20.0f * u, y, sc, rows[i].key, gold);
                ui.text(px + 20.0f * u + keyCol, y, sc, rows[i].what, white);
            }
            float ty = py + headH + nRows * lineH + 24.0f * u;
            for (size_t i = 0; i < tip.size(); i++)
                ui.text(px + 20.0f * u, ty + i * 10.0f * sc, sc, tip[i], lightBlue);
        }

        // blinking hint
        float blink = 0.6f + 0.4f * std::sin(time * 3.0f);
        ui.textCentered(W * 0.5f, H - 46.0f * u, S(2.4f, u), "PRESS ENTER OR CLICK A BUTTON TO START", UIColor(1.0f, 1.0f, 1.0f, blink));
    }

    // ------------------------------------------------------------------
    //  DURING THE GAME
    // ------------------------------------------------------------------
    void drawGame(UI& ui, int W, int H, float time, const Game& game)
    {
        float u = (float)H / 800.0f;
        UIColor gold(1.0f, 0.82f, 0.30f), white(1.0f, 1.0f, 1.0f);
        UIColor blue(0.45f, 0.68f, 1.0f), red(1.0f, 0.50f, 0.45f);
        UIColor panel(0.04f, 0.05f, 0.09f, 0.82f);
        UIColor border(0.45f, 0.38f, 0.18f, 0.9f);
        float line = std::max(2.0f, 2.0f * u);

        bool over = game.isGameOver();
        int turn = game.currentTurn();
        UIColor turnColor = (turn == TEAM_WHITE) ? blue : red;

        // ---- whose turn (top left) ----
        {
            float px = 20.0f * u, py = 20.0f * u, pw = 400.0f * u, ph = 84.0f * u;
            ui.rect(px, py, pw, ph, panel);
            ui.frame(px, py, pw, ph, line, border);
            ui.rect(px, py, 8.0f * u, ph, turnColor);

            std::string t;
            UIColor tc = turnColor;
            if (over) { t = "GAME OVER"; tc = gold; }
            else if (game.isThinking()) t = armyName(turn) + " IS THINKING...";
            else t = armyName(turn) + "'S TURN";
            float s3 = S(3.0f, u);
            ui.text(px + 24.0f * u, py + 14.0f * u, s3, t, tc);

            std::string mode = game.vsAI() ? std::string("VS COMPUTER - ") + game.levelText() + " (" + game.algorithmText() + ")" : std::string("TWO PLAYERS");
            ui.text(px + 24.0f * u, py + 14.0f * u + 9.0f * s3 + 6.0f * u, S(2.0f, u), mode, UIColor(0.8f, 0.8f, 0.85f, 0.9f));
        }

        // ---- controls reminder (bottom left) ----
        ui.text(20.0f * u, H - 34.0f * u, S(2.0f, u), "ESC: MENU    C: CAMERA    RIGHT CLICK: DESELECT", UIColor(1.0f, 1.0f, 1.0f, 0.7f));

        // ---- check banner (top center) ----
        if (game.isInCheck())
        {
            float bw = 480.0f * u, bh = 78.0f * u;
            float bx = (W - bw) * 0.5f, by = 18.0f * u;
            ui.rect(bx, by, bw, bh, UIColor(0.45f, 0.04f, 0.04f, 0.88f));
            ui.frame(bx, by, bw, bh, line, UIColor(1.0f, 0.4f, 0.3f, 1.0f));
            ui.textCentered(W * 0.5f, by + 10.0f * u, S(4.5f, u), "CHECK!", white);
            std::string who = (game.vsAI() && turn == TEAM_BLACK) ? std::string("THE RED KING IS UNDER ATTACK")
                                                                   : armyName(turn) + " KING IS UNDER ATTACK";
            ui.textCentered(W * 0.5f, by + 14.0f * u + 7.0f * S(4.5f, u) + 8.0f * u, S(2.0f, u), who, UIColor(1.0f, 0.9f, 0.85f, 1.0f));
        }

        // ---- message on the side (reasons, warnings) ----
        float a = game.sideAlpha();
        if (a > 0.01f && !game.sideTitle().empty())
        {
            float pw = 410.0f * u;
            float sc = S(2.0f, u), tsz = S(3.0f, u);
            float px = W - pw - 24.0f * u + (1.0f - a) * 60.0f * u;
            float py = 130.0f * u;

            int maxChars = (int)((pw - 44.0f * u) / (6.0f * sc));
            if (maxChars < 10) maxChars = 10;
            std::vector<std::string> lines = UI::wrap(game.sideText(), maxChars);
            float ph = 20.0f * u + 7.0f * tsz + 16.0f * u + lines.size() * 10.0f * sc + 20.0f * u;

            UIColor accent = (game.sideKind() == 1) ? UIColor(1.0f, 0.35f, 0.30f, a) : UIColor(1.0f, 0.82f, 0.30f, a);
            ui.rect(px, py, pw, ph, UIColor(0.04f, 0.05f, 0.09f, 0.90f * a));
            ui.frame(px, py, pw, ph, line, UIColor(accent.r, accent.g, accent.b, 0.9f * a));
            ui.rect(px, py, 8.0f * u, ph, accent);
            ui.text(px + 26.0f * u, py + 20.0f * u, tsz, game.sideTitle(), accent);
            float ty = py + 20.0f * u + 7.0f * tsz + 16.0f * u;
            for (size_t i = 0; i < lines.size(); i++)
                ui.text(px + 26.0f * u, ty + i * 10.0f * sc, sc, lines[i], UIColor(1.0f, 1.0f, 1.0f, a));
        }

        // ---- game over ----
        if (over && !game.isAnimating())
        {
            ui.rect(0.0f, 0.0f, (float)W, (float)H, UIColor(0.0f, 0.0f, 0.0f, 0.55f));

            float pw = std::min(900.0f * u, W * 0.92f), ph = 380.0f * u;
            float px = (W - pw) * 0.5f, py = (H - ph) * 0.5f - 20.0f * u;
            ui.rect(px, py, pw, ph, UIColor(0.05f, 0.05f, 0.09f, 0.95f));
            ui.frame(px, py, pw, ph, std::max(3.0f, 3.0f * u), gold);

            float big = S(10.0f, u);
            ui.textCentered(W * 0.5f, py + 28.0f * u, big, "GAME OVER", gold);

            float s4 = S(3.6f, u);
            ui.textCentered(W * 0.5f, py + 28.0f * u + 7.0f * big + 26.0f * u, s4, game.resultHeadline(), white);

            float sc = S(2.4f, u);
            std::vector<std::string> lines = UI::wrap(game.resultReason(), (int)((pw - 80.0f * u) / (6.0f * sc)));
            float ly = py + 28.0f * u + 7.0f * big + 26.0f * u + 7.0f * s4 + 24.0f * u;
            for (size_t i = 0; i < lines.size(); i++)
                ui.textCentered(W * 0.5f, ly + i * 10.0f * sc, sc, lines[i], UIColor(0.85f, 0.88f, 1.0f, 1.0f));

            float pulse = 0.55f + 0.45f * std::sin(time * 3.0f);
            ui.textCentered(W * 0.5f, py + ph - 56.0f * u, S(3.0f, u), "PRESS R TO RETURN TO THE MENU", UIColor(1.0f, 0.82f, 0.30f, pulse));
        }

        // ---- keyboard battle (drawn last so it is on top) ----
        if (game.isBattling()) drawKeyBattle(ui, W, H, time, game.battleInfo());
    }

private:
    struct Btn { float x = 0, y = 0, w = 0, h = 0; };
    Btn btns[5];
    float lastMx = -1.0f, lastMy = -1.0f;

    static float S(float n, float u)
    {
        float s = std::floor(n * u + 0.5f);
        return s < 1.0f ? 1.0f : s;
    }

    static std::string armyName(int color)
    {
        return (color == TEAM_WHITE) ? std::string("BLUE ARMY") : std::string("RED ARMY");
    }
};
