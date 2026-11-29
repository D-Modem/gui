/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * tray.cpp - the icon of the app in the notification area (the tray).
 *            The icon shows the call stage:
 *              - No call: the app icon (the D-Modem logo).
 *              - A call starts (dialling, ringing, answering): a
 *                computer with signal arcs, in an animation.
 *              - A call is connected: two computers. The back computer
 *                lights when data goes out. The front computer lights
 *                when data comes in.
 *              - A call failed (BUSY, NO CARRIER): the two computers
 *                and a red disc with a cross, for FAIL_MS.
 *            The tip of the icon is the text of the status bar. A click
 *            on the icon shows the main window.
 *
 *            The winport build (Linux, macOS, Haiku) has no
 *            notification area, so there these functions do nothing.
 */
#include "app.h"
#include "resource.h"

#ifndef DMODEM_WINPORT
#include <shellapi.h>

/* the id of the icon, and the message of its mouse events */
#define TRAY_ID 1
#define WM_APP_TRAY (WM_APP + 20)
/* how long a computer stays lit after data (ms); the time of a frame of
   the animation (ms) */
#define LIT_MS 150
#define FRAME_MS 400
/* how long the icon of a failed call shows (ms) */
#define FAIL_MS 5000

enum { TRAY_NONE, TRAY_IDLE, TRAY_DIAL, TRAY_NET };

static HWND owner;
static bool added;
static int kind = TRAY_NONE;
static int frame;
static DWORD frame_at;
static unsigned long tx_seen, rx_seen;
static DWORD tx_until, rx_until;
/* when the icon of a failed call stops (GetTickCount), 0 for none */
static DWORD fail_until;
/* the icon and the tip that the tray shows now */
static int shown_icon = -1;
static char tip[64];
static UINT taskbar_created;

/* Gets the icon resource for the icon number n: 0 is the app icon, 1 to
   3 are the frames of a call that starts, 4 to 7 are a connected call
   (4 + 2 * data out + data in), 8 is a failed call. */
static HICON icon_of(int n)
{
	static HICON icons[9];
	static const int ids[9] = {
		IDI_APP, IDI_TRAY_DIAL0, IDI_TRAY_DIAL1, IDI_TRAY_DIAL2,
		IDI_TRAY_NET00, IDI_TRAY_NET01, IDI_TRAY_NET10, IDI_TRAY_NET11,
		IDI_TRAY_FAIL
	};
	if (!icons[n])
		icons[n] = (HICON)LoadImage(app.inst, MAKEINTRESOURCE(ids[n]),
					    IMAGE_ICON,
					    GetSystemMetrics(SM_CXSMICON),
					    GetSystemMetrics(SM_CYSMICON), 0);
	return icons[n];
}

/* Fills the structure of the icon for Shell_NotifyIcon. Uses the size
   of the first version of the structure, so that Windows 95 accepts
   it. */
static void fill(NOTIFYICONDATA *d, UINT flags)
{
	memset(d, 0, sizeof(*d));
#ifdef NOTIFYICONDATA_V1_SIZE
	d->cbSize = NOTIFYICONDATA_V1_SIZE;
#else
	d->cbSize = sizeof(*d);
#endif
	d->hWnd = owner;
	d->uID = TRAY_ID;
	d->uFlags = flags;
	d->uCallbackMessage = WM_APP_TRAY;
}

/* Gets the icon number for the call stage and the data flow now. */
static int icon_now()
{
	DWORD now = GetTickCount();
	switch (kind) {
	case TRAY_DIAL:
		if (now - frame_at >= FRAME_MS) {
			frame = (frame + 1) % 3;
			frame_at = now;
		}
		return 1 + frame;
	case TRAY_NET: {
		unsigned long tx, rx;
		link_traffic(&tx, &rx);
		if (tx != tx_seen)
			tx_until = now + LIT_MS;
		if (rx != rx_seen)
			rx_until = now + LIT_MS;
		tx_seen = tx;
		rx_seen = rx;
		bool t = (int)(tx_until - now) > 0;
		bool r = (int)(rx_until - now) > 0;
		return 4 + (t ? 2 : 0) + (r ? 1 : 0);
	}
	}
	if (fail_until && (int)(fail_until - now) > 0)
		return 8;
	fail_until = 0;
	return 0;
}

/* Puts the icon and the tip in the notification area, or changes them
   when they are different from the last ones. */
static void show(bool tip_changed)
{
	if (!owner)
		return;
	int n = icon_now();
	if (added && n == shown_icon && !tip_changed)
		return;
	NOTIFYICONDATA d;
	fill(&d, NIF_ICON | NIF_TIP | NIF_MESSAGE);
	d.hIcon = icon_of(n);
	lstrcpyn(d.szTip, tip, sizeof(tip));
	if (!added)
		added = Shell_NotifyIcon(NIM_ADD, &d) != FALSE;
	else
		Shell_NotifyIcon(NIM_MODIFY, &d);
	shown_icon = n;
}

/* Puts the app icon in the notification area of the main window w. */
void tray_init(HWND w)
{
	owner = w;
	taskbar_created = RegisterWindowMessage("TaskbarCreated");
	kind = TRAY_IDLE;
	lstrcpyn(tip, "D-Modem", sizeof(tip));
	show(true);
}

/* Sets the icon for the modem state st and sets the tip to text (ANSI).
   A change of the call stage starts the icon again from its first
   frame. */
void tray_state(int st, const char *text)
{
	int k = TRAY_IDLE;
	if (st == DMC_DIALING || st == DMC_RINGING || st == DMC_ANSWERING)
		k = TRAY_DIAL;
	else if (st == DMC_ONLINE || st == DMC_ONLINE_COMMAND)
		k = TRAY_NET;
	if (k != kind) {
		kind = k;
		frame = 0;
		frame_at = GetTickCount();
		link_traffic(&tx_seen, &rx_seen);
		tx_until = rx_until = 0;
	}
	char t[64];
	_snprintf(t, sizeof(t), "D-Modem: %s", text);
	t[sizeof(t) - 1] = '\0';
	bool changed = strcmp(t, tip) != 0;
	if (changed)
		lstrcpyn(tip, t, sizeof(tip));
	show(changed);
}

/* Moves the animation on, lights the computers for the data flow, and
   ends the icon of a failed call.
   The main window's timer calls it. */
void tray_tick()
{
	if (kind == TRAY_DIAL || kind == TRAY_NET || fail_until)
		show(false);
}

/* Shows the icon of a failed call for FAIL_MS. The main window calls it
   for a result such as BUSY or NO CARRIER. */
void tray_failed()
{
	fail_until = GetTickCount() + FAIL_MS;
	if (!fail_until)
		fail_until = 1;
	show(false);
}

/* Handles a message of the main window for the icon: a click shows the
   main window, and a new taskbar (Explorer started again) gets the icon
   again. Returns true when the message was for the icon. */
bool tray_message(UINT m, WPARAM wp, LPARAM lp)
{
	(void)wp;
	if (m == WM_APP_TRAY) {
		if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK ||
		    lp == WM_RBUTTONUP) {
			if (IsIconic(owner))
				ShowWindow(owner, SW_RESTORE);
			SetForegroundWindow(owner);
		}
		return true;
	}
	if (taskbar_created && m == taskbar_created) {
		added = false;
		show(true);
		return true;
	}
	return false;
}

/* Removes the icon from the notification area. */
void tray_remove()
{
	if (!added)
		return;
	NOTIFYICONDATA d;
	fill(&d, 0);
	Shell_NotifyIcon(NIM_DELETE, &d);
	added = false;
}

#else /* DMODEM_WINPORT */

/* (no notification area: these functions do nothing) */
void tray_init(HWND w) { (void)w; }
void tray_state(int st, const char *text) { (void)st; (void)text; }
void tray_tick() {}
void tray_failed() {}
bool tray_message(UINT m, WPARAM wp, LPARAM lp)
{
	(void)m; (void)wp; (void)lp;
	return false;
}
void tray_remove() {}

#endif
