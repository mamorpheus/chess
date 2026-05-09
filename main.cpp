#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <SFML/System.hpp>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <sstream>
#include <optional>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

#include "chess.hpp"
#include "engine.hpp"

const int WINDOW_W = 640;
const int WINDOW_H = 720;
const int BOARD_SZ = 640;
const int SQ_SZ = 80;
const int STATUS_Y = 640;
const int STATUS_H = 80;

const sf::Color LIGHT_SQ(240, 217, 181);
const sf::Color DARK_SQ(181, 136, 99);
const sf::Color SEL_COLOR(255, 255, 80, 140);
const sf::Color LEGAL_COLOR(0, 0, 0, 40);
const sf::Color LAST_COLOR(205, 210, 106, 130);
const sf::Color CHECK_COLOR(255, 60, 60, 180);

ChessGame game;
ChessEngine engine;
sf::Texture pieceTex[12];
sf::Font font;
bool vsAI = false;
int selectedSq = -1;
int lastFrom = -1, lastTo = -1;
bool promotionPending = false;
int promoFrom = -1, promoTo = -1;
bool aiThinking = false;
std::string statusMsg;
bool fontLoaded = false;

int getSquare(int mx, int my) {
    if (mx < 0 || mx >= BOARD_SZ || my < 0 || my >= BOARD_SZ) return -1;
    int f = mx / SQ_SZ;
    int r = 7 - (my / SQ_SZ);
    return ChessGame::sq(r, f);
}

sf::Vector2f sqCenter(int s) {
    int r = ChessGame::rank(s), f = ChessGame::file(s);
    return sf::Vector2f(f * SQ_SZ + SQ_SZ / 2.0f, (7 - r) * SQ_SZ + SQ_SZ / 2.0f);
}

sf::Vector2f sqTopLeft(int s) {
    int r = ChessGame::rank(s), f = ChessGame::file(s);
    return sf::Vector2f((float)(f * SQ_SZ), (float)((7 - r) * SQ_SZ));
}

sf::Texture loadSVGTexture(const std::string& path, int size) {
    sf::Texture tex;
    std::ifstream file(path);
    if (!file.is_open()) return tex;
    std::stringstream ss;
    ss << file.rdbuf();
    std::string data = ss.str();

    std::vector<char> mutableData(data.begin(), data.end());
    mutableData.push_back('\0');
    NSVGimage* img = nsvgParse(mutableData.data(), "px", 96);
    if (!img) return tex;

    NSVGrasterizer* rast = nsvgCreateRasterizer();
    int w = size, h = size;
    unsigned char* pixels = (unsigned char*)malloc(w * h * 4);
    memset(pixels, 0, w * h * 4);

    float scaleW = (float)size / img->width;
    float scaleH = (float)size / img->height;
    float scale = scaleW < scaleH ? scaleW : scaleH;
    float tx = (size - img->width * scale) / 2.0f;
    float ty = (size - img->height * scale) / 2.0f;

    nsvgRasterize(rast, img, tx, ty, scale, pixels, w, h, w * 4);

    if (!tex.resize({(unsigned int)w, (unsigned int)h})) {
        nsvgDeleteRasterizer(rast);
        nsvgDelete(img);
        free(pixels);
        return tex;
    }
    tex.update(pixels);
    tex.setSmooth(true);

    nsvgDeleteRasterizer(rast);
    nsvgDelete(img);
    free(pixels);
    return tex;
}

void loadTextures() {
    const char* names[] = {"pawn", "knight", "bishop", "rook", "queen", "king"};
    const char* colors[] = {"w", "b"};
    std::string dir = "images/";
    for (int c = 0; c < 2; c++) {
        for (int t = 0; t < 6; t++) {
            std::string path = dir + names[t] + "-" + colors[c] + ".svg";
            int idx = c * 6 + t;
            pieceTex[idx] = loadSVGTexture(path, SQ_SZ);
        }
    }
}

int pieceTexIdx(Piece p) {
    if (p == EMPTY) return -1;
    return (isBlack(p) ? 6 : 0) + pieceType(p) - 1;
}

void newGame() {
    game.init();
    selectedSq = -1;
    lastFrom = lastTo = -1;
    promotionPending = false;
    aiThinking = false;
    statusMsg = "";
    game.getLegalMoves();
}

void makeAIMove() {
    if (!engine.isRunning() || !vsAI) return;
    if (game.state.whiteTurn) return;

    aiThinking = true;
    statusMsg = "AI thinking...";
    std::string best = engine.getBestMove(game.getFEN(), 1500);
    if (!best.empty()) {
        Move m = uciToMove(best, game);
        for (auto& lm : game.lastLegalMoves) {
            if (lm.from == m.from && lm.to == m.to) {
                m.promotion = lm.promotion;
                break;
            }
        }
        lastFrom = m.from;
        lastTo = m.to;
        game.makeMove(m);
        game.getLegalMoves();
        if (game.isCheckmate()) statusMsg = "Checkmate! AI wins.";
        else if (game.isStalemate()) statusMsg = "Stalemate! Draw.";
        else if (game.isDraw()) statusMsg = "Draw!";
        else if (game.isInCheck(game.state.whiteTurn)) statusMsg = "Check!";
        else statusMsg = "Your turn";
    }
    aiThinking = false;
}

void handleClick(int mx, int my) {
    if (aiThinking || promotionPending) return;

    if (my >= STATUS_Y) {
        if (mx >= 10 && mx <= 130 && my >= STATUS_Y + 20 && my <= STATUS_Y + 55) {
            newGame();
            if (vsAI && !engine.isRunning()) {
                if (engine.start("stockfish.exe")) statusMsg = "AI ready. Your turn.";
                else { vsAI = false; statusMsg = "AI failed to start."; }
            }
            return;
        }
        if (mx >= 520 && mx <= 630 && my >= STATUS_Y + 20 && my <= STATUS_Y + 55) {
            vsAI = !vsAI;
            newGame();
            if (vsAI) {
                if (!engine.isRunning()) {
                    if (engine.start("stockfish.exe")) statusMsg = "AI ready. Your turn.";
                    else { vsAI = false; statusMsg = "AI failed to start."; }
                } else statusMsg = "Your turn.";
            } else statusMsg = "";
            return;
        }
        return;
    }

    int sq = getSquare(mx, my);
    if (sq < 0) return;

    if (selectedSq >= 0) {
        Piece moving = game.state.board[selectedSq];
        Move chosen = {-1, -1, 0};
        for (auto& m : game.lastLegalMoves) {
            if (m.from == selectedSq && m.to == sq) {
                chosen = m;
                break;
            }
        }
        if (chosen.from >= 0) {
            if (chosen.promotion != 0) {
                promotionPending = true;
                promoFrom = selectedSq;
                promoTo = sq;
                selectedSq = -1;
                return;
            }
            lastFrom = chosen.from;
            lastTo = chosen.to;
            game.makeMove(chosen);
            game.getLegalMoves();
            selectedSq = -1;
            if (game.isCheckmate())
                statusMsg = game.state.whiteTurn ? "Checkmate! Black wins." : "Checkmate! White wins.";
            else if (game.isStalemate()) statusMsg = "Stalemate! Draw.";
            else if (game.isDraw()) statusMsg = "Draw!";
            else if (game.isInCheck(game.state.whiteTurn)) statusMsg = "Check!";
            else statusMsg = "";
        } else {
            Piece clicked = game.state.board[sq];
            if (clicked != EMPTY && isWhite(clicked) == game.state.whiteTurn)
                selectedSq = sq;
            else
                selectedSq = -1;
        }
    } else {
        Piece clicked = game.state.board[sq];
        if (clicked != EMPTY && isWhite(clicked) == game.state.whiteTurn)
            selectedSq = sq;
    }
}

void handlePromotionClick(int mx, int my) {
    int promos[] = {W_QUEEN, W_ROOK, W_BISHOP, W_KNIGHT};
    int popupW = SQ_SZ * 4 + 40, popupH = SQ_SZ + 40;
    int px = (WINDOW_W - popupW) / 2, py = (WINDOW_H - popupH) / 2;
    bool white = game.state.board[promoFrom] == W_PAWN;

    for (int i = 0; i < 4; i++) {
        sf::FloatRect bounds(
            sf::Vector2f((float)(px + 20 + i * SQ_SZ), (float)(py + 20)),
            sf::Vector2f((float)SQ_SZ, (float)SQ_SZ));
        if (bounds.contains(sf::Vector2f((float)mx, (float)my))) {
            Move m = {promoFrom, promoTo, promos[i]};
            lastFrom = promoFrom;
            lastTo = promoTo;
            game.makeMove(m);
            game.getLegalMoves();
            promotionPending = false;
            selectedSq = -1;
            if (game.isCheckmate())
                statusMsg = game.state.whiteTurn ? "Checkmate! Black wins." : "Checkmate! White wins.";
            else if (game.isStalemate()) statusMsg = "Stalemate! Draw.";
            else if (game.isInCheck(game.state.whiteTurn)) statusMsg = "Check!";
            else statusMsg = "";
            return;
        }
    }
}

void renderPromotionPopup(sf::RenderWindow& window) {
    if (!promotionPending) return;
    bool white = game.state.board[promoFrom] == W_PAWN;
    int promos[] = {W_QUEEN, W_ROOK, W_BISHOP, W_KNIGHT};

    sf::RectangleShape overlay(sf::Vector2f((float)WINDOW_W, (float)WINDOW_H));
    overlay.setFillColor(sf::Color(0, 0, 0, 120));
    window.draw(overlay);

    int popupW = SQ_SZ * 4 + 40, popupH = SQ_SZ + 40;
    int px = (WINDOW_W - popupW) / 2, py = (WINDOW_H - popupH) / 2;

    sf::RectangleShape bg(sf::Vector2f((float)popupW, (float)popupH));
    bg.setPosition(sf::Vector2f((float)px, (float)py));
    bg.setFillColor(sf::Color(50, 50, 50, 220));
    bg.setOutlineThickness(2);
    bg.setOutlineColor(sf::Color::White);
    window.draw(bg);

    for (int i = 0; i < 4; i++) {
        int pidx = pieceTexIdx(white ? (Piece)promos[i] : (Piece)(promos[i] + 8));
        if (pidx < 0 || pieceTex[pidx].getSize().x == 0) continue;
        sf::Sprite sprite(pieceTex[pidx]);
        sprite.setPosition(sf::Vector2f((float)(px + 20 + i * SQ_SZ), (float)(py + 20)));
        window.draw(sprite);
    }
}

void renderBoard(sf::RenderWindow& window) {
    for (int r = 0; r < 8; r++) {
        for (int f = 0; f < 8; f++) {
            sf::RectangleShape square(sf::Vector2f((float)SQ_SZ, (float)SQ_SZ));
            square.setPosition(sf::Vector2f((float)(f * SQ_SZ), (float)((7 - r) * SQ_SZ)));
            square.setFillColor((r + f) % 2 == 0 ? LIGHT_SQ : DARK_SQ);
            window.draw(square);
        }
    }

    if (lastFrom >= 0) {
        for (int s : {lastFrom, lastTo}) {
            sf::RectangleShape hl(sf::Vector2f((float)SQ_SZ, (float)SQ_SZ));
            hl.setPosition(sqTopLeft(s));
            hl.setFillColor(LAST_COLOR);
            window.draw(hl);
        }
    }

    if (selectedSq >= 0) {
        sf::RectangleShape hl(sf::Vector2f((float)SQ_SZ, (float)SQ_SZ));
        hl.setPosition(sqTopLeft(selectedSq));
        hl.setFillColor(SEL_COLOR);
        window.draw(hl);

        for (auto& m : game.lastLegalMoves) {
            if (m.from != selectedSq) continue;
            sf::Vector2f center = sqCenter(m.to);
            Piece target = game.state.board[m.to];
            bool isCap = (target != EMPTY) || (m.to == game.state.epSquare);
            if (isCap) {
                sf::CircleShape ring(SQ_SZ * 0.42f);
                ring.setOrigin(sf::Vector2f(SQ_SZ * 0.42f, SQ_SZ * 0.42f));
                ring.setPosition(center);
                ring.setFillColor(sf::Color::Transparent);
                ring.setOutlineThickness(SQ_SZ * 0.1f);
                ring.setOutlineColor(sf::Color(0, 0, 0, 50));
                window.draw(ring);
            } else {
                sf::CircleShape dot(SQ_SZ * 0.15f);
                dot.setOrigin(sf::Vector2f(SQ_SZ * 0.15f, SQ_SZ * 0.15f));
                dot.setPosition(center);
                dot.setFillColor(LEGAL_COLOR);
                window.draw(dot);
            }
        }
    }

    if (game.isInCheck(game.state.whiteTurn)) {
        Piece king = game.state.whiteTurn ? W_KING : B_KING;
        int kingSq = -1;
        for (int i = 0; i < 64; i++)
            if (game.state.board[i] == king) { kingSq = i; break; }
        if (kingSq >= 0) {
            sf::RectangleShape hl(sf::Vector2f((float)SQ_SZ, (float)SQ_SZ));
            hl.setPosition(sqTopLeft(kingSq));
            hl.setFillColor(CHECK_COLOR);
            window.draw(hl);
        }
    }
}

void renderPieces(sf::RenderWindow& window) {
    for (int s = 0; s < 64; s++) {
        Piece p = game.state.board[s];
        if (p == EMPTY) continue;
        int idx = pieceTexIdx(p);
        if (idx < 0 || pieceTex[idx].getSize().x == 0) continue;
        sf::Sprite sprite(pieceTex[idx]);
        sprite.setPosition(sqTopLeft(s));
        window.draw(sprite);
    }
}

void renderStatus(sf::RenderWindow& window) {
    sf::RectangleShape bar(sf::Vector2f((float)WINDOW_W, (float)STATUS_H));
    bar.setPosition(sf::Vector2f(0.f, (float)STATUS_Y));
    bar.setFillColor(sf::Color(40, 40, 40));
    window.draw(bar);

    std::string text;
    if (!statusMsg.empty()) text = statusMsg;
    else if (game.isCheckmate())
        text = game.state.whiteTurn ? "Checkmate! Black wins." : "Checkmate! White wins.";
    else if (game.isStalemate()) text = "Stalemate! Draw.";
    else {
        text = game.state.whiteTurn ? "White's turn" : "Black's turn";
        if (vsAI && !game.state.whiteTurn) text += " (AI)";
    }

    sf::Text sfText(font);
    sfText.setString(text);
    sfText.setCharacterSize(22);
    sfText.setFillColor(sf::Color::White);
    sfText.setPosition(sf::Vector2f(10.f, (float)STATUS_Y + 5.f));
    window.draw(sfText);

    // New Game button
    sf::RectangleShape btn(sf::Vector2f(120.f, 35.f));
    btn.setPosition(sf::Vector2f(10.f, (float)STATUS_Y + 35.f));
    btn.setFillColor(sf::Color(70, 130, 70));
    btn.setOutlineThickness(1);
    btn.setOutlineColor(sf::Color::White);
    window.draw(btn);

    sf::Text btnText(font);
    btnText.setString("New Game");
    btnText.setCharacterSize(16);
    btnText.setFillColor(sf::Color::White);
    btnText.setPosition(sf::Vector2f(20.f, (float)STATUS_Y + 41.f));
    window.draw(btnText);

    // AI toggle button
    sf::RectangleShape aiBtn(sf::Vector2f(110.f, 35.f));
    aiBtn.setPosition(sf::Vector2f(520.f, (float)STATUS_Y + 35.f));
    aiBtn.setFillColor(vsAI ? sf::Color(70, 70, 180) : sf::Color(100, 100, 100));
    aiBtn.setOutlineThickness(1);
    aiBtn.setOutlineColor(sf::Color::White);
    window.draw(aiBtn);

    sf::Text aiText(font);
    aiText.setString(vsAI ? "vs AI: ON" : "vs AI: OFF");
    aiText.setCharacterSize(14);
    aiText.setFillColor(sf::Color::White);
    aiText.setPosition(sf::Vector2f(530.f, (float)STATUS_Y + 42.f));
    window.draw(aiText);
}

int main() {
    sf::RenderWindow window(sf::VideoMode({(unsigned int)WINDOW_W, (unsigned int)WINDOW_H}),
                            "Chess - SFML", sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);

    // Load font
    const char* fontPaths[] = {
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/consola.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "C:/Windows/Fonts/times.ttf"
    };
    for (auto fp : fontPaths) {
        if (font.openFromFile(fp)) { fontLoaded = true; break; }
    }

    loadTextures();
    newGame();

    // Start engine in background — will be used when vsAI is toggled on
    engine.start("stockfish.exe");

    while (window.isOpen()) {
        while (std::optional<sf::Event> evt = window.pollEvent()) {
            if (evt->is<sf::Event::Closed>()) {
                window.close();
            }
            else if (const auto* mbp = evt->getIf<sf::Event::MouseButtonPressed>()) {
                if (mbp->button == sf::Mouse::Button::Left) {
                    int mx = mbp->position.x, my = mbp->position.y;
                    if (promotionPending)
                        handlePromotionClick(mx, my);
                    else
                        handleClick(mx, my);
                }
            }
            else if (const auto* kp = evt->getIf<sf::Event::KeyPressed>()) {
                if (kp->code == sf::Keyboard::Key::N) {
                    newGame();
                }
                else if (kp->code == sf::Keyboard::Key::A) {
                    vsAI = !vsAI;
                    newGame();
                    if (vsAI && !engine.isRunning()) {
                        if (engine.start("stockfish.exe"))
                            statusMsg = "AI ready. Your turn.";
                        else { vsAI = false; statusMsg = "AI failed to start."; }
                    }
                }
            }
        }

        if (vsAI && !game.state.whiteTurn && !aiThinking && !promotionPending &&
            !game.isCheckmate() && !game.isStalemate() && !game.isDraw()) {
            makeAIMove();
        }

        window.clear(sf::Color(30, 30, 30));
        renderBoard(window);
        renderPieces(window);
        renderStatus(window);
        if (promotionPending) renderPromotionPopup(window);
        window.display();
    }

    engine.stop();
    return 0;
}
