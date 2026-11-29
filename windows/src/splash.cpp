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
 *              The splash uses the colours of the user's scheme (the
 *              button face and the button text), as the rest of the
 *              app does.  The logo is in two bitmaps: on black
 *              (res/splash-k.bmp) and on white (res/splash-w.bmp).
 *              The difference of the two gives the transparency of
 *              each pixel, so the logo is mixed with the button face
 *              colour one time, when the splash opens.  This needs no
 *              alpha blend function, so it works on Windows 95.  The
 *              text is drawn at run time.  Each frame is drawn in a
 *              memory bitmap first, so the motion does not flicker.
 */
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "resource.h"

/* the size of the window, and where the logo and the text stop */
enum {
	SPLASH_W = 480, SPLASH_H = 280,
	LOGO_X = 34, LOGO_Y = 48, LOGO_W = 400, LOGO_H = 120,
	TEXT_X = 48, TEXT_Y = 186,
	FLY_MS = 1500, END_MS = 4000, TICK_MS = 15
};

static struct {
	HBITMAP logo;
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
	HBRUSH bg = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
	FillRect(dc, &r, bg);
	DeleteObject(bg);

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
	/* the dialog font of the system; the version line is bold */
	HGDIOBJ oldf = SelectObject(dc, app.font);
	TEXTMETRIC tm;
	GetTextMetrics(dc, &tm);
	int line = tm.tmHeight + tm.tmExternalLeading + 2;
	SetBkMode(dc, TRANSPARENT);
	SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
	for (int i = 0; i < 4; i++) {
		SelectObject(dc, i == 0 ? app.bold_font : app.font);
		TextOut(dc, x, TEXT_Y + i * line, lines[i],
			(int)strlen(lines[i]));
	}
	SelectObject(dc, oldf);
	/* the raised 3D edge of a Windows 95 window */
	DrawEdge(dc, &r, EDGE_RAISED, BF_RECT);
}

/*
 * splash_logo - Load the logo on black and on white, and return one
 * bitmap of the logo on the colour bg.  Each channel of a pixel is
 * k + (w - k) * bg / 255, where k and w are the channel on black and
 * on white.  Return NULL when a bitmap does not load.
 */
static HBITMAP splash_logo(HINSTANCE inst, COLORREF bg)
{
	HBITMAP k = LoadBitmap(inst, MAKEINTRESOURCE(IDB_SPLASH_K));
	HBITMAP w = LoadBitmap(inst, MAKEINTRESOURCE(IDB_SPLASH_W));
	int stride = (LOGO_W * 3 + 3) & ~3;
	unsigned char *pk = (unsigned char *)malloc(stride * LOGO_H);
	unsigned char *pw = (unsigned char *)malloc(stride * LOGO_H);
	HBITMAP out = NULL;
	HDC dc = GetDC(NULL);
	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth = LOGO_W;
	bi.bmiHeader.biHeight = LOGO_H;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 24;
	bi.bmiHeader.biCompression = BI_RGB;
	BITMAPINFO bi2 = bi;
	if (k && w && pk && pw &&
	    GetDIBits(dc, k, 0, LOGO_H, pk, &bi, DIB_RGB_COLORS) == LOGO_H &&
	    GetDIBits(dc, w, 0, LOGO_H, pw, &bi2, DIB_RGB_COLORS) == LOGO_H) {
		/* (a DIB keeps blue, green, red in this order) */
		int b[3] = { GetBValue(bg), GetGValue(bg), GetRValue(bg) };
		for (int y = 0; y < LOGO_H; y++)
			for (int x = 0; x < LOGO_W * 3; x++) {
				int i = y * stride + x;
				int d = pw[i] - pk[i];
				if (d < 0)
					d = 0;
				int v = pk[i] + d * b[x % 3] / 255;
				pk[i] = (unsigned char)(v > 255 ? 255 : v);
			}
		out = CreateCompatibleBitmap(dc, LOGO_W, LOGO_H);
		if (out)
			SetDIBits(dc, out, 0, LOGO_H, pk, &bi, DIB_RGB_COLORS);
	}
	ReleaseDC(NULL, dc);
	free(pk);
	free(pw);
	if (k)
		DeleteObject(k);
	if (w)
		DeleteObject(w);
	return out;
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
	sp.logo = splash_logo(inst, GetSysColor(COLOR_BTNFACE));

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
	sp.logo = NULL;
}
