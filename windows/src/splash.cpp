/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * splash.cpp - the start-up splash: a borderless window at the centre
 *              of the screen.  The logo (the rainbow D, the italic
 *              word "D-Modem" and the rainbow pencil line under it) and
 *              a block of text (the version, the build date and the
 *              copyright) fly in from the right edge in 1.5 s.  The
 *              splash closes at 4 s, or at a click or a key press.
 *              "-nosplash" on the command line skips it (main.cpp).
 *
 *              The logo is one bitmap (res/splash.bmp, IDB_SPLASH),
 *              drawn on the background colour of the splash.  The
 *              text is drawn at run time.  Each frame is drawn in a
 *              memory bitmap first, so the motion does not flicker.
 */
#include <string.h>

#include "app.h"
#include "resource.h"

/* the size of the window, and where the logo and the text stop */
enum {
	SPLASH_W = 480, SPLASH_H = 280,
	LOGO_X = 34, LOGO_Y = 48, LOGO_W = 400, LOGO_H = 120,
	TEXT_X = 48, TEXT_Y = 186, TEXT_LINE = 17,
	FLY_MS = 1500, END_MS = 4000, TICK_MS = 15
};

/* the colours of the brand: background, text, dim text, the dots */
#define SPLASH_BG   RGB(0x0a, 0x0f, 0x1c)
#define SPLASH_INK  RGB(0xe8, 0xf0, 0xff)
#define SPLASH_DIM  RGB(0x7f, 0x8b, 0xab)
#define SPLASH_DOT  RGB(0x23, 0x0f, 0x1c)

static struct {
	HBITMAP logo;
	HFONT font;
	DWORD start;
	bool done;
	char date[16];
} sp;

/*
 * splash_ease - Return the ease-out cubic value of the time t from
 * 0 to 1.  The motion is fast at the start and slow at the end.
 */
static double splash_ease(double t)
{
	if (t < 0)
		t = 0;
	if (t > 1)
		t = 1;
	double u = 1 - t;
	return 1 - u * u * u;
}

/*
 * splash_offset - Return how far (in pixels) an item that stops at x
 * is to the right of its stop, ms milliseconds after the start.  At
 * the start, the left edge of the item is at the right edge of the
 * window.
 */
static int splash_offset(int x, DWORD ms)
{
	return (int)((SPLASH_W - x) * (1 - splash_ease(ms / (double)FLY_MS)) + 0.5);
}

/*
 * splash_build_date - Write the build date (from __DATE__, for example
 * "Nov 29 2026") to out, with one space between the parts.
 */
static void splash_build_date(char *out, int n)
{
	const char *d = __DATE__;
	int j = 0;
	for (int i = 0; d[i] && j < n - 1; i++)
		if (d[i] != ' ' || (j > 0 && out[j - 1] != ' '))
			out[j++] = d[i];
	out[j] = '\0';
}

/*
 * splash_draw - Draw the frame of the time ms on dc: the background,
 * the dots, the logo and the text block.
 */
static void splash_draw(HDC dc, DWORD ms)
{
	RECT r = { 0, 0, SPLASH_W, SPLASH_H };
	HBRUSH bg = CreateSolidBrush(SPLASH_BG);
	FillRect(dc, &r, bg);
	DeleteObject(bg);
	/* a faint grid of dots, as on the D-Modem banners */
	for (int y = 12; y < SPLASH_H; y += 24)
		for (int x = 12; x < SPLASH_W; x += 24) {
			SetPixel(dc, x, y, SPLASH_DOT);
			SetPixel(dc, x + 1, y, SPLASH_DOT);
			SetPixel(dc, x, y + 1, SPLASH_DOT);
			SetPixel(dc, x + 1, y + 1, SPLASH_DOT);
		}

	if (sp.logo) {
		HDC mem = CreateCompatibleDC(dc);
		HGDIOBJ old = SelectObject(mem, sp.logo);
		BitBlt(dc, LOGO_X + splash_offset(LOGO_X, ms), LOGO_Y,
		       LOGO_W, LOGO_H, mem, 0, 0, SRCCOPY);
		SelectObject(mem, old);
		DeleteDC(mem);
	}

	char version[64], built[32];
	_snprintf(version, sizeof(version), "Version %s", DMODEM_GUI_VERSION);
	version[sizeof(version) - 1] = '\0';
	_snprintf(built, sizeof(built), "Built %s", sp.date);
	built[sizeof(built) - 1] = '\0';
	const char *lines[] = {
		version, built, "Copyright (C) 2026 D-Modem Authors",
		"AGPL-3.0-only"
	};
	int x = TEXT_X + splash_offset(TEXT_X, ms);
	HGDIOBJ oldf = SelectObject(dc, sp.font ? sp.font : app.mono_font);
	SetBkMode(dc, TRANSPARENT);
	for (int i = 0; i < 4; i++) {
		SetTextColor(dc, i == 0 ? SPLASH_INK : SPLASH_DIM);
		TextOut(dc, x, TEXT_Y + i * TEXT_LINE, lines[i],
			(int)strlen(lines[i]));
	}
	SelectObject(dc, oldf);
}

/*
 * splash_paint - Draw the current frame in a memory bitmap, then copy
 * it to the window in one step.
 */
static void splash_paint(HWND w)
{
	PAINTSTRUCT ps;
	HDC dc = BeginPaint(w, &ps);
	HDC mem = CreateCompatibleDC(dc);
	HBITMAP buf = CreateCompatibleBitmap(dc, SPLASH_W, SPLASH_H);
	HGDIOBJ old = SelectObject(mem, buf);
	splash_draw(mem, GetTickCount() - sp.start);
	BitBlt(dc, 0, 0, SPLASH_W, SPLASH_H, mem, 0, 0, SRCCOPY);
	SelectObject(mem, old);
	DeleteObject(buf);
	DeleteDC(mem);
	EndPaint(w, &ps);
}

/*
 * splash_close - Stop the timer and close the splash window.
 */
static void splash_close(HWND w)
{
	if (sp.done)
		return;
	sp.done = true;
	KillTimer(w, 1);
	DestroyWindow(w);
}

/*
 * splash_proc - The window procedure of the splash: draw each frame,
 * advance the time, and close at the end or at a click or a key.
 */
static LRESULT CALLBACK splash_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
	switch (m) {
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
		splash_paint(w);
		return 0;
	case WM_TIMER:
		if (GetTickCount() - sp.start >= END_MS)
			splash_close(w);
		else
			InvalidateRect(w, NULL, FALSE);
		return 0;
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		splash_close(w);
		return 0;
	case WM_CLOSE:
		splash_close(w);
		return 0;
	}
	return DefWindowProc(w, m, wp, lp);
}

/*
 * splash_wanted - Return false when the command line cmd has the
 * option "-nosplash" (or "/nosplash"), in any case.  Else return true.
 */
bool splash_wanted(const char *cmd)
{
	const char *p = cmd ? cmd : "";
	while (*p) {
		while (*p == ' ' || *p == '\t')
			p++;
		const char *start = p;
		while (*p && *p != ' ' && *p != '\t')
			p++;
		int n = (int)(p - start);
		if (n == 9 && (start[0] == '-' || start[0] == '/') &&
		    !_strnicmp(start + 1, "nosplash", 8))
			return false;
	}
	return true;
}

/*
 * splash_show - Show the splash and return when it closes.  The
 * messages of the other windows of the app go on while it shows.
 * A WM_QUIT that comes while the splash shows is posted again, for
 * the main message loop.
 */
void splash_show(HINSTANCE inst)
{
	memset(&sp, 0, sizeof(sp));
	splash_build_date(sp.date, sizeof(sp.date));
	sp.logo = LoadBitmap(inst, MAKEINTRESOURCE(IDB_SPLASH));
	HDC sdc = GetDC(NULL);
	int h = -MulDiv(11, GetDeviceCaps(sdc, LOGPIXELSY), 96);
	ReleaseDC(NULL, sdc);
	const char *faces[] = { "Lucida Console", "Courier New" };
	for (int i = 0; i < 2 && !sp.font; i++)
		sp.font = CreateFont(h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
				     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
				     CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
				     FIXED_PITCH | FF_MODERN, faces[i]);

	WNDCLASS wc;
	memset(&wc, 0, sizeof(wc));
	wc.lpfnWndProc = splash_proc;
	wc.hInstance = inst;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.lpszClassName = "DModemSplash";
	RegisterClass(&wc);
	int x = (GetSystemMetrics(SM_CXSCREEN) - SPLASH_W) / 2;
	int y = (GetSystemMetrics(SM_CYSCREEN) - SPLASH_H) / 2;
	HWND w = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
				"DModemSplash", "D-Modem", WS_POPUP,
				x, y, SPLASH_W, SPLASH_H, NULL, NULL, inst,
				NULL);
	if (w) {
		sp.start = GetTickCount();
		ShowWindow(w, SW_SHOW);
		SetForegroundWindow(w);
		UpdateWindow(w);
		SetTimer(w, 1, TICK_MS, NULL);
		MSG msg;
		while (!sp.done) {
			if (GetMessage(&msg, NULL, 0, 0) <= 0) {
				PostQuitMessage((int)msg.wParam);
				if (!sp.done)
					DestroyWindow(w);
				break;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}
	if (sp.logo)
		DeleteObject(sp.logo);
	if (sp.font)
		DeleteObject(sp.font);
	sp.logo = NULL;
	sp.font = NULL;
}
