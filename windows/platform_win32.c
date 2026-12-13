#define WIN32_LEAN_AND_MEAN
#include "cozy_core.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#define WM_TRAY       (WM_USER + 1)
#define ID_SNOW       101
#define ID_RAIN       102
#define ID_LEAVES     103
#define ID_PETALS     104
#define ID_FIRE       105
#define ID_EMBERS     106
#define ID_CLEAR      107
#define ID_SNOWBALL   108
#define ID_SNOWMAN    109
#define ID_CLRSNOWMAN 110
#define ID_PLOUGH     111
#define ID_FROST      112
#define ID_GARLAND    113
#define ID_DESKTOP    114
#define ID_EXIT       115

static CozyState g;
static HWND g_hwnd = NULL;
static HDC g_dc = NULL;
static HBITMAP g_bmp = NULL;
static uint32_t *g_px = NULL;
static int g_bw = 0, g_bh = 0;
static NOTIFYICONDATAA g_nid;
static CozySpan g_tmp_spans[MAX_WIN_SPANS];
static int g_tmp_count = 0;

static void keep_over_desktop(HWND h) {
    if (!h) return;
    if (!IsWindowVisible(h) || IsIconic(h)) {
        ShowWindow(h, SW_SHOWNOACTIVATE);
    }
    HWND z = (g.place == PLACE_DESKTOP) ? HWND_BOTTOM : HWND_TOPMOST;
    SetWindowPos(h, z, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static BOOL CALLBACK enum_cb(HWND h, LPARAM lp) {
    (void)lp;
    if (g_tmp_count >= MAX_WIN_SPANS || h == g_hwnd || !IsWindowVisible(h) || IsIconic(h)) return TRUE;
    if (GetWindowLongA(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    RECT r;
    if (GetWindowRect(h, &r) && (r.right - r.left) > 60 && r.top > 0 && r.top < g.h - 20) {
        g_tmp_spans[g_tmp_count++] = (CozySpan){r.left, r.right, r.top, 0.0f};
    }
    return TRUE;
}

static void refresh_spans(void) {
    g_tmp_count = 0;
    EnumWindows(enum_cb, 0);
    cozy_update_spans(&g, g_tmp_spans, g_tmp_count);
}

static void ensure_buf(int w, int h) {
    if (g_bmp && g_bw == w && g_bh == h) return;
    if (g_bmp) DeleteObject(g_bmp);
    if (!g_dc) g_dc = CreateCompatibleDC(NULL);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    g_bmp = CreateDIBSection(g_dc, &bmi, DIB_RGB_COLORS, (void **)&g_px, NULL, 0);
    SelectObject(g_dc, g_bmp);
    g_bw = w;
    g_bh = h;
}

static inline void px_set(int x, int y, uint8_t r, uint8_t gr, uint8_t b, uint8_t a) {
    if (x < 0 || y < 0 || x >= g_bw || y >= g_bh || a == 0) return;
    g_px[y * g_bw + x] = ((uint32_t)a << 24) |
                         (((uint32_t)r * a / 255) << 16) |
                         (((uint32_t)gr * a / 255) << 8) |
                         ((uint32_t)b * a / 255);
}

static void disk_draw(int cx, int cy, int rad, uint8_t r, uint8_t gr, uint8_t b, uint8_t a) {
    int r2 = rad * rad;
    for (int dy = -rad; dy <= rad; dy++) {
        for (int dx = -rad; dx <= rad; dx++) {
            if (dx * dx + dy * dy <= r2) px_set(cx + dx, cy + dy, r, gr, b, a);
        }
    }
}

static void render(HWND h) {
    int w = GetSystemMetrics(SM_CXSCREEN);
    int hgt = GetSystemMetrics(SM_CYSCREEN);
    cozy_resize(&g, w, hgt);
    ensure_buf(w, hgt);
    if (!g_px) return;

    memset(g_px, 0, (size_t)w * (size_t)hgt * sizeof(uint32_t));

    if (g.garland) {
        const uint8_t cols[4][3] = {{255,64,64},{255,210,50},{64,230,115},{255,242,190}};
        for (int x = 24, idx = 0; x < w - 16; x += 48, idx++) {
            uint8_t a = (uint8_t)(110 + 135 * (0.5 + 0.5 * sin(g.time * 2.5 + idx)));
            disk_draw(x, 12, 4, cols[idx % 4][0], cols[idx % 4][1], cols[idx % 4][2], a);
        }
    }

    if (g.frost) {
        for (int y = 0; y < 110 && y < hgt; y++) {
            uint8_t a = (uint8_t)(100 - y * 100 / 110);
            for (int x = 0; x < w; x++) px_set(x, y, 215, 240, 255, a);
        }
    }

    if (g.mode != MODE_CLEAR) {
        if (g.mode == MODE_SNOW && g.place != PLACE_TOP_STRIP) {
            int bins = w < MAX_PILE_X ? w : MAX_PILE_X;
            for (int x = 0; x < bins; x++) {
                int ph = (int)g.pile[x];
                for (int dy = 0; dy < ph; dy++) px_set(x, hgt - 1 - dy, 245, 250, 255, 230);
            }
            for (int k = 0; k < g.span_count; k++) {
                int sh = (int)g.spans[k].snow_h;
                for (int x = g.spans[k].x1; x < g.spans[k].x2 && x < w; x++) {
                    for (int dy = 0; dy < sh; dy++) {
                        px_set(x, g.spans[k].y - dy, 245, 250, 255, 230);
                    }
                }
            }
        }
        int count = (int)(g.intensity * MAX_PARTICLES);
        if (count > MAX_PARTICLES) count = MAX_PARTICLES;
        for (int i = 0; i < count; i++) {
            CozyParticle *p = &g.flakes[i];
            int px = (int)p->x, py = (int)p->y;
            int rad = (int)(p->size * g.size);
            if (rad < 1) rad = 1;
            uint8_t a = (uint8_t)(p->alpha * 255.0f);
            if (g.mode == MODE_SNOW) disk_draw(px, py, rad, 255, 255, 255, a);
            else if (g.mode == MODE_RAIN) {
                for (int k = 0; k < rad + 6; k++) px_set(px, py + k, 180, 220, 255, (uint8_t)(a * 0.6f));
            } else if (g.mode == MODE_LEAVES) disk_draw(px, py, rad, 220, 110, 40, a);
            else if (g.mode == MODE_PETALS) disk_draw(px, py, rad, 255, 185, 215, a);
            else if (g.mode == MODE_FIREFLIES) {
                disk_draw(px, py, rad * 2, 210, 255, 90, (uint8_t)(a * 0.25f));
                disk_draw(px, py, rad, 230, 255, 130, a);
            } else if (g.mode == MODE_EMBERS) disk_draw(px, py, rad, 255, 135, 30, a);
        }
    }

    for (int i = 0; i < g.snowman_count; i++) {
        if (g.snowman[i].active) {
            disk_draw((int)g.snowman[i].x, (int)g.snowman[i].y, (int)g.snowman[i].radius, 248, 252, 255, 240);
        }
    }
    for (int i = 0; i < MAX_SNOWBALLS; i++) {
        if (g.balls[i].active) {
            disk_draw((int)g.balls[i].x, (int)g.balls[i].y, (int)g.balls[i].radius, 255, 255, 255, 245);
        }
    }

    POINT src = {0, 0}, dst = {0, 0};
    SIZE sz = {w, hgt};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(h, NULL, &dst, &sz, g_dc, &src, 0, &bf, ULW_ALPHA);
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    static int tick_n = 0;
    switch (msg) {
        case WM_TIMER:
            if (++tick_n >= 15) {
                tick_n = 0;
                refresh_spans();
            }
            keep_over_desktop(h);
            cozy_step(&g, 0.033f);
            render(h);
            return 0;
        case WM_SHOWWINDOW:
            if (!wp) {
                ShowWindow(h, SW_SHOWNOACTIVATE);
                keep_over_desktop(h);
                return 0;
            }
            break;
        case WM_TRAY:
            if (lp == WM_RBUTTONUP || lp == WM_LBUTTONUP) {
                POINT pt; GetCursorPos(&pt);
                HMENU m = CreatePopupMenu();
                AppendMenuA(m, MF_STRING, ID_SNOW, "Snow");
                AppendMenuA(m, MF_STRING, ID_RAIN, "Rain");
                AppendMenuA(m, MF_STRING, ID_LEAVES, "Leaves");
                AppendMenuA(m, MF_STRING, ID_PETALS, "Petals");
                AppendMenuA(m, MF_STRING, ID_FIRE, "Fireflies");
                AppendMenuA(m, MF_STRING, ID_EMBERS, "Embers");
                AppendMenuA(m, MF_STRING, ID_CLEAR, "Clear");
                AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                AppendMenuA(m, MF_STRING, ID_SNOWBALL, "Throw Snowball");
                AppendMenuA(m, MF_STRING, ID_SNOWMAN, "Add Snowman Ball");
                AppendMenuA(m, MF_STRING, ID_CLRSNOWMAN, "Clear Snowman");
                AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                AppendMenuA(m, MF_STRING, ID_PLOUGH, "Snowplough");
                AppendMenuA(m, MF_STRING, ID_FROST, "Toggle Frost");
                AppendMenuA(m, MF_STRING, ID_GARLAND, "Toggle Garland");
                AppendMenuA(m, MF_STRING, ID_DESKTOP, g.place == PLACE_DESKTOP ? "Place: Over Windows" : "Place: Wallpaper Only");
                AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                AppendMenuA(m, MF_STRING, ID_EXIT, "Quit");
                SetForegroundWindow(h);
                TrackPopupMenu(m, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, h, NULL);
                DestroyMenu(m);
            }
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_SNOW: cozy_set_mode(&g, MODE_SNOW); break;
                case ID_RAIN: cozy_set_mode(&g, MODE_RAIN); break;
                case ID_LEAVES: cozy_set_mode(&g, MODE_LEAVES); break;
                case ID_PETALS: cozy_set_mode(&g, MODE_PETALS); break;
                case ID_FIRE: cozy_set_mode(&g, MODE_FIREFLIES); break;
                case ID_EMBERS: cozy_set_mode(&g, MODE_EMBERS); break;
                case ID_CLEAR: cozy_set_mode(&g, MODE_CLEAR); break;
                case ID_SNOWBALL:
                    cozy_start_drag_ball(&g, (float)g.w * 0.5f, (float)g.h * 0.25f);
                    cozy_release_drag_ball(&g, 5.0f, -3.5f);
                    break;
                case ID_SNOWMAN: {
                    float rad = 28.0f - (float)(g.snowman_count % 3) * 5.0f;
                    cozy_add_snowman_ball(&g, (float)g.w * 0.75f, (float)g.h - 140.0f, rad);
                    break;
                }
                case ID_CLRSNOWMAN: cozy_clear_snowman(&g); break;
                case ID_PLOUGH: cozy_plough(&g); break;
                case ID_FROST: g.frost = !g.frost; break;
                case ID_GARLAND: g.garland = !g.garland; break;
                case ID_DESKTOP:
                    g.place = (g.place == PLACE_DESKTOP) ? PLACE_OVER : PLACE_DESKTOP;
                    break;
                case ID_EXIT: PostQuitMessage(0); break;
            }
            keep_over_desktop(h);
            render(h);
            return 0;
        case WM_DESTROY:
            Shell_NotifyIconA(NIM_DELETE, &g_nid);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
    (void)hPrev; (void)cmd; (void)show;
    srand((unsigned int)time(NULL));
    int w = GetSystemMetrics(SM_CXSCREEN), hgt = GetSystemMetrics(SM_CYSCREEN);
    cozy_init(&g, w, hgt);

    WNDCLASSA wc; ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = wnd_proc; wc.hInstance = hInst; wc.lpszClassName = "CozyDeskWin";
    RegisterClassA(&wc);

    g_hwnd = CreateWindowExA(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, "CozyDesk", WS_POPUP, 0, 0, w, hgt, NULL, NULL, hInst, NULL
    );

    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid); g_nid.hWnd = g_hwnd; g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY; g_nid.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    lstrcpyA(g_nid.szTip, "CozyDesk");
    Shell_NotifyIconA(NIM_ADD, &g_nid);

    keep_over_desktop(g_hwnd);
    SetTimer(g_hwnd, 1, 33, NULL);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}