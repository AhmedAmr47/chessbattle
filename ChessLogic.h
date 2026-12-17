// =====================================================================
//  ChessLogic.h  -  chess rules only (no graphics, no OpenGL)
//  Supports: all piece moves, check/checkmate/stalemate,
//            castling, en passant, pawn promotion (always to queen).
// =====================================================================
#pragma once
#include <vector>
#include <cstdlib>

enum PieceType { PIECE_NONE = 0, PIECE_PAWN, PIECE_ROOK, PIECE_KNIGHT, PIECE_BISHOP, PIECE_QUEEN, PIECE_KING };
enum Team { TEAM_WHITE = 0, TEAM_BLACK = 1 };   // white = Blue army, black = Red army

struct Piece { int type; int color; };

struct Move
{
    int r1, c1, r2, c2;       // from / to  (row, column)
    int capR, capC;           // square of the captured piece (-1 if no capture)
    int rookFromC, rookToC;   // castling only: where the rook goes (-1 otherwise)
    bool promotion;
};

struct GameState
{
    Piece sq[8][8];           // sq[row][col]; row 0 = Red back rank, row 7 = Blue back rank
    int turn;                 // TEAM_WHITE or TEAM_BLACK
    bool castle[2][2];        // castle[color][0 = king side, 1 = queen side] still allowed?
    int epR, epC;             // square a pawn may capture "en passant" into (-1 = none)
};

inline int pawnDir(int color)  { return color == TEAM_WHITE ? -1 : 1; }
inline int homeRow(int color)  { return color == TEAM_WHITE ? 7 : 0; }
inline bool onBoard(int r, int c) { return r >= 0 && r < 8 && c >= 0 && c < 8; }

inline void setupGame(GameState& g)
{
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++)
        {
            g.sq[r][c].type = PIECE_NONE;
            g.sq[r][c].color = 0;
        }

    int back[8] = { PIECE_ROOK, PIECE_KNIGHT, PIECE_BISHOP, PIECE_QUEEN,
                    PIECE_KING, PIECE_BISHOP, PIECE_KNIGHT, PIECE_ROOK };
    for (int c = 0; c < 8; c++)
    {
        g.sq[7][c].type = back[c];     g.sq[7][c].color = TEAM_WHITE;
        g.sq[6][c].type = PIECE_PAWN;  g.sq[6][c].color = TEAM_WHITE;
        g.sq[0][c].type = back[c];     g.sq[0][c].color = TEAM_BLACK;
        g.sq[1][c].type = PIECE_PAWN;  g.sq[1][c].color = TEAM_BLACK;
    }
    g.turn = TEAM_WHITE;
    g.castle[0][0] = g.castle[0][1] = g.castle[1][0] = g.castle[1][1] = true;
    g.epR = g.epC = -1;
}

// Is square (r,c) attacked by any piece of team 'by'?
inline bool squareAttacked(const GameState& g, int r, int c, int by)
{
    // pawns
    int pr = r - pawnDir(by);
    for (int dc = -1; dc <= 1; dc += 2)
    {
        int pc = c + dc;
        if (onBoard(pr, pc) && g.sq[pr][pc].type == PIECE_PAWN && g.sq[pr][pc].color == by)
            return true;
    }
    // knights
    static const int KN[8][2] = { {1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1} };
    for (int i = 0; i < 8; i++)
    {
        int rr = r + KN[i][0], cc = c + KN[i][1];
        if (onBoard(rr, cc) && g.sq[rr][cc].type == PIECE_KNIGHT && g.sq[rr][cc].color == by)
            return true;
    }
    // king
    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++)
        {
            if (dr == 0 && dc == 0) continue;
            int rr = r + dr, cc = c + dc;
            if (onBoard(rr, cc) && g.sq[rr][cc].type == PIECE_KING && g.sq[rr][cc].color == by)
                return true;
        }
    // sliding pieces
    static const int DIR[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1} };
    for (int d = 0; d < 8; d++)
    {
        bool diagonal = (d >= 4);
        int rr = r + DIR[d][0], cc = c + DIR[d][1];
        while (onBoard(rr, cc))
        {
            const Piece& p = g.sq[rr][cc];
            if (p.type != PIECE_NONE)
            {
                if (p.color == by)
                {
                    if (p.type == PIECE_QUEEN) return true;
                    if (diagonal && p.type == PIECE_BISHOP) return true;
                    if (!diagonal && p.type == PIECE_ROOK) return true;
                }
                break;
            }
            rr += DIR[d][0];
            cc += DIR[d][1];
        }
    }
    return false;
}

inline bool inCheck(const GameState& g, int color)
{
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++)
            if (g.sq[r][c].type == PIECE_KING && g.sq[r][c].color == color)
                return squareAttacked(g, r, c, 1 - color);
    return false;
}

inline Move makeMoveStruct(int r1, int c1, int r2, int c2, int capR, int capC)
{
    Move m;
    m.r1 = r1; m.c1 = c1; m.r2 = r2; m.c2 = c2;
    m.capR = capR; m.capC = capC;
    m.rookFromC = -1; m.rookToC = -1;
    m.promotion = false;
    return m;
}

// All moves that follow the piece movement rules (may still leave own king in check)
inline void generatePseudoMoves(const GameState& g, std::vector<Move>& out)
{
    int me = g.turn;
    int enemy = 1 - me;

    static const int KN[8][2] = { {1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1} };
    static const int KG[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1} };
    static const int DIR[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1} };

    for (int r = 0; r < 8; r++)
    {
        for (int c = 0; c < 8; c++)
        {
            const Piece& p = g.sq[r][c];
            if (p.type == PIECE_NONE || p.color != me) continue;

            if (p.type == PIECE_PAWN)
            {
                int dir = pawnDir(me);
                int startRow = (me == TEAM_WHITE) ? 6 : 1;
                int lastRow = (me == TEAM_WHITE) ? 0 : 7;
                int r2 = r + dir;
                if (!onBoard(r2, c)) continue;

                // forward
                if (g.sq[r2][c].type == PIECE_NONE)
                {
                    Move m = makeMoveStruct(r, c, r2, c, -1, -1);
                    m.promotion = (r2 == lastRow);
                    out.push_back(m);
                    if (r == startRow && g.sq[r + 2 * dir][c].type == PIECE_NONE)
                        out.push_back(makeMoveStruct(r, c, r + 2 * dir, c, -1, -1));
                }
                // diagonal captures (normal and en passant)
                for (int dc = -1; dc <= 1; dc += 2)
                {
                    int c2 = c + dc;
                    if (!onBoard(r2, c2)) continue;
                    const Piece& t = g.sq[r2][c2];
                    if (t.type != PIECE_NONE && t.color == enemy)
                    {
                        Move m = makeMoveStruct(r, c, r2, c2, r2, c2);
                        m.promotion = (r2 == lastRow);
                        out.push_back(m);
                    }
                    else if (t.type == PIECE_NONE && r2 == g.epR && c2 == g.epC)
                    {
                        out.push_back(makeMoveStruct(r, c, r2, c2, r, c2));
                    }
                }
            }
            else if (p.type == PIECE_KNIGHT || p.type == PIECE_KING)
            {
                const int(*offs)[2] = (p.type == PIECE_KNIGHT) ? KN : KG;
                for (int i = 0; i < 8; i++)
                {
                    int r2 = r + offs[i][0], c2 = c + offs[i][1];
                    if (!onBoard(r2, c2)) continue;
                    const Piece& t = g.sq[r2][c2];
                    if (t.type == PIECE_NONE)
                        out.push_back(makeMoveStruct(r, c, r2, c2, -1, -1));
                    else if (t.color == enemy)
                        out.push_back(makeMoveStruct(r, c, r2, c2, r2, c2));
                }

                // castling
                if (p.type == PIECE_KING && r == homeRow(me) && c == 4 && !squareAttacked(g, r, 4, enemy))
                {
                    // king side
                    if (g.castle[me][0] &&
                        g.sq[r][7].type == PIECE_ROOK && g.sq[r][7].color == me &&
                        g.sq[r][5].type == PIECE_NONE && g.sq[r][6].type == PIECE_NONE &&
                        !squareAttacked(g, r, 5, enemy) && !squareAttacked(g, r, 6, enemy))
                    {
                        Move m = makeMoveStruct(r, 4, r, 6, -1, -1);
                        m.rookFromC = 7; m.rookToC = 5;
                        out.push_back(m);
                    }
                    // queen side
                    if (g.castle[me][1] &&
                        g.sq[r][0].type == PIECE_ROOK && g.sq[r][0].color == me &&
                        g.sq[r][1].type == PIECE_NONE && g.sq[r][2].type == PIECE_NONE && g.sq[r][3].type == PIECE_NONE &&
                        !squareAttacked(g, r, 3, enemy) && !squareAttacked(g, r, 2, enemy))
                    {
                        Move m = makeMoveStruct(r, 4, r, 2, -1, -1);
                        m.rookFromC = 0; m.rookToC = 3;
                        out.push_back(m);
                    }
                }
            }
            else // rook, bishop, queen
            {
                int dStart = 0, dEnd = 8;
                if (p.type == PIECE_ROOK)   { dStart = 0; dEnd = 4; }
                if (p.type == PIECE_BISHOP) { dStart = 4; dEnd = 8; }
                for (int d = dStart; d < dEnd; d++)
                {
                    int r2 = r + DIR[d][0], c2 = c + DIR[d][1];
                    while (onBoard(r2, c2))
                    {
                        const Piece& t = g.sq[r2][c2];
                        if (t.type == PIECE_NONE)
                            out.push_back(makeMoveStruct(r, c, r2, c2, -1, -1));
                        else
                        {
                            if (t.color == enemy)
                                out.push_back(makeMoveStruct(r, c, r2, c2, r2, c2));
                            break;
                        }
                        r2 += DIR[d][0];
                        c2 += DIR[d][1];
                    }
                }
            }
        }
    }
}

// Plays a move on the state (assumes the move is legal) and passes the turn
inline void applyMove(GameState& g, const Move& m)
{
    Piece moving = g.sq[m.r1][m.c1];
    int me = moving.color;
    int enemy = 1 - me;

    if (m.capR >= 0) g.sq[m.capR][m.capC].type = PIECE_NONE;   // remove captured piece
    g.sq[m.r2][m.c2] = moving;
    g.sq[m.r1][m.c1].type = PIECE_NONE;

    if (m.rookFromC >= 0)                                        // castling: move the rook too
    {
        g.sq[m.r1][m.rookToC] = g.sq[m.r1][m.rookFromC];
        g.sq[m.r1][m.rookFromC].type = PIECE_NONE;
    }
    if (m.promotion) g.sq[m.r2][m.c2].type = PIECE_QUEEN;

    // castling rights
    if (moving.type == PIECE_KING) { g.castle[me][0] = false; g.castle[me][1] = false; }
    if (moving.type == PIECE_ROOK && m.r1 == homeRow(me))
    {
        if (m.c1 == 7) g.castle[me][0] = false;
        if (m.c1 == 0) g.castle[me][1] = false;
    }
    if (m.r2 == homeRow(enemy))   // a rook captured on its home corner
    {
        if (m.c2 == 7) g.castle[enemy][0] = false;
        if (m.c2 == 0) g.castle[enemy][1] = false;
    }

    // en passant target
    g.epR = g.epC = -1;
    if (moving.type == PIECE_PAWN && std::abs(m.r2 - m.r1) == 2)
    {
        g.epR = (m.r1 + m.r2) / 2;
        g.epC = m.c1;
    }

    g.turn = enemy;
}

// Fully legal moves for the side to move
inline void generateLegalMoves(const GameState& g, std::vector<Move>& out)
{
    std::vector<Move> pseudo;
    pseudo.reserve(64);
    generatePseudoMoves(g, pseudo);

    out.clear();
    for (size_t i = 0; i < pseudo.size(); i++)
    {
        GameState copy = g;
        applyMove(copy, pseudo[i]);
        if (!inCheck(copy, g.turn))
            out.push_back(pseudo[i]);
    }
}
