/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * main.cpp - the main window: a tab for each page (Modem, Phone,
 *            Terminal, Remote, Settings, Call Stats, Log) and a status
 *            bar
 */
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "resource.h"

App app;

static HWND status_bar;
/* The parts of the status bar: the call stage (or Ready / Not ready) at
   the left, and the time of the stage at the right edge. A message
   replaces the stage for MESSAGE_MS. */
enum { SB_STAGE, SB_TIME, SB_PARTS };
#define MESSAGE_MS 5000
/* the last message (ANSI), and when it stops (GetTickCount); 0 when no
   message shows */
static char message[512];
static DWORD message_until;
static void show_state();

enum { PAGE_MODEM, PAGE_PHONE, PAGE_TERM, PAGE_REMOTE, PAGE_SETTINGS,
       PAGE_STATS, PAGE_LOG, PAGES };
static const char *const page_names[PAGES] = {
	"Modem", "Phone", "Terminal", "Remote", "Settings", "Call Stats",
	"Log"
};

HWND make_child(const char *cls, const char *text, DWORD style, HWND parent,
		int id, DWORD ex)
{
	HWND w = CreateWindowEx(ex, cls, text, WS_CHILD | WS_VISIBLE | style,
				0, 0, 10, 10, parent, (HMENU)(INT_PTR)id,
				app.inst, NULL);
	SendMessage(w, WM_SETFONT, (WPARAM)app.font, TRUE);
	return w;
}

int utf8_encode(unsigned long c, char *o)
{
	if (c < 0x80) {
		o[0] = (char)c;
		return 1;
	}
	if (c < 0x800) {
		o[0] = (char)(0xC0 | (c >> 6));
		o[1] = (char)(0x80 | (c & 0x3F));
		return 2;
	}
	if (c < 0x10000) {
		o[0] = (char)(0xE0 | (c >> 12));
		o[1] = (char)(0x80 | ((c >> 6) & 0x3F));
		o[2] = (char)(0x80 | (c & 0x3F));
		return 3;
	}
	o[0] = (char)(0xF0 | (c >> 18));
	o[1] = (char)(0x80 | ((c >> 12) & 0x3F));
	o[2] = (char)(0x80 | ((c >> 6) & 0x3F));
	o[3] = (char)(0x80 | (c & 0x3F));
	return 4;
}

/* (by hand: Windows 95 has no CP_UTF8) */
void to_ansi(const char *s, char *out, int n)
{
	int o = 0;
	const unsigned char *p = (const unsigned char *)s;
	while (*p && o + 2 < n) {
		unsigned long c = *p++;
		int more = 0;
		if (c >= 0xF0) {
			c &= 0x07;
			more = 3;
		} else if (c >= 0xE0) {
			c &= 0x0F;
			more = 2;
		} else if (c >= 0xC0) {
			c &= 0x1F;
			more = 1;
		}
		while (more-- && (*p & 0xC0) == 0x80)
			c = (c << 6) | (*p++ & 0x3F);
		if (c < 0x80) {
			out[o++] = (char)c;
			continue;
		}
		WCHAR w = c < 0x10000 ? (WCHAR)c : (WCHAR)'?';
		char mb[8];
		BOOL lossy = FALSE;
		int k = WideCharToMultiByte(CP_ACP, 0, &w, 1, mb, sizeof(mb),
					    NULL, &lossy);
		if (k <= 0 || lossy) {
			out[o++] = '?';
			continue;
		}
		for (int i = 0; i < k && o + 1 < n; i++)
			out[o++] = mb[i];
	}
	out[o] = '\0';
}

/* Shows a message in the stage part of the status bar for MESSAGE_MS.
   After that time, the call stage shows again. */
void app_message(const char *text)
{
	to_ansi(text, message, sizeof(message));
	message_until = GetTickCount() + MESSAGE_MS;
	if (!message_until)
		message_until = 1;
	show_state();
}

void app_log(const char *line)
{
	log_append(line);
}

/* when the call was connected (GetTickCount), 0 when not online */
static DWORD online_at;
/* when the timed stage started (GetTickCount): dialling, answering, or
   the call; 0 when no stage is timed. The seconds that the status bar
   shows. */
static DWORD stage_at;
static long stage_shown = -1;
/* the number that the last call dials, empty when it is not known (an
   ATD that the user types on the Terminal page) */
static char dial_number[128];

/* Keeps the number that a call dials, to show it in the status bar
   while the modem dials. */
void app_dialling(const char *number)
{
	_snprintf(dial_number, sizeof(dial_number), "%s", number);
	dial_number[sizeof(dial_number) - 1] = '\0';
}

/* Gets the group of a modem state for the stage timer: 1 for dialling
   or answering, 2 for a data call, 3 for a voice call, 0 for a state
   with no timer. A change of group starts the timer again. */
static int timed_group(int st)
{
	switch (st) {
	case DMC_DIALING:
	case DMC_ANSWERING:
		return 1;
	case DMC_ONLINE:
	case DMC_ONLINE_COMMAND:
		return 2;
	case DMC_VOICE:
	case DMC_VOICEMAIL:
		return 3;
	}
	return 0;
}

/* Writes the connection of a data call to t: the rate and the
   protocols of the CONNECT line ("CONNECT 31200/V34/LAPM" gives
   " at 31200 bps V34/LAPM"). Writes an empty text when the CONNECT line
   has no rate or protocols. */
static void link_text(char *t, int n)
{
	t[0] = '\0';
	const char *c = dmc_connect_text(app.s);
	if (!c)
		return;
	if (!strncmp(c, "CONNECT", 7))
		c += 7;
	while (*c == ' ')
		c++;
	int rate = dmc_connect_rate(app.s);
	if (rate > 0) {
		while (*c >= '0' && *c <= '9')
			c++;
		while (*c == '/' || *c == ' ')
			c++;
		_snprintf(t, n, " at %d bps%s%s", rate, *c ? " " : "", c);
	} else if (*c) {
		_snprintf(t, n, " (%s)", c);
	}
	t[n - 1] = '\0';
}

/* Writes the call stage for the status bar to t: "Ready" or the reason
   for "Not ready" when there is no call, else the stage of the call
   ("Dialling 5551234", "Ringing", "Connected" and so on). */
static void stage_text(int st, char *t, int n)
{
	const char *num = dmc_caller_number(app.s);
	const char *name = dmc_caller_name(app.s);
	switch (st) {
	case DMC_CLOSED:
		if (pathview_not_ready(t, n))
			return;
		_snprintf(t, n, "%s", link_running() ? "Starting the modem" :
			  "Not ready: the modem is off");
		break;
	case DMC_IDLE:
		if (pathview_not_ready(t, n))
			return;
		_snprintf(t, n, "Ready");
		break;
	case DMC_DIALING:
		_snprintf(t, n, "Dialling%s%s", dial_number[0] ? " " : "",
			  dial_number);
		break;
	case DMC_RINGING: {
		int rings = dmc_ring_count(app.s);
		_snprintf(t, n, "Ringing%s%s%s%s (ring %d)",
			  num && *num ? ": " : "", num ? num : "",
			  name && *name ? " " : "", name ? name : "",
			  rings > 0 ? rings : 1);
		break;
	}
	case DMC_ANSWERING:
		_snprintf(t, n, "Answering");
		break;
	case DMC_ONLINE:
	case DMC_ONLINE_COMMAND: {
		char l[256];
		link_text(l, sizeof(l));
		_snprintf(t, n, "Connected%s%s", l,
			  st == DMC_ONLINE_COMMAND ? " (command mode)" : "");
		break;
	}
	case DMC_HANGING_UP:
		_snprintf(t, n, "Hanging up");
		break;
	case DMC_CONFIGURATOR:
		_snprintf(t, n, "Busy: the configurator runs");
		break;
	case DMC_VOICE:
		_snprintf(t, n, "Voice call");
		break;
	case DMC_VOICEMAIL:
		_snprintf(t, n, "Taking a message");
		break;
	default:
		_snprintf(t, n, "%s", dmc_state_name(st));
		break;
	}
	t[n - 1] = '\0';
}

/* Shows the call stage (or a message that has not timed out) and the
   timer in the status bar. The timer is "0:01:05", as HyperTerminal
   shows it. */
static void show_state()
{
	char t[512];
	int st = dmc_state(app.s);
	if (message_until && (int)(GetTickCount() - message_until) >= 0)
		message_until = 0;
	if (message_until)
		SendMessage(status_bar, SB_SETTEXT, SB_STAGE, (LPARAM)message);
	else {
		stage_text(st, t, sizeof(t));
		SendMessage(status_bar, SB_SETTEXT, SB_STAGE, (LPARAM)t);
	}
	t[0] = '\0';
	if (stage_at) {
		long s = (long)((GetTickCount() - stage_at) / 1000);
		stage_shown = s;
		/* (two tabs: the status bar aligns the text on the right) */
		_snprintf(t, sizeof(t), "\t\t%ld:%02ld:%02ld", s / 3600,
			  s / 60 % 60, s % 60);
		t[sizeof(t) - 1] = '\0';
	}
	SendMessage(status_bar, SB_SETTEXT, SB_TIME, (LPARAM)t);
	/* (the tip of the tray icon: the stage, not a message) */
	stage_text(st, t, sizeof(t));
	tray_state(st, t);
}

/* Shows the status bar again when the timer moved on by a second, or
   when the message timed out. */
static void state_tick()
{
	if ((stage_at && (long)((GetTickCount() - stage_at) / 1000) !=
	     stage_shown) ||
	    (message_until && (int)(GetTickCount() - message_until) >= 0))
		show_state();
}

/* Updates the pages and the status bar for the state of the modem. */
void app_state()
{
	int st = dmc_state(app.s);
	bool on = st == DMC_ONLINE || st == DMC_ONLINE_COMMAND;
	bool was_online = online_at != 0;
	if (on && !online_at)
		online_at = GetTickCount() ? GetTickCount() : 1;
	else if (!on)
		online_at = 0;
	static int group;
	int g = timed_group(st);
	if (g != group)
		stage_at = g ? (GetTickCount() ? GetTickCount() : 1) : 0;
	group = g;
	if (st == DMC_IDLE)
		dial_number[0] = '\0';
	/* Terminal Settings: Exit program upon disconnecting */
	if (was_online && !online_at && termset_exit_on_disconnect())
		PostMessage(app.main, WM_CLOSE, 0, 0);
	modem_page_state();
	voice_state();
	term_state();
	settings_state();
	/* (after settings_state: it updates the path, which tells if the
	   modem is ready) */
	show_state();
}

void app_opened()
{
	app_state();
	call_opened();
	settings_load();
	stats_refresh();
}

void app_closed()
{
	settings_clear();
	app_state();
}

void app_event(const dmc_event *ev)
{
	switch (ev->type) {
	case DMC_EV_STATE: {
		int was = app.last_state;
		app.last_state = ev->state;
		app_state();
		if (ev->state == DMC_IDLE &&
		    (was == DMC_ONLINE || was == DMC_ONLINE_COMMAND ||
		     was == DMC_HANGING_UP || was == DMC_DIALING ||
		     was == DMC_ANSWERING))
			stats_refresh();
		if (ev->state == DMC_IDLE && was == DMC_CONFIGURATOR)
			settings_load();
		break;
	}
	case DMC_EV_RESULT:
		if (!strcmp(ev->result, "RING")) {
			/* (the stage shows the ring and its count) */
			message_until = 0;
			show_state();
			if (GetForegroundWindow() != app.main)
				FlashWindow(app.main, TRUE);
		} else if (ev->result[0] && strncmp(ev->result, "CONNECT", 7)) {
			/* (not CONNECT: the stage shows the rate) */
			app_message(ev->result);
			if (!ev->ok)
				tray_failed();
		}
		break;
	case DMC_EV_CALLER:
		app_state();
		break;
	case DMC_EV_VOICE:
	case DMC_EV_MESSAGE:
		voice_event(ev);
		break;
	}
}

/* a page's labels (static controls) and group boxes under its other
   controls, and clipped by them (WS_CLIPSIBLINGS): a label paints all of
   its rectangle, and without this it paints over a control that it
   overlaps. The group boxes go lowest. (Only the pages: in a dialog box,
   a label's mnemonic goes to the control after it in this order.) */
static void lower_labels(HWND page)
{
	HWND kids[128];
	int n = 0;
	for (HWND c = GetWindow(page, GW_CHILD); c && n < 128;
	     c = GetWindow(c, GW_HWNDNEXT))
		kids[n++] = c;
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < n; i++) {
			char cls[16];
			if (!GetClassName(kids[i], cls, sizeof(cls)))
				continue;
			LONG st = GetWindowLong(kids[i], GWL_STYLE);
			bool group = !lstrcmpi(cls, "BUTTON") &&
				(st & BS_TYPEMASK) == BS_GROUPBOX;
			bool label = !lstrcmpi(cls, "STATIC");
			if (pass == 0 ? !label : !group)
				continue;
			SetWindowLong(kids[i], GWL_STYLE, st | WS_CLIPSIBLINGS);
			SetWindowPos(kids[i], HWND_BOTTOM, 0, 0, 0, 0,
				     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
				     SWP_FRAMECHANGED);
		}
	}
}

static int page_now;

/* the line of the page shown, for the Transfer menu: the Remote page's
   login, else the modem */
static XferLine *line_now()
{
	return page_now == PAGE_REMOTE ? &remote_line : &term_line;
}

/* the terminal of the page shown, for the Edit menu: NULL on a page
   with none */
static HWND view_now()
{
	if (page_now != PAGE_TERM && page_now != PAGE_REMOTE)
		return NULL;
	XferLine *l = line_now();
	return l->view ? *l->view : NULL;
}

/* a call's ATD answered: its result when it failed (NO CARRIER, BUSY) */
static void call_done(const dmc_event *ev, void *data)
{
	(void)data;
	if (!ev->ok)
		app_message(ev->result);
}

static void show_page(int i)
{
	page_now = i;
	for (int p = 0; p < PAGES; p++)
		ShowWindow(app.pages[p], p == i ? SW_SHOW : SW_HIDE);
	if (i == PAGE_TERM)
		SetFocus(GetWindow(app.pages[i], GW_CHILD));
	else if (i == PAGE_REMOTE)
		remote_focus();
}

static void layout()
{
	RECT r;
	GetClientRect(app.main, &r);
	SendMessage(status_bar, WM_SIZE, 0, 0);
	RECT sb;
	GetWindowRect(status_bar, &sb);
	int sbh = sb.bottom - sb.top;
	/* the stage at the left, the timer at the right edge; the timer
	   ends before the size grip, which would cover it */
	int grip = GetSystemMetrics(SM_CXVSCROLL);
	int parts[SB_PARTS] = { r.right - grip - 80, r.right - grip };
	SendMessage(status_bar, SB_SETPARTS, SB_PARTS, (LPARAM)parts);
	/* (a part gets no text before it is made) */
	show_state();
	MoveWindow(app.tabs, 4, 4, r.right - 8, r.bottom - sbh - 8, TRUE);
	RECT in = { 0, 0, r.right - 8, r.bottom - sbh - 8 };
	TabCtrl_AdjustRect(app.tabs, FALSE, &in);
	int x = in.left + 4, y = in.top + 4;
	int w = in.right - in.left, h = in.bottom - in.top;
	for (int p = 0; p < PAGES; p++)
		MoveWindow(app.pages[p], x, y, w, h, TRUE);
	modem_page_layout(app.pages[PAGE_MODEM], w, h);
	voice_page_layout(app.pages[PAGE_PHONE], w, h);
	term_page_layout(app.pages[PAGE_TERM], w, h);
	remote_page_layout(app.pages[PAGE_REMOTE], w, h);
	settings_page_layout(app.pages[PAGE_SETTINGS], w, h);
	stats_page_layout(app.pages[PAGE_STATS], w, h);
	log_page_layout(app.pages[PAGE_LOG], w, h);
}

static void about()
{
	MessageBox(app.main,
		   "D-Modem " DMODEM_GUI_VERSION "\r\n\r\n"
		   "The front panel of D-Modem, the open V.92 softmodem.\r\n"
		   "https://github.com/D-Modem/gui\r\n\r\n"
		   "Copyright (C) 2026 D-Modem Authors. AGPL-3.0-only.",
		   "About D-Modem", MB_OK | MB_ICONINFORMATION);
}

static LRESULT CALLBACK main_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
	switch (m) {
	case WM_CREATE: {
		app.main = w;
		status_bar = CreateStatusWindow(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
						"", w, IDC_STATUS);
		app.tabs = make_child(WC_TABCONTROL, "", WS_CLIPSIBLINGS, w,
				      IDC_TABS);
		for (int p = 0; p < PAGES; p++) {
			TCITEM it;
			memset(&it, 0, sizeof(it));
			it.mask = TCIF_TEXT;
			it.pszText = (char *)page_names[p];
			TabCtrl_InsertItem(app.tabs, p, &it);
		}
		app.pages[PAGE_MODEM] = modem_page_new(w);
		app.pages[PAGE_PHONE] = voice_page_new(w);
		app.pages[PAGE_TERM] = term_page_new(w);
		app.pages[PAGE_REMOTE] = remote_page_new(w);
		app.pages[PAGE_SETTINGS] = settings_page_new(w);
		app.pages[PAGE_STATS] = stats_page_new(w);
		app.pages[PAGE_LOG] = log_page_new(w);
		for (int p = 0; p < PAGES; p++) {
			SetWindowPos(app.pages[p], HWND_TOP, 0, 0, 0, 0,
				     SWP_NOMOVE | SWP_NOSIZE);
			lower_labels(app.pages[p]);
		}
		show_page(PAGE_MODEM);
		SetTimer(w, TIMER_PUMP, 50, NULL);
		tray_init(w);
		app_state();
		return 0;
	}
	case WM_ACTIVATE: {
		/* the control with the focus kept while another window (a
		   dialog box) is active, and given back after: the default
		   gives the focus to this window */
		static HWND last_focus;
		if (LOWORD(wp) == WA_INACTIVE) {
			HWND f = GetFocus();
			if (f && IsChild(w, f))
				last_focus = f;
		} else if (last_focus && IsWindow(last_focus) &&
			   IsWindowVisible(last_focus) &&
			   IsWindowEnabled(last_focus)) {
			SetFocus(last_focus);
			return 0;
		}
		break;
	}
	case WM_SIZE:
		layout();
		return 0;
	case WM_GETMINMAXINFO: {
		MINMAXINFO *mm = (MINMAXINFO *)lp;
		mm->ptMinTrackSize.x = 560;
		mm->ptMinTrackSize.y = 420;
		return 0;
	}
	case WM_NOTIFY: {
		NMHDR *n = (NMHDR *)lp;
		if (n->hwndFrom == app.tabs && n->code == TCN_SELCHANGE)
			show_page(TabCtrl_GetCurSel(app.tabs));
		break;
	}
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case IDM_LINE:
			if (line_dialog(w, &app.cfg)) {
				config_save(&app.cfg);
				app_state();
			}
			return 0;
		case IDM_ASCII:
			ascii_dialog(w);
			return 0;
		case IDM_CALL: {
			char n[128];
			if (dmc_state(app.s) != DMC_IDLE) {
				app_message(link_running() ?
					    "The modem is not idle: disconnect first" :
					    "Start the modem first (Modem menu)");
				return 0;
			}
			if (!call_dialog(w, n, sizeof(n)))
				return 0;
			char cmd[140];
			_snprintf(cmd, sizeof(cmd), "ATD%s", n);
			cmd[sizeof(cmd) - 1] = '\0';
			app_dialling(n);
			link_command(cmd, 0, call_done, NULL);
			/* (the call on the Terminal page, as HyperTerminal) */
			TabCtrl_SetCurSel(app.tabs, PAGE_TERM);
			show_page(PAGE_TERM);
			return 0;
		}
		case IDM_WAITCALL:
			call_wait(!call_waiting());
			return 0;
		case IDM_DISCONNECT:
			if (line_now() == &remote_line) {
				remote_stop();
			} else {
				dmc_hangup(app.s);
				link_pump();
			}
			return 0;
		case IDM_TERMSET:
			termset_dialog(w, line_now() == &remote_line);
			return 0;
		case IDM_BREAK:
			if (line_now() == &remote_line ? remote_break() : link_break())
				app_message("Break sent");
			else
				app_message(line_now() == &remote_line ?
					    "This connection cannot send a break (Telnet only)" :
					    "This line cannot send a break (a COM port only)");
			return 0;
		case IDM_START:
			if (link_running())
				link_stop();
			else
				link_start();
			return 0;
		case IDM_EXIT:
			DestroyWindow(w);
			return 0;
		case IDM_ABOUT:
			about();
			return 0;
		case IDM_SEND:
			xfer_send_dialog(line_now(), -1);
			return 0;
		case IDM_RECEIVE:
			xfer_receive_dialog(line_now());
			return 0;
		case IDM_AUTORECV:
			xfer_set_auto(!xfer_auto());
			return 0;
		case IDM_XZSTD:
			xfer_set_zstd(!xfer_zstd());
			return 0;
		case IDM_XCANCEL:
			xfer_cancel();
			return 0;
		case IDM_EDCOPY:
			if (view_now())
				termview_copy(view_now());
			return 0;
		case IDM_EDPASTE:
			if (view_now())
				termview_paste(view_now());
			return 0;
		case IDM_SELALL:
			if (view_now())
				termview_select_all(view_now());
			return 0;
		case IDM_FPRINT:
			capture_print(line_now());
			return 0;
		case IDM_CAPTURE:
			capture_text_start(line_now());
			return 0;
		case IDM_CAPPAUSE:
			capture_text_pause(line_now(),
					   capture_text_state(line_now()) == CAPTURE_ON);
			return 0;
		case IDM_CAPSTOP:
			capture_text_stop(line_now());
			return 0;
		case IDM_CAPPRINT:
			capture_printer(line_now(),
					capture_printer_state(line_now()) == CAPTURE_OFF);
			return 0;
		case IDM_PRNPAUSE:
			capture_printer_pause(line_now(),
					      capture_printer_state(line_now()) == CAPTURE_ON);
			return 0;
		}
		break;
	case WM_INITMENUPOPUP: {
		HMENU m = (HMENU)wp;
		bool busy = xfer_running();
		EnableMenuItem(m, IDM_SEND, MF_BYCOMMAND | (busy ? MF_GRAYED : MF_ENABLED));
		EnableMenuItem(m, IDM_RECEIVE, MF_BYCOMMAND | (busy ? MF_GRAYED : MF_ENABLED));
		EnableMenuItem(m, IDM_XCANCEL, MF_BYCOMMAND | (busy ? MF_ENABLED : MF_GRAYED));
		{
			int st = dmc_state(app.s);
			bool remote = line_now() == &remote_line;
			EnableMenuItem(m, IDM_CALL, MF_BYCOMMAND |
				       (st == DMC_IDLE ? MF_ENABLED : MF_GRAYED));
			CheckMenuItem(m, IDM_WAITCALL, MF_BYCOMMAND |
				      (call_waiting() ? MF_CHECKED : MF_UNCHECKED));
			EnableMenuItem(m, IDM_DISCONNECT, MF_BYCOMMAND |
				       (remote || st == DMC_DIALING ||
					st == DMC_ANSWERING || st == DMC_ONLINE ||
					st == DMC_ONLINE_COMMAND ? MF_ENABLED : MF_GRAYED));
		}
		CheckMenuItem(m, IDM_AUTORECV, MF_BYCOMMAND |
			      (xfer_auto() ? MF_CHECKED : MF_UNCHECKED));
		CheckMenuItem(m, IDM_XZSTD, MF_BYCOMMAND |
			      (xfer_zstd() ? MF_CHECKED : MF_UNCHECKED));
		HWND v = view_now();
		UINT has_view = v ? MF_ENABLED : MF_GRAYED;
		EnableMenuItem(m, IDM_EDCOPY, MF_BYCOMMAND |
			       (v && termview_has_selection(v) ? MF_ENABLED : MF_GRAYED));
		EnableMenuItem(m, IDM_EDPASTE, MF_BYCOMMAND | has_view);
		EnableMenuItem(m, IDM_SELALL, MF_BYCOMMAND | has_view);
		EnableMenuItem(m, IDM_FPRINT, MF_BYCOMMAND | has_view);
		XferLine *l = line_now();
		int ct = capture_text_state(l), cp = capture_printer_state(l);
		EnableMenuItem(m, IDM_CAPTURE, MF_BYCOMMAND |
			       (ct == CAPTURE_OFF ? MF_ENABLED : MF_GRAYED));
		EnableMenuItem(m, IDM_CAPPAUSE, MF_BYCOMMAND |
			       (ct != CAPTURE_OFF ? MF_ENABLED : MF_GRAYED));
		CheckMenuItem(m, IDM_CAPPAUSE, MF_BYCOMMAND |
			      (ct == CAPTURE_PAUSED ? MF_CHECKED : MF_UNCHECKED));
		EnableMenuItem(m, IDM_CAPSTOP, MF_BYCOMMAND |
			       (ct != CAPTURE_OFF ? MF_ENABLED : MF_GRAYED));
		CheckMenuItem(m, IDM_CAPPRINT, MF_BYCOMMAND |
			      (cp != CAPTURE_OFF ? MF_CHECKED : MF_UNCHECKED));
		EnableMenuItem(m, IDM_PRNPAUSE, MF_BYCOMMAND |
			       (cp != CAPTURE_OFF ? MF_ENABLED : MF_GRAYED));
		CheckMenuItem(m, IDM_PRNPAUSE, MF_BYCOMMAND |
			      (cp == CAPTURE_PAUSED ? MF_CHECKED : MF_UNCHECKED));
		break;
	}
	case WM_TIMER:
		if (wp == TIMER_PUMP || wp == TIMER_VOICE)
			link_pump();
		else if (wp == TIMER_REMOTE)
			remote_tick();
		xfer_pump();
		capture_tick();
		state_tick();
		tray_tick();
		return 0;
	case WM_APP_XFER:
		xfer_message(wp, lp);
		return 0;
	case WM_APP_SOCKET:
		link_socket(wp, lp);
		return 0;
	case WM_APP_EMBED:
		link_embed(wp, lp);
		return 0;
	case WM_APP_REMOTE:
		remote_socket(wp, lp);
		return 0;
	case WM_APP_SSH:
		remote_ssh(lp);
		return 0;
	case WM_DESTROY:
		tray_remove();
		KillTimer(w, TIMER_PUMP);
		KillTimer(w, TIMER_VOICE);
		audio_stop();
		remote_stop();
		capture_close_all();
		if (link_running())
			link_stop();
		PostQuitMessage(0);
		return 0;
	}
	if (tray_message(m, wp, lp))
		return 0;
	return DefWindowProc(w, m, wp, lp);
}

static HFONT font(const char *face, int points, int weight)
{
	HDC dc = GetDC(NULL);
	int h = -MulDiv(points, GetDeviceCaps(dc, LOGPIXELSY), 72);
	ReleaseDC(NULL, dc);
	return CreateFont(h, 0, 0, 0, weight, FALSE, FALSE, FALSE,
			  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
			  CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
			  FIXED_PITCH | FF_MODERN, face);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
	(void)prev;
	(void)cmd;
	/* (the whole command line: the picolibc start-up code gives no
	   cmd) */
	bool splash = splash_wanted(GetCommandLineA());
	app.inst = inst;
	InitCommonControls();
	WSADATA wsa;
	WSAStartup(MAKEWORD(1, 1), &wsa);

	/* the system's dialog font (MS Sans Serif on 9x, Tahoma or Segoe
	   UI later), bold and large versions of it, and a terminal font */
	NONCLIENTMETRICS ncm;
	memset(&ncm, 0, sizeof(ncm));
	ncm.cbSize = sizeof(ncm);
	if (SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
		app.font = CreateFontIndirect(&ncm.lfMessageFont);
	else
		app.font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
	LOGFONT lf;
	GetObject(app.font, sizeof(lf), &lf);
	lf.lfWeight = FW_BOLD;
	app.bold_font = CreateFontIndirect(&lf);
	lf.lfHeight = lf.lfHeight * 2;
	app.big_font = CreateFontIndirect(&lf);
	app.mono_font = font("Lucida Console", 10, FW_NORMAL);
	if (!app.mono_font)
		app.mono_font = font("Courier New", 10, FW_NORMAL);

	config_load(&app.cfg);
	app.s = dmc_session_new();

	WNDCLASS wc;
	memset(&wc, 0, sizeof(wc));
	wc.lpfnWndProc = main_proc;
	wc.hInstance = inst;
	wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(IDI_APP));
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
	wc.lpszMenuName = MAKEINTRESOURCE(IDR_MENU);
	wc.lpszClassName = "DModemMain";
	if (!RegisterClass(&wc))
		return 1;
	HWND w = CreateWindowEx(0, "DModemMain", "D-Modem",
				WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
				CW_USEDEFAULT, CW_USEDEFAULT, 720, 560, NULL,
				NULL, inst, NULL);
	if (!w)
		return 1;
	/* the splash shows before the main window, which is ready
	   behind it */
	if (splash)
		splash_show(inst);
	ShowWindow(w, show);
	if (splash)
		SetForegroundWindow(w);
	UpdateWindow(w);
	/* a modem that is set up starts at once */
	if (app.cfg.line != LINE_DMODEMD || config_sip_ready(&app.cfg) ||
	    app.cfg.usb[0])
		link_start();

	MSG msg;
	while (GetMessage(&msg, NULL, 0, 0) > 0) {
		if (xfer_dialog_key(&msg))
			continue;
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
	dmc_session_free(app.s);
	WSACleanup();
	return (int)msg.wParam;
}

#ifdef __PICOLIBC__
/* (picolibc's start-up code needs a main, also when the entry point is
   WinMainCRTStartup, which calls WinMain: see windows/CMakeLists.txt) */
int main(void)
{
	return WinMain(GetModuleHandleA(NULL), NULL, (LPSTR)"", SW_SHOWDEFAULT);
}
#endif
