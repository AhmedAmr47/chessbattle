// =====================================================================
//  ChessAI.h  -  computer opponent: THREE difficulty levels, one search
//  algorithm each (the stronger the algorithm, the harder the level)
//
//     level 0  EASY    HILL CLIMBING        looks 1 move ahead (greedy)
//     level 1  MEDIUM  MINIMAX              looks 3 moves ahead, no pruning
//     level 2  HARD    ALPHA-BETA PRUNING   looks 5 moves ahead (pruning makes this affordable)
//
//  All three use the same evaluate() function (material + a little position),
//  so the ONLY difference between the levels is how they search.
// =====================================================================
#pragma once
#include <vector>
#include <algorithm>
#include <cstdlib>
#include "ChessLogic.h"

inline int pieceValue(int type)
{
    switch (type)
    {
    case PIECE_PAWN:   return 100;
    case PIECE_KNIGHT: return 320;
    case PIECE_BISHOP: return 330;
    case PIECE_ROOK:   return 500;
    case PIECE_QUEEN:  return 900;
    default:           return 0;     // king
    }
}

// Score from the point of view of the side to move (bigger = better for them)
inline int evaluate(const GameState& g)
{
    int score = 0;
    for (int r = 0; r < 8; r++)
    {
        for (int c = 0; c < 8; c++)
        {
            const Piece& p = g.sq[r][c];
            if (p.type == PIECE_NONE) continue;

            int v = pieceValue(p.type);
            int centre = 14 - (std::abs(2 * r - 7) + std::abs(2 * c - 7));   // 0 (corner) .. 12 (centre)

            if (p.type == PIECE_KNIGHT || p.type == PIECE_BISHOP) v += centre * 3;
            if (p.type == PIECE_QUEEN) v += centre;
            if (p.type == PIECE_PAWN)
            {
                int advance = (p.color == TEAM_WHITE) ? (6 - r) : (r - 1);   // 0..5
                v += advance * 8 + centre;
            }
            score += (p.color == g.turn) ? v : -v;
        }
    }
    return score;
}

struct ScoredMove { int score; Move move; };

inline bool betterOrder(const ScoredMove& a, const ScoredMove& b) { return a.score > b.score; }

// Try captures and promotions first: makes alpha-beta prune much more
inline void orderMoves(const GameState& g, const std::vector<Move>& in, std::vector<ScoredMove>& out)
{
    out.clear();
    for (size_t i = 0; i < in.size(); i++)
    {
        ScoredMove sm;
        sm.move = in[i];
        sm.score = 0;
        if (in[i].capR >= 0)
            sm.score += 10 * pieceValue(g.sq[in[i].capR][in[i].capC].type)
                      - pieceValue(g.sq[in[i].r1][in[i].c1].type) / 10;
        if (in[i].promotion) sm.score += 800;
        out.push_back(sm);
    }
    std::sort(out.begin(), out.end(), betterOrder);
}

const int AI_INF = 1000000;
const int AI_MATE = 100000;

inline int alphaBeta(const GameState& g, int depth, int alpha, int beta, int ply, long long& nodes)
{
    nodes++;
    if (depth == 0)
    {
        // At the horizon only check whether we are checkmated
        if (inCheck(g, g.turn))
        {
            std::vector<Move> mv;
            generateLegalMoves(g, mv);
            if (mv.empty()) return -AI_MATE + ply;
        }
        return evaluate(g) + (std::rand() % 5 - 2);    // tiny noise = games differ each time
    }

    std::vector<Move> moves;
    generateLegalMoves(g, moves);
    if (moves.empty())
        return inCheck(g, g.turn) ? (-AI_MATE + ply) : 0;   // checkmate : stalemate

    std::vector<ScoredMove> ordered;
    orderMoves(g, moves, ordered);

    for (size_t i = 0; i < ordered.size(); i++)
    {
        GameState child = g;
        applyMove(child, ordered[i].move);
        int score = -alphaBeta(child, depth - 1, -beta, -alpha, ply + 1, nodes);
        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }
    return alpha;
}

// =====================================================================
//  LEVEL 2 (HARD)  -  alpha-beta pruning, 5 moves ahead
//  The same result as minimax, but branches that cannot change the answer are
//  skipped (and captures are tried first so that happens as early as possible).
// =====================================================================
inline Move alphaBetaChoose(const GameState& g, int depth, long long& nodes)
{
    std::vector<Move> moves;
    generateLegalMoves(g, moves);

    std::vector<ScoredMove> ordered;
    orderMoves(g, moves, ordered);

    Move best = ordered[0].move;
    int alpha = -AI_INF;
    for (size_t i = 0; i < ordered.size(); i++)
    {
        GameState child = g;
        applyMove(child, ordered[i].move);
        int score = -alphaBeta(child, depth - 1, -AI_INF, -alpha, 1, nodes);
        if (score > alpha)
        {
            alpha = score;
            best = ordered[i].move;
        }
    }
    return best;
}

// =====================================================================
//  LEVEL 1 (MEDIUM)  -  plain minimax, 3 moves ahead
//  `root` is the side the computer plays. Nodes where the computer moves try to
//  MAXimise the score, nodes where you move try to MINimise it (you play your best).
//  Nothing is pruned and no move ordering is used, so every branch is searched.
// =====================================================================
inline int rootScore(const GameState& g, int root)            // evaluate() is for the side to move
{
    int e = evaluate(g);
    return (g.turn == root) ? e : -e;
}

inline int minimax(const GameState& g, int depth, bool maximizing, int root, int ply, long long& nodes)
{
    nodes++;

    if (depth == 0)
    {
        if (inCheck(g, g.turn))                               // at the horizon only look for checkmate
        {
            std::vector<Move> mv;
            generateLegalMoves(g, mv);
            if (mv.empty()) return (g.turn == root) ? (-AI_MATE + ply) : (AI_MATE - ply);
        }
        return rootScore(g, root);
    }

    std::vector<Move> moves;
    generateLegalMoves(g, moves);
    if (moves.empty())
    {
        if (!inCheck(g, g.turn)) return 0;                    // stalemate
        return (g.turn == root) ? (-AI_MATE + ply) : (AI_MATE - ply);   // checkmate
    }

    int best = maximizing ? -AI_INF : AI_INF;
    for (size_t i = 0; i < moves.size(); i++)
    {
        GameState child = g;
        applyMove(child, moves[i]);
        int score = minimax(child, depth - 1, !maximizing, root, ply + 1, nodes);
        if (maximizing) { if (score > best) best = score; }
        else            { if (score < best) best = score; }
    }
    return best;
}

inline Move minimaxChoose(const GameState& g, int depth, long long& nodes)
{
    std::vector<Move> moves;
    generateLegalMoves(g, moves);

    std::vector<Move> bestMoves;
    int best = -AI_INF;
    for (size_t i = 0; i < moves.size(); i++)
    {
        GameState child = g;
        applyMove(child, moves[i]);
        int score = minimax(child, depth - 1, false, g.turn, 1, nodes);   // after our move it is your turn: MIN
        if (score > best) { best = score; bestMoves.clear(); }
        if (score == best) bestMoves.push_back(moves[i]);
    }
    return bestMoves[std::rand() % bestMoves.size()];         // equal moves: pick any, so games differ
}

// =====================================================================
//  LEVEL 0 (EASY)  -  steepest-ascent hill climbing, 1 move ahead
//  The "state" is the position, its "neighbours" are the positions reached by one
//  legal move, and the "height" of a position is how good it looks for the computer.
//  It climbs to the best-looking neighbour and never looks at your reply.
//  So it can get stuck on a local maximum: it happily wins a pawn with its queen
//  even when that queen is lost one move later.
//  (If no neighbour is better than where it stands it still has to move, so it takes
//  the best one - a "sideways" move - and ties are broken randomly.)
// =====================================================================
inline int heightFor(const GameState& g, int side)            // the position's "height" for `side`
{
    std::vector<Move> mv;
    generateLegalMoves(g, mv);
    if (mv.empty())
    {
        if (!inCheck(g, g.turn)) return 0;                    // stalemate
        return (g.turn == side) ? -AI_MATE : AI_MATE;         // checkmate (a mate in one is the highest hill)
    }
    int e = evaluate(g);
    return (g.turn == side) ? e : -e;
}

inline Move hillClimbChoose(const GameState& g, long long& nodes)
{
    std::vector<Move> moves;
    generateLegalMoves(g, moves);

    std::vector<Move> bestMoves;
    int best = -AI_INF;
    for (size_t i = 0; i < moves.size(); i++)
    {
        GameState neighbour = g;
        applyMove(neighbour, moves[i]);
        nodes++;
        int h = heightFor(neighbour, g.turn);
        if (h > best) { best = h; bestMoves.clear(); }
        if (h == best) bestMoves.push_back(moves[i]);
    }
    return bestMoves[std::rand() % bestMoves.size()];
}

// =====================================================================
//  Levels: names and settings (used by the menu and the HUD)
// =====================================================================
const int AI_LEVELS = 3;

inline int aiClampLevel(int level) { return level < 0 ? 0 : (level >= AI_LEVELS ? AI_LEVELS - 1 : level); }

inline const char* aiLevelName(int level)
{
    static const char* n[AI_LEVELS] = { "EASY", "MEDIUM", "HARD" };
    return n[aiClampLevel(level)];
}

inline const char* aiAlgorithmName(int level)
{
    static const char* n[AI_LEVELS] = { "HILL CLIMBING", "MINIMAX", "ALPHA-BETA PRUNING" };
    return n[aiClampLevel(level)];
}

inline int aiSearchDepth(int level)                            // how many moves ahead
{
    static const int d[AI_LEVELS] = { 1, 3, 5 };
    return d[aiClampLevel(level)];
}

inline const char* aiDescription(int level)
{
    static const char* t[AI_LEVELS] = {
        "PICKS THE MOVE THAT LOOKS BEST RIGHT NOW. IT NEVER LOOKS AT YOUR REPLY, SO IT FALLS FOR TRAPS.",
        "LOOKS 3 MOVES AHEAD AND ASSUMES YOU ALWAYS PLAY YOUR BEST REPLY. IT CHECKS EVERY BRANCH.",
        "MINIMAX THAT SKIPS BRANCHES THAT CANNOT MATTER, SO IT SEES 5 MOVES AHEAD. THE STRONGEST." };
    return t[aiClampLevel(level)];
}

// Picks the move for the side to move (there must be at least one legal move).
// `nodesOut` (optional) receives how many positions the search looked at.
inline Move chooseMove(const GameState& g, int level, long long* nodesOut = NULL)
{
    long long nodes = 0;
    Move m;
    switch (aiClampLevel(level))
    {
    case 0:  m = hillClimbChoose(g, nodes); break;
    case 1:  m = minimaxChoose(g, aiSearchDepth(1), nodes); break;
    default: m = alphaBetaChoose(g, aiSearchDepth(2), nodes); break;
    }
    if (nodesOut) *nodesOut = nodes;
    return m;
}
