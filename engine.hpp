#pragma once
#include <string>
#include <windows.h>
#include <vector>
#include <cstring>

class ChessEngine {
public:
    bool start(const std::string& path) {
        SECURITY_ATTRIBUTES sa = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
        HANDLE hChildStdoutRd, hChildStdoutWr;
        HANDLE hChildStdinRd, hChildStdinWr;
        if (!CreatePipe(&hChildStdoutRd, &hChildStdoutWr, &sa, 0)) return false;
        if (!SetHandleInformation(hChildStdoutRd, HANDLE_FLAG_INHERIT, 0)) return false;
        if (!CreatePipe(&hChildStdinRd, &hChildStdinWr, &sa, 0)) return false;
        if (!SetHandleInformation(hChildStdinWr, HANDLE_FLAG_INHERIT, 0)) return false;

        PROCESS_INFORMATION pi = {};
        STARTUPINFOA si = { sizeof(STARTUPINFOA) };
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = hChildStdoutWr;
        si.hStdInput = hChildStdinRd;
        si.hStdError = hChildStdoutWr;

        std::string cmdLine = path;
        std::vector<char> cmd(cmdLine.begin(), cmdLine.end());
        cmd.push_back(0);

        if (!CreateProcessA(NULL, cmd.data(), NULL, NULL, TRUE,
                            CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            CloseHandle(hChildStdinRd); CloseHandle(hChildStdinWr);
            CloseHandle(hChildStdoutRd); CloseHandle(hChildStdoutWr);
            return false;
        }
        CloseHandle(hChildStdoutWr);
        CloseHandle(hChildStdinRd);
        hStdIn = hChildStdinWr;
        hStdOut = hChildStdoutRd;
        hProcess = pi.hProcess;
        hThread = pi.hThread;

        // Flush startup output and wait for uciok
        sendCommand("uci");
        if (!waitFor("uciok")) { cleanup(); return false; }
        sendCommand("isready");
        if (!waitFor("readyok")) { cleanup(); return false; }
        return true;
    }

    void stop() {
        if (hStdIn) {
            sendCommand("quit");
            cleanup();
        }
    }

    bool isRunning() const { return hProcess != NULL; }

    std::string getBestMove(const std::string& fen, int thinkMs = 1000) {
        if (!hStdIn) return "";

        sendCommand("ucinewgame");
        sendCommand("isready");
        if (!waitFor("readyok")) return "";

        sendCommand("position fen " + fen);
        sendCommand("go movetime " + std::to_string(thinkMs));

        std::string bestMove;
        std::string line;
        while (readLine(line)) {
            if (line.find("bestmove") == 0) {
                size_t pos = line.find(' ');
                if (pos != std::string::npos) {
                    bestMove = line.substr(pos + 1);
                    pos = bestMove.find(' ');
                    if (pos != std::string::npos)
                        bestMove = bestMove.substr(0, pos);
                }
                break;
            }
        }
        return bestMove;
    }

private:
    HANDLE hStdIn = NULL, hStdOut = NULL;
    HANDLE hProcess = NULL, hThread = NULL;
    char readBuf[8192];
    size_t bufPos = 0, bufLen = 0;

    void cleanup() {
        if (hStdIn)  { CloseHandle(hStdIn); hStdIn = NULL; }
        if (hStdOut) { CloseHandle(hStdOut); hStdOut = NULL; }
        if (hProcess) { CloseHandle(hProcess); hProcess = NULL; }
        if (hThread)  { CloseHandle(hThread); hThread = NULL; }
    }

    void sendCommand(const std::string& cmd) {
        std::string c = cmd + "\n";
        DWORD written;
        WriteFile(hStdIn, c.c_str(), (DWORD)c.size(), &written, NULL);
    }

    bool waitFor(const std::string& target) {
        std::string line;
        while (readLine(line)) {
            if (line == target) return true;
        }
        return false;
    }

    bool fillBuffer() {
        if (bufPos < bufLen) return true;
        DWORD bytesRead = 0;
        if (!ReadFile(hStdOut, readBuf, sizeof(readBuf), &bytesRead, NULL) || bytesRead == 0)
            return false;
        bufPos = 0;
        bufLen = bytesRead;
        return true;
    }

    bool readLine(std::string& line) {
        line.clear();
        while (true) {
            if (!fillBuffer()) return !line.empty(); // return partial line if any
            while (bufPos < bufLen) {
                char c = readBuf[bufPos++];
                if (c == '\n') return true;
                if (c != '\r') line += c;
            }
        }
    }
};

// UCI move conversion utilities
inline std::string moveToUCI(const Move& m) {
    std::string uci;
    uci += ('a' + ChessGame::file(m.from));
    uci += ('1' + ChessGame::rank(m.from));
    uci += ('a' + ChessGame::file(m.to));
    uci += ('1' + ChessGame::rank(m.to));
    if (m.promotion != 0) {
        static const char* pchars = "  nbrq";
        uci += pchars[m.promotion];
    }
    return uci;
}

inline Move uciToMove(const std::string& uci, const ChessGame&) {
    if (uci.size() < 4) return {-1, -1, 0};
    int ff = uci[0] - 'a', fr = uci[1] - '1';
    int tf = uci[2] - 'a', tr = uci[3] - '1';
    int from = ChessGame::sq(fr, ff);
    int to = ChessGame::sq(tr, tf);
    int promo = 0;
    if (uci.size() >= 5) {
        switch (uci[4]) {
            case 'q': promo = W_QUEEN; break;
            case 'r': promo = W_ROOK; break;
            case 'b': promo = W_BISHOP; break;
            case 'n': promo = W_KNIGHT; break;
        }
    }
    return {from, to, promo};
}
