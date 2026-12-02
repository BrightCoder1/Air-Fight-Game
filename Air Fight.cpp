// ============================================================
//  SKY FIGHTER  -  Pure C++ (Win32 API + GDI), koi external library nahi
//  Compiler: MinGW GCC 6.3.0 (C++14)
//
//  Controls : W A S D / Arrow keys = move, Mouse = aim,
//             Left click (hold) = fire, ESC = exit
//  Rule     : har 10 kills par level up -> enemy speed, enemy bullet
//             speed, spawn rate badhta hai. Player speed aur gun
//             (bullet) speed hamesha enemy se 2% zyada rehti hai.
// ============================================================
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>

static const int W = 1000;
static const int H = 700;
static const COLORREF BG = RGB(8, 10, 28);

// ---------- helpers ----------
struct Vec { float x, y; };
static Vec vAdd(Vec a, Vec b) { Vec r = {a.x + b.x, a.y + b.y}; return r; }
static Vec vSub(Vec a, Vec b) { Vec r = {a.x - b.x, a.y - b.y}; return r; }
static Vec vMul(Vec a, float s) { Vec r = {a.x * s, a.y * s}; return r; }
static float vLen(Vec a) { return std::sqrt(a.x * a.x + a.y * a.y); }
static Vec vNorm(Vec a) {
    float l = vLen(a);
    Vec r = {0, 0};
    if (l > 0.0001f) { r.x = a.x / l; r.y = a.y / l; }
    return r;
}
static float rf(float a, float b) { return a + (rand() % 10001) / 10000.0f * (b - a); }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static COLORREF lerpColor(COLORREF a, COLORREF b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    int r = (int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t);
    int g = (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t);
    int bl = (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
    return RGB(r, g, bl);
}

// ---------- structures ----------
struct Bullet   { Vec pos, vel; bool fromPlayer; bool dead; };
struct Enemy    { Vec pos; float angle; float fireTimer; float orbit; bool entered; bool dead; };
struct Particle { Vec pos, vel; float life, maxLife; COLORREF col; };
struct Star     { float x, y, speed; int size; };

enum State { MENU, PLAY, OVER };

// ---------- global game data ----------
static HWND hwnd;
static HDC g;                      // back buffer DC
static HFONT fonts[5];             // 0:16  1:22  2:30  3:44  4:80
static State state = MENU;
static Vec player;
static float playerAngle = 0;
static float hp = 100;
static int score = 0, kills = 0, level = 1, best = 0;
static float shootCd = 0, spawnTimer = 0, levelMsg = 0;
static std::vector<Bullet> bullets;
static std::vector<Enemy> enemies;
static std::vector<Particle> parts;
static std::vector<Star> stars;

// input
static int mx = W / 2, my = H / 2;
static bool mouseDown = false, clickPressed = false;
static bool enterPressed = false, restartPressed = false;
static int fpsShown = 60;

// ---------- difficulty ----------
static float enemySpeed()        { return 170.0f * (1.0f + 0.12f * (level - 1)); }
static float enemyBulletSpeed()  { return 340.0f * (1.0f + 0.10f * (level - 1)); }
static float spawnInterval()     { return std::max(0.40f, 1.40f - 0.10f * (level - 1)); }
static float enemyFireInterval() { return std::max(0.70f, 2.00f - 0.12f * (level - 1)); }
static int   maxEnemies()        { return 5 + level; }
// Player hamesha enemy se 2% tez:
static float playerSpeed()       { return enemySpeed() * 1.02f; }
static float playerBulletSpeed() { return enemyBulletSpeed() * 1.02f; }

// ---------- drawing helpers (GDI) ----------
static void DrawPoly(const POINT *p, int n, COLORREF fill, COLORREF outline) {
    HBRUSH b = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 2, outline);
    HGDIOBJ ob = SelectObject(g, b);
    HGDIOBJ op = SelectObject(g, GetStockObject(NULL_PEN));
    HGDIOBJ oldPen = SelectObject(g, pen);
    Polygon(g, p, n);
    SelectObject(g, oldPen);
    SelectObject(g, op);
    SelectObject(g, ob);
    DeleteObject(b);
    DeleteObject(pen);
}

static void FillCircle(float x, float y, float r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(g, b);
    HGDIOBJ op = SelectObject(g, GetStockObject(NULL_PEN));
    Ellipse(g, (int)(x - r), (int)(y - r), (int)(x + r) + 1, (int)(y + r) + 1);
    SelectObject(g, op);
    SelectObject(g, ob);
    DeleteObject(b);
}

static void FillRectC(int x, int y, int w, int h, COLORREF c) {
    RECT r = {x, y, x + w, y + h};
    HBRUSH b = CreateSolidBrush(c);
    FillRect(g, &r, b);
    DeleteObject(b);
}

static void FrameRectC(int x, int y, int w, int h, COLORREF c) {
    RECT r = {x, y, x + w, y + h};
    HBRUSH b = CreateSolidBrush(c);
    FrameRect(g, &r, b);
    DeleteObject(b);
}

// align: TA_LEFT, TA_CENTER, TA_RIGHT
static void Text(const char *s, int x, int y, int font, COLORREF c, UINT align) {
    SelectObject(g, fonts[font]);
    SetTextColor(g, c);
    SetTextAlign(g, align | TA_TOP);
    TextOutA(g, x, y, s, (int)std::strlen(s));
}

static POINT Rot(float px, float py, float c, float s, float lx, float ly) {
    POINT p;
    p.x = (LONG)(px + lx * c - ly * s);
    p.y = (LONG)(py + lx * s + ly * c);
    return p;
}

static void DrawShip(Vec p, float ang, float s, COLORREF body, COLORREF accent) {
    float c = std::cos(ang + 1.5707963f), sn = std::sin(ang + 1.5707963f);
    const COLORREF outline = lerpColor(accent, RGB(8, 12, 8), 0.65f);

    const float leftWing[] = {-0.20f, -0.55f, -0.42f, -0.38f, -1.28f, 0.18f,
                              -1.28f, 0.56f, -0.32f, 0.54f, -0.22f, 0.22f};
    const float rightWing[] = {0.20f, -0.55f, 0.42f, -0.38f, 1.28f, 0.18f,
                               1.28f, 0.56f, 0.32f, 0.54f, 0.22f, 0.22f};
    const float leftTail[] = {-0.22f, 0.72f, -0.86f, 1.23f, -0.86f, 1.43f,
                              -0.24f, 1.35f};
    const float rightTail[] = {0.22f, 0.72f, 0.86f, 1.23f, 0.86f, 1.43f,
                               0.24f, 1.35f};
    const float fuselage[] = {0, -1.55f, 0.14f, -1.20f, 0.30f, -0.42f,
                              0.27f, 0.48f, 0.18f, 1.30f, 0.12f, 1.48f,
                              -0.12f, 1.48f, -0.18f, 1.30f, -0.27f, 0.48f,
                              -0.30f, -0.42f, -0.14f, -1.20f};
    const float leftPod[] = {-1.24f, 0.10f, -1.40f, 0.17f, -1.40f, 0.62f,
                             -1.24f, 0.69f};
    const float rightPod[] = {1.24f, 0.10f, 1.40f, 0.17f, 1.40f, 0.62f,
                              1.24f, 0.69f};
    const float canopy[] = {0, -1.08f, 0.16f, -0.91f, 0.20f, -0.48f,
                            0.13f, -0.22f, 0, -0.15f, -0.13f, -0.22f,
                            -0.20f, -0.48f, -0.16f, -0.91f};
    POINT points[12];

    const float *shapes[] = {leftTail, rightTail, leftWing, rightWing,
                             fuselage, leftPod, rightPod, canopy};
    const int counts[] = {4, 4, 6, 6, 11, 4, 4, 8};
    for (int shape = 0; shape < 8; ++shape) {
        for (int i = 0; i < counts[shape]; ++i) {
            points[i] = Rot(p.x, p.y, c, sn,
                            shapes[shape][i * 2] * s,
                            shapes[shape][i * 2 + 1] * s);
        }
        COLORREF fill = shape == 0 || shape == 1 || shape == 5 || shape == 6
                            ? accent
                            : (shape == 7 ? outline : body);
        DrawPoly(points, counts[shape], fill, outline);
    }

    const float wingMarkL[] = {-0.34f, 0.12f, -1.08f, 0.48f, -0.36f, 0.42f};
    const float wingMarkR[] = {0.34f, 0.12f, 1.08f, 0.48f, 0.36f, 0.42f};
    const float *marks[] = {wingMarkL, wingMarkR};
    for (int mark = 0; mark < 2; ++mark) {
        for (int i = 0; i < 3; ++i) {
            points[i] = Rot(p.x, p.y, c, sn,
                            marks[mark][i * 2] * s,
                            marks[mark][i * 2 + 1] * s);
        }
        DrawPoly(points, 3, accent, outline);
    }
}

static void Explode(Vec p, COLORREF c, int n) {
    for (int i = 0; i < n; i++) {
        float a = rf(0, 6.2831f), sp = rf(40, 320);
        float life = rf(0.3f, 0.8f);
        Particle pt;
        pt.pos = p;
        pt.vel.x = std::cos(a) * sp;
        pt.vel.y = std::sin(a) * sp;
        pt.life = life; pt.maxLife = life; pt.col = c;
        parts.push_back(pt);
    }
}

// ---------- game logic ----------
static void ResetGame() {
    player.x = W / 2.0f; player.y = H / 2.0f;
    hp = 100; score = 0; kills = 0; level = 1;
    shootCd = 0; spawnTimer = 0.5f; levelMsg = 0;
    bullets.clear(); enemies.clear(); parts.clear();
}

static void SpawnEnemy() {
    Enemy e;
    int side = rand() % 4;   // 0 top, 1 bottom, 2 left, 3 right
    if (side == 0)      { e.pos.x = rf(0, W); e.pos.y = -40; }
    else if (side == 1) { e.pos.x = rf(0, W); e.pos.y = H + 40; }
    else if (side == 2) { e.pos.x = -40; e.pos.y = rf(0, H); }
    else                { e.pos.x = W + 40; e.pos.y = rf(0, H); }
    e.fireTimer = rf(0.8f, 1.8f);
    e.orbit = (rand() % 2 == 0) ? 1.0f : -1.0f;
    e.entered = false; e.dead = false; e.angle = 0;
    enemies.push_back(e);
}

static bool KeyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static bool isDeadBullet(const Bullet &b)   { return b.dead; }
static bool isDeadEnemy(const Enemy &e)     { return e.dead; }
static bool isDeadParticle(const Particle &p) { return p.life <= 0; }

static void UpdatePlay(float dt) {
    // ----- player movement -----
    Vec d = {0, 0};
    if (KeyDown('W') || KeyDown(VK_UP))    d.y -= 1;
    if (KeyDown('S') || KeyDown(VK_DOWN))  d.y += 1;
    if (KeyDown('A') || KeyDown(VK_LEFT))  d.x -= 1;
    if (KeyDown('D') || KeyDown(VK_RIGHT)) d.x += 1;
    player = vAdd(player, vMul(vNorm(d), playerSpeed() * dt));
    player.x = clampf(player.x, 25, W - 25);
    player.y = clampf(player.y, 25, H - 25);

    // ----- aim + fire -----
    playerAngle = std::atan2((float)my - player.y, (float)mx - player.x);
    shootCd -= dt;
    if (mouseDown && shootCd <= 0) {
        shootCd = 0.16f;
        Vec dir = {std::cos(playerAngle), std::sin(playerAngle)};
        Bullet b;
        b.pos = vAdd(player, vMul(dir, 28));
        b.vel = vMul(dir, playerBulletSpeed());
        b.fromPlayer = true; b.dead = false;
        bullets.push_back(b);
    }

    // ----- spawn enemies -----
    spawnTimer -= dt;
    if (spawnTimer <= 0 && (int)enemies.size() < maxEnemies()) {
        SpawnEnemy();
        spawnTimer = spawnInterval();
    }

    // ----- enemies -----
    for (size_t i = 0; i < enemies.size(); i++) {
        Enemy &e = enemies[i];
        Vec to = vSub(player, e.pos);
        float dist = vLen(to);
        Vec dir = vNorm(to);
        e.angle = std::atan2(to.y, to.x);
        float sp = enemySpeed();
        if (dist > 280)      e.pos = vAdd(e.pos, vMul(dir, sp * dt));
        else if (dist < 200) e.pos = vAdd(e.pos, vMul(dir, -sp * 0.6f * dt));
        else {
            Vec perp = {-dir.y * e.orbit, dir.x * e.orbit};
            e.pos = vAdd(e.pos, vMul(perp, sp * 0.7f * dt));
        }
        if (e.pos.x > 20 && e.pos.x < W - 20 && e.pos.y > 20 && e.pos.y < H - 20) e.entered = true;
        if (e.entered) {
            e.pos.x = clampf(e.pos.x, 20, W - 20);
            e.pos.y = clampf(e.pos.y, 20, H - 20);
            e.fireTimer -= dt;
            if (e.fireTimer <= 0) {
                e.fireTimer = enemyFireInterval() * rf(0.8f, 1.3f);
                float a = e.angle + rf(-0.06f, 0.06f);
                Vec bd = {std::cos(a), std::sin(a)};
                Bullet b;
                b.pos = vAdd(e.pos, vMul(bd, 26));
                b.vel = vMul(bd, enemyBulletSpeed());
                b.fromPlayer = false; b.dead = false;
                bullets.push_back(b);
            }
        }
        // enemy se takkar
        if (vLen(vSub(e.pos, player)) < 32) {
            hp -= 20; e.dead = true;
            Explode(e.pos, RGB(255, 165, 0), 30);
        }
    }

    // ----- bullets -----
    for (size_t i = 0; i < bullets.size(); i++) {
        Bullet &b = bullets[i];
        b.pos = vAdd(b.pos, vMul(b.vel, dt));
        if (b.pos.x < -50 || b.pos.x > W + 50 || b.pos.y < -50 || b.pos.y > H + 50) b.dead = true;
        if (b.dead) continue;
        if (b.fromPlayer) {
            for (size_t j = 0; j < enemies.size(); j++) {
                Enemy &e = enemies[j];
                if (!e.dead && vLen(vSub(b.pos, e.pos)) < 24) {
                    e.dead = true; b.dead = true;
                    Explode(e.pos, RGB(255, 120, 60), 35);
                    score += 10; kills++;
                    if (kills % 10 == 0) { level++; levelMsg = 2.0f; }
                    break;
                }
            }
        } else if (vLen(vSub(b.pos, player)) < 20) {
            b.dead = true; hp -= 10;
            Explode(b.pos, RGB(135, 206, 235), 12);
        }
    }

    // ----- cleanup -----
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), isDeadBullet), bullets.end());
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), isDeadEnemy), enemies.end());

    if (levelMsg > 0) levelMsg -= dt;

    if (hp <= 0) {
        hp = 0;
        Explode(player, RGB(135, 206, 235), 80);
        if (score > best) best = score;
        state = OVER;
    }
}

static void Update(float dt) {
    for (size_t i = 0; i < stars.size(); i++) {
        stars[i].y += stars[i].speed * dt;
        if (stars[i].y > H) { stars[i].y = 0; stars[i].x = rf(0, W); }
    }
    for (size_t i = 0; i < parts.size(); i++) {
        parts[i].pos = vAdd(parts[i].pos, vMul(parts[i].vel, dt));
        parts[i].life -= dt;
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), isDeadParticle), parts.end());

    if (state == MENU) {
        if (enterPressed || clickPressed) { ResetGame(); state = PLAY; }
    } else if (state == PLAY) {
        UpdatePlay(dt);
    } else if (state == OVER) {
        if (restartPressed || enterPressed) { ResetGame(); state = PLAY; }
    }
    enterPressed = restartPressed = clickPressed = false;
}

// ---------- render ----------
static void Render() {
    FillRectC(0, 0, W, H, BG);

    // stars
    for (size_t i = 0; i < stars.size(); i++) {
        Star &s = stars[i];
        COLORREF c = lerpColor(BG, RGB(255, 255, 255), 0.25f + s.size * 0.2f);
        FillRectC((int)s.x, (int)s.y, s.size, s.size, c);
    }

    // bullets
    for (size_t i = 0; i < bullets.size(); i++) {
        Bullet &b = bullets[i];
        COLORREF c = b.fromPlayer ? RGB(80, 255, 255) : RGB(255, 70, 70);
        FillCircle(b.pos.x, b.pos.y, 9, lerpColor(BG, c, 0.28f));
        FillCircle(b.pos.x, b.pos.y, 5, c);
        FillCircle(b.pos.x, b.pos.y, 2, RGB(255, 255, 255));
    }

    // ships
    for (size_t i = 0; i < enemies.size(); i++)
        DrawShip(enemies[i].pos, enemies[i].angle, 20, RGB(210, 65, 55), RGB(120, 30, 28));
    if (state != OVER)
        DrawShip(player, playerAngle, 20, RGB(105, 155, 70), RGB(55, 90, 38));

    // particles
    for (size_t i = 0; i < parts.size(); i++) {
        Particle &p = parts[i];
        float t = p.life / p.maxLife;
        FillCircle(p.pos.x, p.pos.y, 3 * t + 1, lerpColor(BG, p.col, t));
    }

    // HUD
    SetBkMode(g, TRANSPARENT);
    char buf[128];
    sprintf(buf, "SCORE: %d", score);               Text(buf, 15, 10, 1, RGB(255, 255, 255), TA_LEFT);
    sprintf(buf, "LEVEL: %d", level);               Text(buf, 15, 38, 1, RGB(255, 230, 60), TA_LEFT);
    sprintf(buf, "NEXT LEVEL: %d/10", kills % 10);  Text(buf, 15, 68, 0, RGB(200, 200, 200), TA_LEFT);
    sprintf(buf, "BEST: %d", best);                 Text(buf, W - 15, 10, 1, RGB(255, 215, 0), TA_RIGHT);
    sprintf(buf, "FPS: %d", fpsShown);              Text(buf, W - 15, H - 28, 0, RGB(120, 255, 120), TA_RIGHT);

    // health bar
    FillRectC(W / 2 - 100, 14, 200, 16, lerpColor(BG, RGB(255, 255, 255), 0.2f));
    FillRectC(W / 2 - 100, 14, (int)(2.0f * hp), 16, hp > 35 ? RGB(60, 220, 90) : RGB(230, 40, 40));
    FrameRectC(W / 2 - 100, 14, 200, 16, RGB(255, 255, 255));

    if (levelMsg > 0) {
        sprintf(buf, "LEVEL %d - SPEED UP!", level);
        Text(buf, W / 2, 110, 3, lerpColor(BG, RGB(255, 230, 60), levelMsg), TA_CENTER);
    }

    if (state == MENU) {
        Text("SKY FIGHTER", W / 2, 170, 4, RGB(80, 200, 255), TA_CENTER);
        Text("Move: W A S D / Arrow keys     Aim: Mouse     Fire: Left Click", W / 2, 300, 1, RGB(255, 255, 255), TA_CENTER);
        Text("Har 10 kills par speed badhti hai!", W / 2, 336, 1, RGB(255, 230, 60), TA_CENTER);
        Text("Click ya ENTER dabao start karne ke liye", W / 2, 410, 2, RGB(80, 255, 120), TA_CENTER);
    } else if (state == OVER) {
        Text("GAME OVER", W / 2, 200, 4, RGB(255, 60, 60), TA_CENTER);
        sprintf(buf, "Score: %d    Level: %d", score, level);
        Text(buf, W / 2, 310, 2, RGB(255, 255, 255), TA_CENTER);
        Text("Press R ya ENTER - dobara khelo", W / 2, 380, 2, RGB(80, 255, 120), TA_CENTER);
    }

    // crosshair
    HGDIOBJ op = SelectObject(g, GetStockObject(WHITE_PEN));
    HGDIOBJ ob = SelectObject(g, GetStockObject(NULL_BRUSH));
    Ellipse(g, mx - 10, my - 10, mx + 11, my + 11);
    MoveToEx(g, mx - 16, my, NULL); LineTo(g, mx + 17, my);
    MoveToEx(g, mx, my - 16, NULL); LineTo(g, mx, my + 17);
    SelectObject(g, ob);
    SelectObject(g, op);
}

// ---------- window procedure ----------
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEMOVE:
        mx = GET_X_LPARAM(lp); my = GET_Y_LPARAM(lp);
        return 0;
    case WM_LBUTTONDOWN:
        mouseDown = true; clickPressed = true; SetCapture(h);
        mx = GET_X_LPARAM(lp); my = GET_Y_LPARAM(lp);
        return 0;
    case WM_LBUTTONUP:
        mouseDown = false; ReleaseCapture();
        return 0;
    case WM_KILLFOCUS:
        mouseDown = false;
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) DestroyWindow(h);
        else if (wp == VK_RETURN) enterPressed = true;
        else if (wp == 'R') restartPressed = true;
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) { SetCursor(NULL); return TRUE; }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

// ---------- main ----------
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow) {
    srand((unsigned)time(NULL));

    WNDCLASSA wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "SkyFighterWnd";
    RegisterClassA(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = {0, 0, W, H};
    AdjustWindowRect(&r, style, FALSE);
    hwnd = CreateWindowA("SkyFighterWnd", "Sky Fighter", style,
                         (GetSystemMetrics(SM_CXSCREEN) - (r.right - r.left)) / 2,
                         (GetSystemMetrics(SM_CYSCREEN) - (r.bottom - r.top)) / 2,
                         r.right - r.left, r.bottom - r.top, NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);

    // back buffer (double buffering = flicker nahi)
    HDC wdc = GetDC(hwnd);
    g = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateCompatibleBitmap(wdc, W, H);
    SelectObject(g, bmp);
    ReleaseDC(hwnd, wdc);

    int sizes[5] = {16, 22, 30, 44, 80};
    for (int i = 0; i < 5; i++)
        fonts[i] = CreateFontA(sizes[i], 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    SetBkMode(g, TRANSPARENT);
    SetGraphicsMode(g, GM_ADVANCED);

    for (int i = 0; i < 120; i++) {
        Star s;
        s.x = rf(0, W); s.y = rf(0, H); s.speed = rf(20, 120); s.size = 1 + rand() % 3;
        stars.push_back(s);
    }
    ResetGame();

    timeBeginPeriod(1);
    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    const double frameTime = 1.0 / 60.0;     // 60 FPS lock
    double fpsAcc = 0; int fpsCount = 0;

    bool running = true;
    MSG msg;
    while (running) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!running) break;

        QueryPerformanceCounter(&now);
        double dt = (double)(now.QuadPart - last.QuadPart) / (double)freq.QuadPart;
        if (dt < frameTime) {
            if (frameTime - dt > 0.002) Sleep(1);
            continue;
        }
        last = now;
        if (dt > 0.05) dt = 0.05;

        fpsAcc += dt; fpsCount++;
        if (fpsAcc >= 0.5) { fpsShown = (int)(fpsCount / fpsAcc + 0.5); fpsAcc = 0; fpsCount = 0; }

        Update((float)dt);
        Render();

        HDC wd = GetDC(hwnd);
        BitBlt(wd, 0, 0, W, H, g, 0, 0, SRCCOPY);
        ReleaseDC(hwnd, wd);
    }

    timeEndPeriod(1);
    for (int i = 0; i < 5; i++) DeleteObject(fonts[i]);
    DeleteObject(bmp);
    DeleteDC(g);
    return 0;
}