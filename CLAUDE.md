# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 构建命令

```
C:/mingw64/bin/g++.exe -std=c++17 -O2 -DSFML_STATIC -I"D:/SFML/include" -L"D:/SFML/lib" main.cpp -o chess.exe -lsfml-graphics-s -lsfml-window-s -lsfml-system-s -lsfml-main -lfreetype -lflac -logg -lvorbis -lvorbisenc -lvorbisfile -lopengl32 -lwinmm -lgdi32 -lws2_32 -static-libgcc -static-libstdc++
```

或使用 `mingw32-make`。整个项目为单编译单元 — 只有 `main.cpp` 参与编译，其余文件均为 header-only（`chess.hpp`、`engine.hpp`、`nanosvg.h`）。

调试时可以用 `-O0 -g` 替换 `-O2`，并写一个独立的 mini 测试程序，只 `#include "chess.hpp"`（不链接 SFML），快速验证棋局逻辑。

## 开发环境

- **编译器**：MinGW-w64 GCC，路径 `C:/mingw64`
- **SFML**：版本 **3.0.2**，头文件在 `D:/SFML/include`，静态库在 `D:/SFML/lib`（使用带 `-s` 后缀的 `.a` 文件进行静态链接）
- **棋子图片**：`images/` 目录下的 SVG 文件（如 `pawn-w.svg`、`king-b.svg`）
- **AI 引擎**：项目根目录下的 `stockfish.exe`，程序启动时自动在 `main()` 中调用 `engine.start("stockfish.exe")` 预启动

## 架构概览

### 棋盘表示（Mailbox 模型）

8×8 一维数组 `Piece board[64]`，索引公式 `sq(rank, file) = rank * 8 + file`。a1 = 格 0，h8 = 格 63。Rank 0 为白方底线，rank 7 为黑方底线。

`Piece` 是 uint8 枚举：0 = 空格，1–6 = 白方 兵,马,象,车,后,王，9–14 = 黑方对应棋子。通过 `isWhite(p)` / `isBlack(p)` / `pieceType(p)` 查询棋子属性。白黑枚举值相差 8，方便切换。

### 走法生成（chess.hpp）

走法生成分两步：先生成伪合法走法（满足棋子的移动形状和吃子规则），再通过 `leavesKingInCheck()` 过滤。该函数将走法临时应用到 `GameState` 的副本上，检查走子方是否被将军，然后恢复状态。王车易位还需额外检查王经过的格子是否被攻击。

`getLegalMoves()` 将结果缓存在 `lastLegalMoves` 中 — UI 的点击检测和走法验证都使用这个缓存。每次 `makeMove()` 后必须重新调用 `getLegalMoves()` 刷新。

`leavesKingInCheck()` 和 `isSquareAttacked()` 是两个核心谓词函数，同时用于将军检测和走法验证。

#### ⚠️ `isSquareAttacked` 中滑动攻击的方向判断

滑动棋子扫描（`isSquareAttacked` 末尾的 8 方向循环）中，`byWhite` 参数表示"正在检查该格是否被 **byWhite 颜色** 攻击"。扫描线上遇到棋子时的处理：

```cpp
if (p == EMPTY) continue;
if (isWhite(p) != byWhite) break;  // 异色棋子阻挡视线，跳出
// 到达此处 = 同色棋子，检查是否为象/车/后，且方向匹配
int pt = pieceType(p);
if ((diag && (pt == W_BISHOP || pt == W_QUEEN)) ||
    (!diag && (pt == W_ROOK || pt == W_QUEEN))) return true;
break;  // 同色非滑动棋子也阻挡视线
```

**关键点**：条件是 `!=` 而非 `==`。曾因写反导致初始局面双方王都被误判为"被将军"，legal moves = 0。修改此处时必须验证：初始局面每个王都不被将军（`isInCheck` 返回 false），初始局面有 20 步合法走法。

### SFML 3.x 事件 API（非 2.x）

项目使用 SFML 3.0.2，事件系统改为 **variant-based API**：

```cpp
while (std::optional<sf::Event> evt = window.pollEvent()) {
    if (evt->is<sf::Event::Closed>()) { ... }
    else if (const auto* mbp = evt->getIf<sf::Event::MouseButtonPressed>()) {
        mbp->position.x, mbp->position.y, mbp->button == sf::Mouse::Button::Left
    }
    else if (const auto* kp = evt->getIf<sf::Event::KeyPressed>()) {
        kp->code == sf::Keyboard::Key::N
    }
}
```

SFML 3 中原本 SFML 2 接受分离 x,y 参数的构造函数改为接受 `sf::Vector2f`（如 `sf::FloatRect`、`sf::Text::setPosition`、`sf::RectangleShape::setPosition` 等）。`sf::FloatRect` 构造函数为 `(Vector2f position, Vector2f size)`，`contains` 方法接受 `Vector2f point`。

### SVG 渲染管线

棋子 SVG 在程序启动时由 nanosvg（public domain，header-only）光栅化。`loadSVGTexture()` 流程：读取 SVG 文件 → `nsvgParse()` → `nsvgRasterize()` 输出 RGBA 像素缓冲区 → `sf::Texture::update()`。nanosvg 的 `nsvgParse` 接受 `char*`（非 const），因此需要先将 SVG 数据复制到 `std::vector<char>` 中。

纹理数组 `pieceTex[12]` 索引规则：白方棋子占 0–5（兵,马,象,车,后,王），黑方占 6–11，即 `pieceTexIdx = (isBlack(p) ? 6 : 0) + pieceType(p) - 1`。

### Stockfish 引擎接口（engine.hpp）

通过 Windows 匿名管道（`CreatePipe` + `CreateProcess`，设置 `STARTF_USESTDHANDLES`）使用 UCI 协议通信。

初始化序列（`start()`）：发送 `uci` → `waitFor("uciok")` → 发送 `isready` → `waitFor("readyok")`。

每次 `getBestMove()` 调用：发送 `ucinewgame` → `isready` → `waitFor("readyok")` → 发送 `position fen <FEN>` → `go movetime <ms>` → 解析 `bestmove` 行。

AI 固定执黑，`makeAIMove()` 在主循环中同步调用（阻塞约 1.5 秒）。`aiThinking` 标志在 AI 计算期间阻止用户输入。

#### ⚠️ 管道读取必须用缓冲方式

`readLine` 使用 8KB 内部缓冲区 `readBuf`，每次通过 `fillBuffer()` 调用 `ReadFile` 读取最多 8192 字节，然后从内存逐字符解析行。**不能逐字节调用 `ReadFile`**——Stockfish 搜索时每秒输出数百行 info，管道缓冲区仅 4KB，逐字节读取会导致缓冲区满、引擎阻塞、程序死锁。

`waitFor(target)` 循环调用 `readLine` 直到匹配目标字符串。注意 `readLine` 返回 false 时（管道关闭）若 `line` 非空仍返回 true（部分行），因此 `waitFor` 会在管道断开时自然退出。

### UI 状态机

- **正常模式**：点击己方棋子 → 设置 `selectedSq`，合法走法用小圆点（空格）或圆环（吃子）标出。点击合法目标格 → `makeMove()`。点击己方其他棋子 → 重新选择。点击其他位置 → 取消选择。
- **升变等待**：`promotionPending = true` 阻塞正常点击。屏幕中央弹出 4 个棋子选项（后,车,象,马），点击其一 → 以选定的升变棋子执行 `makeMove()`。
- **AI 计算中**：`aiThinking = true`，`handleClick` 直接返回，阻止所有用户输入。

### 坐标转换辅助函数（main.cpp）

- `getSquare(mx, my)` — 鼠标像素坐标 → 棋盘格子索引（处理屏幕 y 轴翻转：rank 0 在屏幕底部，rank 7 在顶部）
- `sqTopLeft(s)` — 格子索引 → 格子左上角像素坐标
- `sqCenter(s)` — 格子索引 → 格子中心像素坐标
