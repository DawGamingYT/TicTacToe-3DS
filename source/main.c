#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <malloc.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#define SOC_ALIGN      0x1000
#define SOC_BUFFERSIZE 0x100000

static u32 *SOC_buffer = NULL;
int sock = -1;
bool netConnected = false;

int grid[9];           // 0=vide, 1=X (Rouge), 2=O (Cyan)
int mode = 0;          // 0=Menu, 1=Solo Bot, 2=Online Wi-Fi
int turn = 1;          // 1=Joueur (X), 2=Bot/Adversaire (O)
int winner = 0;        // 0=En cours, 1=X gagne, 2=O gagne, 3=Egalite
int botTimer = 0;

char myNick[24]  = "TTT_3DS";
char oppNick[24] = "";
char status[64]  = "Choose Solo or Online Wi-Fi";
char rxBuf[1024];
int  rxLen = 0;

void resetGame(int startTurn) {
    memset(grid, 0, sizeof(grid));
    turn = startTurn;
    winner = 0;
    botTimer = 0;
}

bool checkWin(int p) {
    const int lines[8][3] = {
        {0,1,2}, {3,4,5}, {6,7,8},
        {0,3,6}, {1,4,7}, {2,5,8},
        {0,4,8}, {2,4,6}
    };
    for (int i = 0; i < 8; i++) {
        if (grid[lines[i][0]] == p && grid[lines[i][1]] == p && grid[lines[i][2]] == p) return true;
    }
    return false;
}

bool isFull(void) {
    for (int i = 0; i < 9; i++) if (grid[i] == 0) return false;
    return true;
}

bool playCell(int idx, int player) {
    if (idx < 0 || idx >= 9 || grid[idx] != 0 || winner != 0) return false;
    grid[idx] = player;
    if (checkWin(player)) winner = player;
    else if (isFull()) winner = 3;
    else turn = (player == 1) ? 2 : 1;
    return true;
}
int chooseBotCell(void) {
    for (int i = 0; i < 9; i++) {
        if (grid[i] == 0) { grid[i] = 2; bool w = checkWin(2); grid[i] = 0; if (w) return i; }
    }
    for (int i = 0; i < 9; i++) {
        if (grid[i] == 0) { grid[i] = 1; bool w = checkWin(1); grid[i] = 0; if (w) return i; }
    }
    int pref[9] = {4, 0, 2, 6, 8, 1, 3, 5, 7};
    for (int i = 0; i < 9; i++) if (grid[pref[i]] == 0) return pref[i];
    return 0;
}

void sendRaw(const char* cmd) {
    if (sock < 0) return;
    char out[256];
    snprintf(out, sizeof(out), "%s\r\n", cmd);
    send(sock, out, strlen(out), 0);
}

void disconnectOnline(void) {
    if (sock >= 0) {
        sendRaw("QUIT :Bye");
        close(sock);
        sock = -1;
    }
    netConnected = false;
    oppNick[0] = '\0';
    rxLen = 0;
}

void startOnline(void) {
    disconnectOnline();
    mode = 2;
    resetGame(1);
    snprintf(status, sizeof(status), "Connecting Wi-Fi...");

    struct hostent* he = gethostbyname("irc.libera.chat");
    if (!he) { snprintf(status, sizeof(status), "Wi-Fi / DNS Error"); return; }

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { snprintf(status, sizeof(status), "Socket Error"); return; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6667);
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        snprintf(status, sizeof(status), "Server Unreachable");
        close(sock); sock = -1; return;
    }

    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "NICK %s", myNick); sendRaw(cmd);
    snprintf(cmd, sizeof(cmd), "USER %s 0 * :TicTacToe3DS", myNick); sendRaw(cmd);
    sendRaw("JOIN #tictactoe-3ds");

    netConnected = true;
    snprintf(status, sizeof(status), "Searching opponent...");
}

void handleNetLine(char* line) {
    if (strncmp(line, "PING ", 5) == 0) {
        char pong[128]; snprintf(pong, sizeof(pong), "PONG %s", line + 5);
        sendRaw(pong); return;
    }
    if (strstr(line, " 001 ")) {
        sendRaw("JOIN #tictactoe-3ds");
        sendRaw("PRIVMSG #tictactoe-3ds :TTT_HELLO");
        return;
    }
    char* priv = strstr(line, " PRIVMSG #tictactoe-3ds :");
    if (priv && line[0] == ':') {
        char sender[24] = "";
        char* bang = strchr(line + 1, '!');
        if (bang && (bang - (line + 1)) < 23) {
            int n = bang - (line + 1);
            strncpy(sender, line + 1, n); sender[n] = '\0';
        }
        if (strcmp(sender, myNick) == 0) return;
        char* msg = priv + 25;

        if (strncmp(msg, "TTT_HELLO", 9) == 0) {
            strncpy(oppNick, sender, 23);
            resetGame(1);
            snprintf(status, sizeof(status), "VS %s (Your Turn!)", oppNick);
            sendRaw("PRIVMSG #tictactoe-3ds :TTT_ACCEPT");
        } else if (strncmp(msg, "TTT_ACCEPT", 10) == 0) {
            strncpy(oppNick, sender, 23);
            resetGame(2);
            snprintf(status, sizeof(status), "VS %s (Opponent Turn)", oppNick);
        } else if (strncmp(msg, "TTT_MOVE ", 9) == 0) {
            int cell = atoi(msg + 9);
            if (turn == 2 && playCell(cell, 2)) {
                if (winner == 2) snprintf(status, sizeof(status), "%s Wins!", oppNick);
                else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                else snprintf(status, sizeof(status), "VS %s (Your Turn!)", oppNick);
            }
        } else if (strncmp(msg, "TTT_RESET", 9) == 0) {
            resetGame(2);
            snprintf(status, sizeof(status), "Rematch! Opponent Turn");
        }
    }
}

void pollOnline(void) {
    if (mode != 2 || !netConnected || sock < 0) return;
    char tmp[256];
    int n = recv(sock, tmp, sizeof(tmp) - 1, 0);
    if (n > 0) {
        for (int i = 0; i < n; i++) {
            if (tmp[i] == '\r') continue;
            if (tmp[i] == '\n') {
                rxBuf[rxLen] = '\0';
                if (rxLen > 0) handleNetLine(rxBuf);
                rxLen = 0;
            } else if (rxLen < (int)sizeof(rxBuf) - 1) rxBuf[rxLen++] = tmp[i];
        }
    }
}

void drawMark(int val, float cx, float cy, float s, u32 cX, u32 cO, u32 cBg) {
    if (val == 1) {
        C2D_DrawLine(cx - s, cy - s, cX, cx + s, cy + s, cX, 5.0f, 0);
        C2D_DrawLine(cx + s, cy - s, cX, cx - s, cy + s, cX, 5.0f, 0);
    } else if (val == 2) {
        C2D_DrawCircleSolid(cx, cy, 0, s + 2.0f, cO);
        C2D_DrawCircleSolid(cx, cy, 0, s - 4.0f, cBg);
    }
}
int main(int argc, char* argv[]) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    SOC_buffer = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    if (SOC_buffer) socInit(SOC_buffer, SOC_BUFFERSIZE);

    srand(osGetTime());
    snprintf(myNick, sizeof(myNick), "TTT_%03d", (int)(rand() % 1000));
    resetGame(1);

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    C2D_TextBuf dynBuf = C2D_TextBufNew(2048);

    u32 cBg     = C2D_Color32(18, 22, 32, 255);
    u32 cCell   = C2D_Color32(30, 36, 52, 255);
    u32 cGrid   = C2D_Color32(75, 90, 120, 255);
    u32 cX      = C2D_Color32(235, 65, 75, 255);
    u32 cO      = C2D_Color32(45, 195, 240, 255);
    u32 cGreen  = C2D_Color32(34, 165, 95, 255);
    u32 cPurple = C2D_Color32(125, 75, 195, 255);
    u32 cRed    = C2D_Color32(195, 55, 65, 255);
    u32 cWhite  = C2D_Color32(255, 255, 255, 255);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        touchPosition tc;
        hidTouchRead(&tc);

        if (kDown & KEY_START) break;
        pollOnline();

        if (mode == 1 && winner == 0 && turn == 2) {
            if (++botTimer >= 22) {
                botTimer = 0;
                playCell(chooseBotCell(), 2);
                if (winner == 2) snprintf(status, sizeof(status), "Bot Wins!");
                else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                else snprintf(status, sizeof(status), "Your Turn (X)");
            }
        }

        if (kDown & KEY_TOUCH) {
            if (mode == 0) {
                if (tc.px >= 30 && tc.px <= 290 && tc.py >= 65 && tc.py <= 115) {
                    mode = 1; resetGame(1); snprintf(status, sizeof(status), "Solo vs Bot - Your Turn (X)");
                } else if (tc.px >= 30 && tc.px <= 290 && tc.py >= 130 && tc.py <= 180) {
                    startOnline();
                }
            } else {
                // Grille 3x3 tactile sur l'écran du bas (x: 80..240, y: 20..180)
                if (tc.px >= 80 && tc.px <= 240 && tc.py >= 20 && tc.py <= 180 && winner == 0 && turn == 1) {
                    int c = (tc.px - 80) / 54;
                    int r = (tc.py - 20) / 54;
                    int idx = r * 3 + c;
                    if (c >= 0 && c < 3 && r >= 0 && r < 3 && (mode == 1 || oppNick[0] != '\0')) {
                        if (playCell(idx, 1)) {
                            if (mode == 2) {
                                char m[64]; snprintf(m, sizeof(m), "PRIVMSG #tictactoe-3ds :TTT_MOVE %d", idx);
                                sendRaw(m);
                            }
                            if (winner == 1) snprintf(status, sizeof(status), "You Win!");
                            else if (winner == 3) snprintf(status, sizeof(status), "Draw Game!");
                            else snprintf(status, sizeof(status), (mode == 1) ? "Bot Thinking..." : "Opponent Turn...");
                        }
                    }
                }
                else if (tc.px >= 20 && tc.px <= 150 && tc.py >= 192 && tc.py <= 230) {
                    resetGame(1);
                    if (mode == 2 && netConnected) {
                        sendRaw("PRIVMSG #tictactoe-3ds :TTT_RESET");
                        snprintf(status, sizeof(status), "Rematch! Your Turn");
                    } else snprintf(status, sizeof(status), "Your Turn (X)");
                }
                else if (tc.px >= 170 && tc.px <= 300 && tc.py >= 192 && tc.py <= 230) {
                    disconnectOnline();
                    mode = 0;
                    snprintf(status, sizeof(status), "Choose Solo or Online Wi-Fi");
                }
            }
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(dynBuf);

        // --- ÉCRAN DU HAUT (GRILLE 3x3) ---
        C2D_TargetClear(top, cBg);
        C2D_SceneBegin(top);

        C2D_Text tTop;
        C2D_TextParse(&tTop, dynBuf, status);
        C2D_TextOptimize(&tTop);
        C2D_DrawText(&tTop, C2D_WithColor | C2D_AlignCenter, 200.0f, 10.0f, 0.5f, 0.58f, 0.58f, cWhite);

        float gx = 110.0f, gy = 38.0f, sz = 60.0f;
        for (int r = 0; r < 3; r++) {
            for (int c = 0; c < 3; c++) {
                float cx = gx + c * sz, cy = gy + r * sz;
                C2D_DrawRectSolid(cx + 2, cy + 2, 0, sz - 4, sz - 4, cCell);
                drawMark(grid[r * 3 + c], cx + sz / 2, cy + sz / 2, 18.0f, cX, cO, cCell);
            }
        }

        // --- ÉCRAN TACTILE DU BAS ---
        C2D_TargetClear(bot, cBg);
        C2D_SceneBegin(bot);

        if (mode == 0) {
            C2D_Text tTitle, tSolo, tOnline, tSub;
            C2D_TextParse(&tTitle, dynBuf, "TicTacToe3DS");
            C2D_TextParse(&tSolo, dynBuf, "VS BOT (SOLO)");
            C2D_TextParse(&tOnline, dynBuf, "PLAY ONLINE (WI-FI)");
            C2D_TextParse(&tSub, dynBuf, "Press START to exit");
            C2D_TextOptimize(&tTitle); C2D_TextOptimize(&tSolo); C2D_TextOptimize(&tOnline); C2D_TextOptimize(&tSub);

            C2D_DrawText(&tTitle, C2D_WithColor | C2D_AlignCenter, 160.0f, 22.0f, 0.5f, 0.85f, 0.85f, cO);
            C2D_DrawRectSolid(30, 65, 0, 260, 50, cGreen);
            C2D_DrawText(&tSolo, C2D_WithColor | C2D_AlignCenter, 160.0f, 80.0f, 0.5f, 0.65f, 0.65f, cWhite);
            C2D_DrawRectSolid(30, 130, 0, 260, 50, cPurple);
            C2D_DrawText(&tOnline, C2D_WithColor | C2D_AlignCenter, 160.0f, 145.0f, 0.5f, 0.65f, 0.65f, cWhite);
            C2D_DrawText(&tSub, C2D_WithColor | C2D_AlignCenter, 160.0f, 205.0f, 0.5f, 0.45f, 0.45f, C2D_Color32(150,160,180,255));
        } else {
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 3; c++) {
                    float cx = 80.0f + c * 54.0f, cy = 20.0f + r * 54.0f;
                    C2D_DrawRectSolid(cx + 2, cy + 2, 0, 50, 50, cGrid);
                    drawMark(grid[r * 3 + c], cx + 27.0f, cy + 27.0f, 15.0f, cX, cO, cGrid);
                }
            }
            C2D_Text tRe, tMn;
            C2D_TextParse(&tRe, dynBuf, "REMATCH");
            C2D_TextParse(&tMn, dynBuf, "MENU");
            C2D_TextOptimize(&tRe); C2D_TextOptimize(&tMn);

            C2D_DrawRectSolid(20, 192, 0, 130, 38, cGreen);
            C2D_DrawText(&tRe, C2D_WithColor | C2D_AlignCenter, 85.0f, 202.0f, 0.5f, 0.55f, 0.55f, cWhite);
            C2D_DrawRectSolid(170, 192, 0, 130, 38, cRed);
            C2D_DrawText(&tMn, C2D_WithColor | C2D_AlignCenter, 235.0f, 202.0f, 0.5f, 0.55f, 0.55f, cWhite);
        }

        C3D_FrameEnd(0);
    }

    disconnectOnline();
    if (SOC_buffer) { socExit(); free(SOC_buffer); }
    C2D_TextBufDelete(dynBuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
