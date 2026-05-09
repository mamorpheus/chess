#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <cstring>

enum Piece : uint8_t {
    EMPTY = 0,
    W_PAWN = 1, W_KNIGHT, W_BISHOP, W_ROOK, W_QUEEN, W_KING,
    B_PAWN = 9, B_KNIGHT, B_BISHOP, B_ROOK, B_QUEEN, B_KING
};

inline bool isWhite(Piece p) { return p >= W_PAWN && p <= W_KING; }
inline bool isBlack(Piece p) { return p >= B_PAWN && p <= B_KING; }
inline int  pieceType(Piece p) { return isWhite(p) ? p : (isBlack(p) ? p - 8 : 0); }
inline char pieceChar(Piece p) {
    static const char* chars = " PNBRQK  pnbrqk";
    return chars[p];
}

struct Move {
    int from, to;
    int promotion; // W_KNIGHT=2, W_BISHOP=3, W_ROOK=4, W_QUEEN=5, or 0
};

struct GameState {
    Piece board[64];
    bool whiteTurn;
    bool wCastleK, wCastleQ, bCastleK, bCastleQ;
    int epSquare;      // -1 if none
    int halfMoveClock;
    int fullMoveNumber;
};

class ChessGame {
public:
    GameState state;
    std::vector<Move> moveHistory;
    std::vector<GameState> stateHistory;
    std::vector<Move> lastLegalMoves;

    ChessGame() { init(); }

    void init();
    void setFEN(const std::string& fen);
    std::string getFEN() const;

    std::vector<Move>& getLegalMoves();
    bool makeMove(const Move& m);
    bool isInCheck(bool white) const;
    bool hasLegalMoves();
    bool isCheckmate();
    bool isStalemate();
    bool isDraw();

    static int rank(int s) { return s >> 3; }
    static int file(int s) { return s & 7; }
    static int sq(int r, int f) { return (r << 3) + f; }

private:
    bool isSquareAttacked(int s, bool byWhite) const;
    void addPawnMoves(int s, std::vector<Move>& moves) const;
    void addKnightMoves(int s, std::vector<Move>& moves) const;
    void addSlidingMoves(int s, const int dirs[][2], int nDirs, std::vector<Move>& moves) const;
    void addKingMoves(int s, std::vector<Move>& moves) const;
    bool leavesKingInCheck(const Move& m);
};

inline void ChessGame::init() {
    setFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

inline void ChessGame::setFEN(const std::string& fen) {
    memset(state.board, 0, sizeof(state.board));
    state.whiteTurn = true;
    state.wCastleK = state.wCastleQ = state.bCastleK = state.bCastleQ = false;
    state.epSquare = -1;
    state.halfMoveClock = 0;
    state.fullMoveNumber = 1;
    moveHistory.clear();
    stateHistory.clear();
    lastLegalMoves.clear();

    int rank = 7, file = 0;
    size_t i = 0;
    for (; i < fen.size() && fen[i] != ' '; i++) {
        char c = fen[i];
        if (c == '/') { rank--; file = 0; continue; }
        if (c >= '1' && c <= '8') { file += c - '0'; continue; }
        Piece p = EMPTY;
        switch (c) {
            case 'P': p = W_PAWN; break; case 'N': p = W_KNIGHT; break;
            case 'B': p = W_BISHOP; break; case 'R': p = W_ROOK; break;
            case 'Q': p = W_QUEEN; break; case 'K': p = W_KING; break;
            case 'p': p = B_PAWN; break; case 'n': p = B_KNIGHT; break;
            case 'b': p = B_BISHOP; break; case 'r': p = B_ROOK; break;
            case 'q': p = B_QUEEN; break; case 'k': p = B_KING; break;
        }
        if (rank >= 0 && rank < 8 && file >= 0 && file < 8)
            state.board[sq(rank, file)] = p;
        file++;
    }
    if (i < fen.size()) i++;
    if (i < fen.size()) { state.whiteTurn = (fen[i] == 'w'); i++; }
    if (i < fen.size()) i++;
    for (; i < fen.size() && fen[i] != ' '; i++) {
        switch (fen[i]) {
            case 'K': state.wCastleK = true; break;
            case 'Q': state.wCastleQ = true; break;
            case 'k': state.bCastleK = true; break;
            case 'q': state.bCastleQ = true; break;
        }
    }
    if (i < fen.size()) i++;
    if (i < fen.size() && fen[i] != '-') {
        int f = fen[i] - 'a';
        int r = fen[i+1] - '1';
        if (f >= 0 && f < 8 && r >= 0 && r < 8)
            state.epSquare = sq(r, f);
    }
}

inline std::string ChessGame::getFEN() const {
    std::string fen;
    for (int r = 7; r >= 0; r--) {
        int empty = 0;
        for (int f = 0; f < 8; f++) {
            Piece p = state.board[sq(r, f)];
            if (p == EMPTY) { empty++; continue; }
            if (empty > 0) { fen += std::to_string(empty); empty = 0; }
            fen += pieceChar(p);
        }
        if (empty > 0) fen += std::to_string(empty);
        if (r > 0) fen += '/';
    }
    fen += state.whiteTurn ? " w " : " b ";
    std::string castle;
    if (state.wCastleK) castle += 'K';
    if (state.wCastleQ) castle += 'Q';
    if (state.bCastleK) castle += 'k';
    if (state.bCastleQ) castle += 'q';
    fen += castle.empty() ? "-" : castle;
    fen += state.epSquare >= 0 ? (" " + std::string(1, 'a'+file(state.epSquare)) + std::string(1, '1'+rank(state.epSquare))) : " -";
    fen += " " + std::to_string(state.halfMoveClock);
    fen += " " + std::to_string(state.fullMoveNumber);
    return fen;
}

inline bool ChessGame::isSquareAttacked(int s, bool byWhite) const {
    int r = rank(s), f = file(s);
    static const int knightOff[][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
    for (auto& o : knightOff) {
        int nr = r + o[0], nf = f + o[1];
        if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            Piece p = state.board[sq(nr, nf)];
            if (pieceType(p) == W_KNIGHT && isWhite(p) == byWhite) return true;
        }
    }
    for (int dr = -1; dr <= 1; dr++)
        for (int df = -1; df <= 1; df++) {
            if (dr == 0 && df == 0) continue;
            int nr = r + dr, nf = f + df;
            if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
                Piece p = state.board[sq(nr, nf)];
                if (pieceType(p) == W_KING && isWhite(p) == byWhite) return true;
            }
        }
    int pawnDir = byWhite ? -1 : 1;
    for (int df : {-1, 1}) {
        int nr = r + pawnDir, nf = f + df;
        if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            Piece p = state.board[sq(nr, nf)];
            if (pieceType(p) == W_PAWN && isWhite(p) == byWhite) return true;
        }
    }
    static const int dirs[][2] = {{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}};
    for (int d = 0; d < 8; d++) {
        for (int step = 1; step < 8; step++) {
            int nr = r + dirs[d][0] * step, nf = f + dirs[d][1] * step;
            if (nr < 0 || nr >= 8 || nf < 0 || nf >= 8) break;
            Piece p = state.board[sq(nr, nf)];
            if (p == EMPTY) continue;
            if (isWhite(p) != byWhite) break;
            int pt = pieceType(p);
            bool diag = (d == 0 || d == 2 || d == 5 || d == 7);
            if ((diag && (pt == W_BISHOP || pt == W_QUEEN)) ||
                (!diag && (pt == W_ROOK || pt == W_QUEEN))) return true;
            break;
        }
    }
    return false;
}

static const int promoPieces[] = {W_QUEEN, W_ROOK, W_BISHOP, W_KNIGHT};

inline void ChessGame::addPawnMoves(int s, std::vector<Move>& moves) const {
    Piece p = state.board[s];
    bool white = isWhite(p);
    int dir = white ? 1 : -1;
    int r = rank(s), f = file(s);
    int startRank = white ? 1 : 6;
    int promoRank = white ? 7 : 0;

    int nr = r + dir;
    if (nr >= 0 && nr < 8 && state.board[sq(nr, f)] == EMPTY) {
        if (nr == promoRank) {
            for (int pt : promoPieces)
                moves.push_back({s, sq(nr, f), pt});
        } else {
            moves.push_back({s, sq(nr, f), 0});
        }
        if (r == startRank && state.board[sq(nr + dir, f)] == EMPTY)
            moves.push_back({s, sq(nr + dir, f), 0});
    }
    for (int df : {-1, 1}) {
        int nf = f + df;
        if (nf < 0 || nf >= 8) continue;
        Piece t = state.board[sq(nr, nf)];
        bool canCap = (white ? isBlack(t) : isWhite(t));
        bool canEP = (sq(nr, nf) == state.epSquare);
        if (canCap || canEP) {
            if (nr == promoRank) {
                for (int pt : promoPieces)
                    moves.push_back({s, sq(nr, nf), pt});
            } else {
                moves.push_back({s, sq(nr, nf), 0});
            }
        }
    }
}

inline void ChessGame::addKnightMoves(int s, std::vector<Move>& moves) const {
    int r = rank(s), f = file(s);
    bool white = isWhite(state.board[s]);
    static const int off[][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
    for (auto& o : off) {
        int nr = r + o[0], nf = f + o[1];
        if (nr < 0 || nr >= 8 || nf < 0 || nf >= 8) continue;
        Piece t = state.board[sq(nr, nf)];
        if (t == EMPTY || (white ? isBlack(t) : isWhite(t)))
            moves.push_back({s, sq(nr, nf), 0});
    }
}

inline void ChessGame::addSlidingMoves(int s, const int dirs[][2], int nDirs, std::vector<Move>& moves) const {
    int r = rank(s), f = file(s);
    bool white = isWhite(state.board[s]);
    for (int d = 0; d < nDirs; d++) {
        for (int step = 1; step < 8; step++) {
            int nr = r + dirs[d][0] * step, nf = f + dirs[d][1] * step;
            if (nr < 0 || nr >= 8 || nf < 0 || nf >= 8) break;
            Piece t = state.board[sq(nr, nf)];
            if (t == EMPTY) {
                moves.push_back({s, sq(nr, nf), 0});
            } else {
                if ((white && isBlack(t)) || (!white && isWhite(t)))
                    moves.push_back({s, sq(nr, nf), 0});
                break;
            }
        }
    }
}

inline void ChessGame::addKingMoves(int s, std::vector<Move>& moves) const {
    int r = rank(s), f = file(s);
    bool white = isWhite(state.board[s]);
    for (int dr = -1; dr <= 1; dr++)
        for (int df = -1; df <= 1; df++) {
            if (dr == 0 && df == 0) continue;
            int nr = r + dr, nf = f + df;
            if (nr < 0 || nr >= 8 || nf < 0 || nf >= 8) continue;
            Piece t = state.board[sq(nr, nf)];
            if (t == EMPTY || (white ? isBlack(t) : isWhite(t)))
                moves.push_back({s, sq(nr, nf), 0});
        }
    int rb = white ? 0 : 7;
    if (r == rb && f == 4) {
        bool canK = white ? state.wCastleK : state.bCastleK;
        bool canQ = white ? state.wCastleQ : state.bCastleQ;
        if (canK &&
            state.board[sq(rb, 5)] == EMPTY && state.board[sq(rb, 6)] == EMPTY &&
            !isSquareAttacked(sq(rb, 4), !white) &&
            !isSquareAttacked(sq(rb, 5), !white) &&
            !isSquareAttacked(sq(rb, 6), !white))
            moves.push_back({s, sq(rb, 6), 0});
        if (canQ &&
            state.board[sq(rb, 3)] == EMPTY && state.board[sq(rb, 2)] == EMPTY &&
            state.board[sq(rb, 1)] == EMPTY &&
            !isSquareAttacked(sq(rb, 4), !white) &&
            !isSquareAttacked(sq(rb, 3), !white) &&
            !isSquareAttacked(sq(rb, 2), !white))
            moves.push_back({s, sq(rb, 2), 0});
    }
}

inline bool ChessGame::leavesKingInCheck(const Move& m) {
    GameState saved = state;
    Piece moving = state.board[m.from];
    bool white = isWhite(moving);

    if (pieceType(moving) == W_PAWN && m.to == state.epSquare) {
        int capRank = white ? rank(m.to) - 1 : rank(m.to) + 1;
        state.board[sq(capRank, file(m.to))] = EMPTY;
    }
    state.board[m.to] = moving;
    state.board[m.from] = EMPTY;
    if (m.promotion != 0)
        state.board[m.to] = white ? (Piece)m.promotion : (Piece)(m.promotion + 8);
    if (pieceType(moving) == W_KING && abs(file(m.to) - file(m.from)) == 2) {
        int r = rank(m.from);
        if (file(m.to) == 6) {
            state.board[sq(r, 5)] = state.board[sq(r, 7)];
            state.board[sq(r, 7)] = EMPTY;
        } else {
            state.board[sq(r, 3)] = state.board[sq(r, 0)];
            state.board[sq(r, 0)] = EMPTY;
        }
    }
    int kingSq = -1;
    for (int i = 0; i < 64; i++)
        if (state.board[i] == (white ? W_KING : B_KING)) { kingSq = i; break; }
    bool result = (kingSq >= 0 && isSquareAttacked(kingSq, !white));
    state = saved;
    return result;
}

inline std::vector<Move>& ChessGame::getLegalMoves() {
    lastLegalMoves.clear();
    bool white = state.whiteTurn;
    for (int s = 0; s < 64; s++) {
        Piece p = state.board[s];
        if (p == EMPTY || isWhite(p) != white) continue;
        std::vector<Move> pieceMoves;
        switch (pieceType(p)) {
            case W_PAWN:   addPawnMoves(s, pieceMoves); break;
            case W_KNIGHT: addKnightMoves(s, pieceMoves); break;
            case W_BISHOP: { static const int d[][2]={{-1,-1},{-1,1},{1,-1},{1,1}}; addSlidingMoves(s, d, 4, pieceMoves); break; }
            case W_ROOK:   { static const int d[][2]={{-1,0},{1,0},{0,-1},{0,1}}; addSlidingMoves(s, d, 4, pieceMoves); break; }
            case W_QUEEN:  { static const int d[][2]={{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}}; addSlidingMoves(s, d, 8, pieceMoves); break; }
            case W_KING:   addKingMoves(s, pieceMoves); break;
        }
        for (auto& m : pieceMoves)
            if (!leavesKingInCheck(m))
                lastLegalMoves.push_back(m);
    }
    return lastLegalMoves;
}

inline bool ChessGame::makeMove(const Move& m) {
    stateHistory.push_back(state);
    moveHistory.push_back(m);

    Piece moving = state.board[m.from];
    bool white = isWhite(moving);
    Piece captured = state.board[m.to];
    int oldEP = state.epSquare;

    if (pieceType(moving) == W_KING) {
        if (white) { state.wCastleK = state.wCastleQ = false; }
        else       { state.bCastleK = state.bCastleQ = false; }
    }
    if (pieceType(moving) == W_ROOK) {
        int r = rank(m.from);
        int rb = white ? 0 : 7;
        if (r == rb) {
            if (file(m.from) == 0) { if (white) state.wCastleQ = false; else state.bCastleQ = false; }
            if (file(m.from) == 7) { if (white) state.wCastleK = false; else state.bCastleK = false; }
        }
    }
    if (pieceType(captured) == W_ROOK) {
        int r = rank(m.to);
        int rb = white ? 7 : 0;
        if (r == rb) {
            if (file(m.to) == 0) { if (!white) state.wCastleQ = false; else state.bCastleQ = false; }
            if (file(m.to) == 7) { if (!white) state.wCastleK = false; else state.bCastleK = false; }
        }
    }

    state.epSquare = (pieceType(moving) == W_PAWN && abs(rank(m.to) - rank(m.from)) == 2)
        ? sq((rank(m.from) + rank(m.to)) / 2, file(m.from)) : -1;

    if (pieceType(moving) == W_PAWN && m.to == oldEP) {
        int capRank = white ? rank(m.to) - 1 : rank(m.to) + 1;
        state.board[sq(capRank, file(m.to))] = EMPTY;
    }

    state.board[m.to] = moving;
    state.board[m.from] = EMPTY;

    if (m.promotion != 0)
        state.board[m.to] = white ? (Piece)m.promotion : (Piece)(m.promotion + 8);

    if (pieceType(moving) == W_KING && abs(file(m.to) - file(m.from)) == 2) {
        int r = rank(m.from);
        if (file(m.to) == 6) {
            state.board[sq(r, 5)] = state.board[sq(r, 7)];
            state.board[sq(r, 7)] = EMPTY;
        } else {
            state.board[sq(r, 3)] = state.board[sq(r, 0)];
            state.board[sq(r, 0)] = EMPTY;
        }
    }

    if (pieceType(moving) == W_PAWN || captured != EMPTY || oldEP >= 0)
        state.halfMoveClock = 0;
    else
        state.halfMoveClock++;
    if (!white) state.fullMoveNumber++;
    state.whiteTurn = !white;
    return true;
}

inline bool ChessGame::isInCheck(bool white) const {
    int kingSq = -1;
    Piece king = white ? W_KING : B_KING;
    for (int i = 0; i < 64; i++)
        if (state.board[i] == king) { kingSq = i; break; }
    return kingSq >= 0 && isSquareAttacked(kingSq, !white);
}

inline bool ChessGame::hasLegalMoves() {
    bool white = state.whiteTurn;
    for (int s = 0; s < 64; s++) {
        Piece p = state.board[s];
        if (p == EMPTY || isWhite(p) != white) continue;
        std::vector<Move> pieceMoves;
        switch (pieceType(p)) {
            case W_PAWN:   addPawnMoves(s, pieceMoves); break;
            case W_KNIGHT: addKnightMoves(s, pieceMoves); break;
            case W_BISHOP: { static const int d[][2]={{-1,-1},{-1,1},{1,-1},{1,1}}; addSlidingMoves(s, d, 4, pieceMoves); break; }
            case W_ROOK:   { static const int d[][2]={{-1,0},{1,0},{0,-1},{0,1}}; addSlidingMoves(s, d, 4, pieceMoves); break; }
            case W_QUEEN:  { static const int d[][2]={{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}}; addSlidingMoves(s, d, 8, pieceMoves); break; }
            case W_KING:   addKingMoves(s, pieceMoves); break;
        }
        for (auto& m : pieceMoves)
            if (!leavesKingInCheck(m))
                return true;
    }
    return false;
}

inline bool ChessGame::isCheckmate() { return isInCheck(state.whiteTurn) && !hasLegalMoves(); }
inline bool ChessGame::isStalemate() { return !isInCheck(state.whiteTurn) && !hasLegalMoves(); }
inline bool ChessGame::isDraw() { return isStalemate() || state.halfMoveClock >= 100; }
