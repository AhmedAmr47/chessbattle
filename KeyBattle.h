// =====================================================================
//  KeyBattle.h  -  the keyboard battle that decides every capture.
//
//  No OpenGL and no GLFW in this file: it is only rules + timers, so it
//  is easy to read and to change.
//
//  HOW A BATTLE GOES
//     INTRO       the attacker may still cancel (ENTER = fight, BACKSPACE = cancel)
//     COUNTDOWN   "GET READY"  (keys are ignored)
//     PLAY        the ATTACKER types his key sequence before the timer runs out
//     ROUND_DONE  short pause that shows "COMPLETE" or "TIME UP"
//     COUNTDOWN   "GET READY"  (for the other side)
//     PLAY        the DEFENDER types HIS OWN key sequence
//     ROUND_DONE
//     RESULT      both results are shown, the winner is announced
//     FINISHED    Game.h reads attackerWon() and plays the right animation
//
//  A side that is controlled by the computer does not use the keyboard:
//  its sequence is simulated (speed + mistakes depend on the difficulty)
//  and shown live, so you can watch the computer "type".
//
//  WHO WINS  (see attackerWon() at the bottom to change the rules)
//     - finished the sequence beats did-not-finish
//     - both finished   -> the faster one wins
//     - both failed     -> the one who got further wins, a tie goes to the defender
// =====================================================================
#pragma once
#include <vector>
#include <string>
#include <random>
#include <algorithm>
#include <cmath>

class KeyBattle
{
public:
    enum Phase { IDLE = 0, INTRO, COUNTDOWN, PLAY, ROUND_DONE, RESULT, FINISHED };

    // GLFW key codes (the same numbers as in glfw3.h, written here so this file needs nothing)
    enum { KEY_ENTER = 257, KEY_BACKSPACE = 259, KEY_KP_ENTER = 335 };

    // ---- one side's sequence ----
    struct Round
    {
        std::vector<int> keys;         // the keys to press (ASCII capital letter = GLFW key code)
        int pos = 0;                   // how many are already correct
        bool human = true;             // false = the computer "types" it
        float limit = 5.0f;            // seconds available
        float elapsed = 0.0f;          // real seconds since the round started
        float penalty = 0.0f;          // seconds lost because of wrong keys
        int mistakes = 0;
        bool finished = false;
        bool success = false;
        float finishTime = 0.0f;       // seconds used (only meaningful if success)
        float wrongFlash = 0.0f;       // > 0 for a moment after a wrong key (screen shows red)
        float goodFlash = 0.0f;
        std::vector<float> simTimes;   // computer only: when each key will be "pressed"

        float used() const { return elapsed + penalty; }
        float timeLeft() const { return std::max(0.0f, limit - used()); }
    };

    // ---- tuning (change these to make battles easier or harder) ----
    float timeBase = 1.2f;          // seconds every sequence gets for free ...
    float timePerKey = 0.85f;       // ... plus this much for each key
    float wrongPenalty = 0.6f;      // seconds lost for a wrong key
    float countdownTime = 2.0f;     // "GET READY" for a human
    float introAutoTime = 2.4f;     // when the computer attacks, the intro closes by itself
    float roundDonePause = 1.1f;
    float resultTime = 3.6f;

    // ---- labels, filled in by Game.h so the HUD can print them ----
    std::string attackerName, defenderName;       // "BLUE KNIGHT", "RED PAWN"
    std::string attackerPlayer, defenderPlayer;   // "YOU", "THE COMPUTER", "BLUE PLAYER" ...
    int attackerTeam = 0, defenderTeam = 1;       // 0 = Blue, 1 = Red
    bool attackerHuman = true, defenderHuman = true;

    // ------------------------------------------------------------------
    void reset()
    {
        phase_ = IDLE;
        step_ = 0;
        timer_ = 0.0f;
        countdownLen_ = countdownTime;
        cancelled_ = false;
        rounds_[0] = Round();
        rounds_[1] = Round();
    }

    // length = number of keys, aiSkill = 0 (clumsy computer) .. 1 (fast computer)
    void start(bool attackerIsHuman, bool defenderIsHuman, int length, float aiSkill)
    {
        reset();
        attackerHuman = attackerIsHuman;
        defenderHuman = defenderIsHuman;
        rounds_[0] = makeRound(attackerIsHuman, length, aiSkill);
        rounds_[1] = makeRound(defenderIsHuman, length, aiSkill);
        phase_ = INTRO;
    }

    // ---- information for Game.h and the HUD ----
    Phase phase() const { return phase_; }
    bool active() const { return phase_ != IDLE && phase_ != FINISHED; }
    bool finished() const { return phase_ == FINISHED; }
    bool wasCancelled() const { return cancelled_; }
    int step() const { return step_; }                       // 0 = attacker's turn, 1 = defender's turn
    const Round& round(int i) const { return rounds_[i]; }
    const Round& current() const { return rounds_[step_]; }
    float phaseTime() const { return timer_; }
    int countdownNumber() const { return (int)std::ceil(std::max(0.0f, countdownLen_ - timer_)); }
    bool waitingForConfirm() const { return phase_ == INTRO && attackerHuman; }

    // ------------------------------------------------------------------
    // a key went down (call this for every GLFW_PRESS)
    void onKey(int key)
    {
        if (phase_ == INTRO && attackerHuman)
        {
            if (key == KEY_ENTER || key == KEY_KP_ENTER) startCountdown();
            else if (key == KEY_BACKSPACE) { cancelled_ = true; phase_ = FINISHED; }
            return;
        }

        if (phase_ != PLAY) return;
        Round& r = rounds_[step_];
        if (!r.human || r.finished) return;
        if (key < 'A' || key > 'Z') return;                  // only letters count

        if (key == r.keys[r.pos])
        {
            r.pos++;
            r.goodFlash = 0.15f;
            if (r.pos >= (int)r.keys.size()) finishRound(r, true);
        }
        else
        {
            r.mistakes++;
            r.penalty += wrongPenalty;
            r.wrongFlash = 0.30f;
            if (r.timeLeft() <= 0.0f) finishRound(r, false);
        }
    }

    // once per frame
    void update(float dt)
    {
        if (phase_ == IDLE || phase_ == FINISHED) return;

        Round& cur = rounds_[step_];
        cur.wrongFlash = std::max(0.0f, cur.wrongFlash - dt);
        cur.goodFlash = std::max(0.0f, cur.goodFlash - dt);

        switch (phase_)
        {
        case INTRO:
            timer_ += dt;
            if (!attackerHuman && timer_ >= introAutoTime) startCountdown();
            break;

        case COUNTDOWN:
            timer_ += dt;
            if (timer_ >= countdownLen_) { phase_ = PLAY; timer_ = 0.0f; }
            break;

        case PLAY:
            timer_ += dt;
            cur.elapsed += dt;
            if (cur.human)
            {
                if (cur.timeLeft() <= 0.0f) finishRound(cur, false);
            }
            else
            {
                // the computer "presses" a key whenever its planned time has come
                while (cur.pos < (int)cur.keys.size() &&
                       cur.simTimes[cur.pos] <= cur.elapsed && cur.simTimes[cur.pos] <= cur.limit)
                    cur.pos++;
                if (cur.pos >= (int)cur.keys.size()) finishRound(cur, true);
                else if (cur.elapsed >= cur.limit) finishRound(cur, false);
            }
            break;

        case ROUND_DONE:
            timer_ += dt;
            if (timer_ >= roundDonePause)
            {
                if (step_ == 0) { step_ = 1; startCountdown(); }
                else { phase_ = RESULT; timer_ = 0.0f; }
            }
            break;

        case RESULT:
            timer_ += dt;
            if (timer_ >= resultTime) phase_ = FINISHED;
            break;

        default: break;
        }
    }

    // ------------------------------------------------------------------
    //  THE RULES  -  change this function to change who wins
    // ------------------------------------------------------------------
    bool attackerWon() const
    {
        const Round& a = rounds_[0];
        const Round& d = rounds_[1];
        if (a.success != d.success) return a.success;                 // only one of them finished
        if (a.success) return a.finishTime <= d.finishTime;           // both finished: the faster one
        if (a.pos != d.pos) return a.pos > d.pos;                     // both failed: who got further
        return false;                                                 // dead heat: the defender holds the square
    }

private:
    Phase phase_ = IDLE;
    int step_ = 0;
    float timer_ = 0.0f;
    float countdownLen_ = 2.0f;
    bool cancelled_ = false;
    Round rounds_[2];
    std::mt19937 rng_{ std::random_device{}() };

    float rand01() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_); }
    static float lerp(float a, float b, float t) { return a + (b - a) * t; }

    void startCountdown()
    {
        phase_ = COUNTDOWN;
        timer_ = 0.0f;
        countdownLen_ = rounds_[step_].human ? countdownTime : countdownTime * 0.6f;
    }

    void finishRound(Round& r, bool success)
    {
        r.finished = true;
        r.success = success;
        if (success) r.finishTime = r.human ? r.used() : r.simTimes.back();
        else r.finishTime = r.limit;
        phase_ = ROUND_DONE;
        timer_ = 0.0f;
    }

    Round makeRound(bool human, int length, float skill)
    {
        static const int POOL[] = { 'W', 'A', 'S', 'D', 'Q', 'E', 'F', 'G' };
        const int poolSize = (int)(sizeof(POOL) / sizeof(POOL[0]));

        if (length < 1) length = 1;
        skill = std::max(0.0f, std::min(1.0f, skill));

        Round r;
        r.human = human;
        r.limit = timeBase + timePerKey * (float)length;

        int prev = -1;
        for (int i = 0; i < length; i++)
        {
            int k;
            do { k = POOL[rng_() % poolSize]; } while (k == prev);   // never the same key twice in a row
            r.keys.push_back(k);
            prev = k;
        }

        if (!human)
        {
            // the computer's plan: a reaction time per key and a chance to hit a wrong key (costs time)
            float perKey = lerp(0.85f, 0.45f, skill);
            float errChance = lerp(0.25f, 0.05f, skill);
            float t = perKey * 0.8f;                                  // time to notice the first key
            for (int i = 0; i < length; i++)
            {
                t += perKey * lerp(0.75f, 1.25f, rand01());
                if (rand01() < errChance) { t += wrongPenalty; r.mistakes++; }
                r.simTimes.push_back(t);
            }
        }
        return r;
    }
};
