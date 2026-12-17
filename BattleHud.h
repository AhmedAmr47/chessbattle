// =====================================================================
//  BattleHud.h  -  draws the keyboard battle on top of the 3D scene
//  (intro, "get ready", the key tiles + timer bar, the result).
//  Called from Hud::drawGame while a battle is running.
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <cstdio>
#include <algorithm>

#include "UI.h"
#include "KeyBattle.h"

namespace BattleHudDetail
{
    inline float S(float n, float u)
    {
        float s = std::floor(n * u + 0.5f);
        return s < 1.0f ? 1.0f : s;
    }

    inline UIColor teamColor(int team, float a = 1.0f)
    {
        return (team == 0) ? UIColor(0.45f, 0.68f, 1.0f, a) : UIColor(1.0f, 0.50f, 0.45f, a);
    }

    inline std::string seconds(float t)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.2fS", t);
        return buf;
    }

    // "<A> <B> <C>" centred, every part in its own colour
    inline void centeredParts(UI& ui, float cx, float y, float sc,
                              const std::string& a, const UIColor& ca,
                              const std::string& b, const UIColor& cb,
                              const std::string& c, const UIColor& cc)
    {
        float gap = 6.0f * sc;
        float wa = ui.textWidth(a, sc), wb = ui.textWidth(b, sc), wc = ui.textWidth(c, sc);
        float x = cx - (wa + wb + wc + 2.0f * gap) * 0.5f;
        ui.text(x, y, sc, a, ca);
        ui.text(x + wa + gap, y, sc, b, cb);
        ui.text(x + wa + gap + wb + gap, y, sc, c, cc);
    }
}

inline void drawKeyBattle(UI& ui, int W, int H, float time, const KeyBattle& b)
{
    using namespace BattleHudDetail;
    typedef KeyBattle KB;

    if (b.phase() == KB::IDLE || b.phase() == KB::FINISHED) return;

    float u = (float)H / 800.0f;
    UIColor gold(1.0f, 0.82f, 0.30f), white(1.0f, 1.0f, 1.0f), grey(0.80f, 0.80f, 0.85f);
    UIColor green(0.35f, 0.90f, 0.45f), redC(1.0f, 0.35f, 0.30f);
    UIColor panel(0.04f, 0.05f, 0.09f, 0.90f), border(0.45f, 0.38f, 0.18f, 0.95f);
    float line = std::max(2.0f, 2.0f * u);

    // ---- banner:  KEYBOARD BATTLE / BLUE KNIGHT VS RED PAWN ----
    {
        float bw = std::min(560.0f * u, W * 0.60f), bh = 84.0f * u;
        float bx = (W - bw) * 0.5f, by = 112.0f * u;
        ui.rect(bx, by, bw, bh, panel);
        ui.frame(bx, by, bw, bh, line, gold);
        ui.textCentered(W * 0.5f, by + 12.0f * u, S(3.6f, u), "KEYBOARD BATTLE", gold);
        centeredParts(ui, W * 0.5f, by + 12.0f * u + 7.0f * S(3.6f, u) + 12.0f * u, S(2.4f, u),
                      b.attackerName, teamColor(b.attackerTeam),
                      "VS", white,
                      b.defenderName, teamColor(b.defenderTeam));
    }

    // ---- bottom panel ----
    float pw = std::min(900.0f * u, W * 0.94f), ph = 250.0f * u;
    float px = (W - pw) * 0.5f, py = H - ph - 36.0f * u;
    ui.rect(px, py, pw, ph, panel);
    ui.frame(px, py, pw, ph, line, border);
    float cx = W * 0.5f;
    float pad = 28.0f * u;

    const KB::Phase ph_ = b.phase();
    const int who = b.step();                                      // 0 attacker, 1 defender
    const std::string& whoPlayer = (who == 0) ? b.attackerPlayer : b.defenderPlayer;
    int whoTeam = (who == 0) ? b.attackerTeam : b.defenderTeam;
    const char* role = (who == 0) ? "ATTACKER" : "DEFENDER";

    // ------------------------------------------------------------------
    if (ph_ == KB::INTRO)
    {
        float t1 = S(3.4f, u), t2 = S(2.2f, u);
        ui.textCentered(cx, py + pad, t1, b.attackerName + " ATTACKS " + b.defenderName + "!", teamColor(b.attackerTeam));

        std::vector<std::string> l1 = UI::wrap("WIN THE BATTLE AND THE ENEMY FALLS. LOSE IT AND YOUR OWN SOLDIER DIES!", (int)((pw - 2 * pad) / (6.0f * t2)));
        std::vector<std::string> l2 = UI::wrap("THE ATTACKER TYPES HIS KEYS FIRST, THEN THE DEFENDER TYPES HIS. FINISH BEFORE THE TIME RUNS OUT, AND FASTER THAN YOUR OPPONENT, TO WIN.", (int)((pw - 2 * pad) / (6.0f * t2)));
        float y = py + pad + 7.0f * t1 + 22.0f * u;
        for (size_t i = 0; i < l1.size(); i++) { ui.textCentered(cx, y, t2, l1[i], redC); y += 10.0f * t2; }
        y += 8.0f * u;
        for (size_t i = 0; i < l2.size(); i++) { ui.textCentered(cx, y, t2, l2[i], grey); y += 10.0f * t2; }

        float pulse = 0.80f + 0.20f * std::sin(time * 4.0f);
        if (b.waitingForConfirm())
            ui.textCentered(cx, py + ph - pad - 7.0f * S(3.0f, u), S(3.0f, u), "ENTER = FIGHT      BACKSPACE = CANCEL", UIColor(1.0f, 0.82f, 0.30f, pulse));
        else
            ui.textCentered(cx, py + ph - pad - 7.0f * S(3.0f, u), S(3.0f, u), "GET READY TO DEFEND!", UIColor(1.0f, 0.82f, 0.30f, pulse));
        return;
    }

    // ------------------------------------------------------------------
    if (ph_ == KB::COUNTDOWN)
    {
        ui.textCentered(cx, py + pad, S(3.6f, u), whoPlayer + " - GET READY!", teamColor(whoTeam));
        ui.textCentered(cx, py + pad + 7.0f * S(3.6f, u) + 10.0f * u, S(2.4f, u), std::string("YOU ARE THE ") + role + " - " + ((who == 0) ? b.attackerName : b.defenderName), grey);
        if (b.current().human)
        {
            float big = S(11.0f, u);
            char num[8];
            std::snprintf(num, sizeof(num), "%d", b.countdownNumber());
            ui.textCentered(cx, py + ph - pad - 7.0f * big, big, num, gold);
        }
        else
            ui.textCentered(cx, py + ph - pad - 7.0f * S(3.0f, u), S(3.0f, u), "THE COMPUTER IS PREPARING...", gold);
        return;
    }

    // ------------------------------------------------------------------
    if (ph_ == KB::PLAY || ph_ == KB::ROUND_DONE)
    {
        const KB::Round& r = b.current();

        // heading
        std::string head;
        UIColor headCol = teamColor(whoTeam);
        if (ph_ == KB::ROUND_DONE)
        {
            if (r.success) { head = "SEQUENCE COMPLETE! " + seconds(r.finishTime); headCol = green; }
            else { head = "TIME UP!"; headCol = redC; }
        }
        else if (r.human) head = whoPlayer + " - TYPE THE KEYS!";
        else head = whoPlayer + " IS FIGHTING...";
        ui.textCentered(cx, py + 18.0f * u, S(3.2f, u), head, headCol);

        // sub line: role + what to beat
        std::string sub = std::string(role) + " " + ((who == 0) ? b.attackerName : b.defenderName);
        ui.textCentered(cx, py + 18.0f * u + 7.0f * S(3.2f, u) + 8.0f * u, S(2.0f, u), sub, grey);

        // key tiles
        int n = (int)r.keys.size();
        float tile = std::min(70.0f * u, (pw - 2 * pad) / (float)n - 10.0f * u);
        float gap = 10.0f * u;
        float rowW = n * tile + (n - 1) * gap;
        float tx = cx - rowW * 0.5f;
        float ty = py + 92.0f * u;
        float glyph = std::max(1.0f, std::floor(tile / 12.0f));          // letter is 5x7 font pixels
        for (int i = 0; i < n; i++)
        {
            float x = tx + i * (tile + gap);
            bool done = i < r.pos;
            bool current = (i == r.pos) && !r.finished;
            UIColor fill(0.12f, 0.14f, 0.22f, 1.0f), fr(0.45f, 0.45f, 0.55f, 1.0f), letter(1.0f, 1.0f, 1.0f, 1.0f);
            if (done) { fill = UIColor(0.12f, 0.50f, 0.22f, 1.0f); fr = green; }
            else if (current)
            {
                float p = 0.6f + 0.4f * std::sin(time * 9.0f);
                fill = UIColor(0.35f * p + 0.15f, 0.27f * p + 0.10f, 0.05f, 1.0f);
                fr = gold;
                if (r.wrongFlash > 0.0f) { fill = UIColor(0.65f, 0.08f, 0.08f, 1.0f); fr = redC; }
            }
            else if (r.finished && !r.success) { fill = UIColor(0.30f, 0.08f, 0.08f, 1.0f); fr = UIColor(0.7f, 0.25f, 0.25f, 1.0f); }

            ui.rect(x, ty, tile, tile, fill);
            ui.frame(x, ty, tile, tile, line, fr);
            std::string ch(1, (char)r.keys[i]);
            ui.text(x + (tile - 5.0f * glyph) * 0.5f, ty + (tile - 7.0f * glyph) * 0.5f, glyph, ch, letter);
        }

        // timer bar
        float barW = std::min(rowW + 40.0f * u, pw - 2 * pad), barH = 20.0f * u;
        float bx = cx - barW * 0.5f, by = ty + tile + 22.0f * u;
        float frac = (r.limit > 0.0f) ? r.timeLeft() / r.limit : 0.0f;
        if (ph_ == KB::ROUND_DONE && r.success) frac = r.timeLeft() / r.limit;
        UIColor barCol = (frac > 0.5f) ? green : (frac > 0.25f ? gold : redC);
        ui.rect(bx, by, barW, barH, UIColor(0.0f, 0.0f, 0.0f, 0.6f));
        ui.rect(bx, by, barW * frac, barH, barCol);
        ui.frame(bx, by, barW, barH, line, border);
        ui.textCentered(cx, by + barH + 8.0f * u, S(2.2f, u), seconds(r.timeLeft()) + " LEFT", barCol);

        // for the defender: what has to be beaten
        if (who == 1 && ph_ == KB::PLAY)
        {
            const KB::Round& a = b.round(0);
            std::string beat = a.success ? ("TIME TO BEAT: " + seconds(a.finishTime)) : "THE ATTACKER FAILED - FINISH TO WIN!";
            ui.text(px + pad, py + ph - pad - 7.0f * S(2.0f, u), S(2.0f, u), beat, a.success ? gold : green);
        }
        else if (who == 0 && ph_ == KB::PLAY && r.mistakes > 0 && r.human)
            ui.text(px + pad, py + ph - pad - 7.0f * S(2.0f, u), S(2.0f, u), "WRONG KEY = TIME LOST", redC);
        return;
    }

    // ------------------------------------------------------------------
    if (ph_ == KB::RESULT)
    {
        bool aw = b.attackerWon();
        float sc = S(2.2f, u);
        float y = py + 18.0f * u;

        for (int i = 0; i < 2; i++)
        {
            const KB::Round& r = b.round(i);
            const std::string& nm = (i == 0) ? b.attackerName : b.defenderName;
            int team = (i == 0) ? b.attackerTeam : b.defenderTeam;
            std::string res;
            if (r.success) res = "COMPLETE IN " + seconds(r.finishTime);
            else { char buf[48]; std::snprintf(buf, sizeof(buf), "FAILED (%d/%d KEYS)", r.pos, (int)r.keys.size()); res = buf; }
            if (r.mistakes > 0) { char buf[32]; std::snprintf(buf, sizeof(buf), " - %d WRONG", r.mistakes); res += buf; }

            ui.text(px + pad, y, sc, std::string(i == 0 ? "ATTACKER " : "DEFENDER ") + nm, teamColor(team));
            ui.text(px + pad, y + 10.0f * sc, sc, res, r.success ? green : redC);
            y += 26.0f * sc;
        }

        int winTeam = aw ? b.attackerTeam : b.defenderTeam;
        const std::string& winName = aw ? b.attackerName : b.defenderName;
        const std::string& loseName = aw ? b.defenderName : b.attackerName;
        float big = S(3.8f, u);
        ui.textCentered(cx, py + ph - pad - 7.0f * big - 22.0f * u - 7.0f * S(2.4f, u), big, winName + " WINS!", teamColor(winTeam));
        ui.textCentered(cx, py + ph - pad - 7.0f * S(2.4f, u), S(2.4f, u),
                        aw ? (loseName + " WILL BE SHOT DOWN") : ("THE ATTACK FAILED - " + loseName + " WILL DIE"),
                        redC);
        return;
    }
}
