/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * phonebook.cpp - the phone book: names and numbers, kept in [sessions]
 *                 of dmodem.ini (the sessions of the Call dialog), and
 *                 the phone book control of the Modem and Phone pages.
 *
 * The control is a group box with a list (Name, Number) and the New,
 * Edit and Remove buttons.  A click on an entry puts its number in the
 * page's Number box; a double-click (or Enter) dials it.  All the
 * controls show the same entries: a change in one shows in each.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "resource.h"

#define MAX_ENTRIES 64
#define MAX_VIEWS 4

static PhoneEntry entries[MAX_ENTRIES];
static int n_entries;
static bool loaded;

/* the controls, and the function of each that gets a number */
struct View {
	HWND w;
	PhonebookFn fn;
};
static View views[MAX_VIEWS];
static int n_views;

/* Puts the path of dmodem.ini into out. */
static void ini(char *out, int n)
{
	char dir[MAX_PATH];
	app_data_dir(dir, sizeof(dir));
	_snprintf(out, n, "%s\\dmodem.ini", dir);
	out[n - 1] = '\0';
}

/* Reads the entries from [sessions] of dmodem.ini. */
void phonebook_reload()
{
	char path[MAX_PATH], key[32];
	ini(path, sizeof(path));
	n_entries = 0;
	int n = (int)GetPrivateProfileInt("sessions", "count", 0, path);
	for (int i = 0; i < n && n_entries < MAX_ENTRIES; i++) {
		PhoneEntry *e = &entries[n_entries];
		_snprintf(key, sizeof(key), "name%d", i + 1);
		GetPrivateProfileString("sessions", key, "", e->name,
					sizeof(e->name), path);
		_snprintf(key, sizeof(key), "number%d", i + 1);
		GetPrivateProfileString("sessions", key, "", e->number,
					sizeof(e->number), path);
		if (e->name[0])
			n_entries++;
	}
	loaded = true;
}

/* Reads the entries one time, before the first use. */
static void need()
{
	if (!loaded)
		phonebook_reload();
}

/* Writes the entries to [sessions] of dmodem.ini. */
static void save()
{
	char path[MAX_PATH], key[32], v[16];
	ini(path, sizeof(path));
	/* (the section written again: no entries left from before) */
	WritePrivateProfileString("sessions", NULL, NULL, path);
	_snprintf(v, sizeof(v), "%d", n_entries);
	WritePrivateProfileString("sessions", "count", v, path);
	for (int i = 0; i < n_entries; i++) {
		_snprintf(key, sizeof(key), "name%d", i + 1);
		WritePrivateProfileString("sessions", key, entries[i].name, path);
		_snprintf(key, sizeof(key), "number%d", i + 1);
		WritePrivateProfileString("sessions", key, entries[i].number,
					  path);
	}
}

/* Compares two entries by name, for qsort (case is ignored). */
static int by_name(const void *a, const void *b)
{
	return lstrcmpi(((const PhoneEntry *)a)->name,
			((const PhoneEntry *)b)->name);
}

/* Gives the number of entries (see app.h). */
int phonebook_count()
{
	need();
	return n_entries;
}

/* Gives entry i, or NULL (see app.h). */
const PhoneEntry *phonebook_entry(int i)
{
	need();
	return i >= 0 && i < n_entries ? &entries[i] : NULL;
}

/* Gives the index of the entry called name, or -1 (see app.h). */
int phonebook_find(const char *name)
{
	need();
	for (int i = 0; i < n_entries; i++)
		if (!lstrcmpi(entries[i].name, name))
			return i;
	return -1;
}

static void refresh_all(const char *select);

/* Adds or changes an entry, then writes the phone book and fills each
   control again (see app.h). */
bool phonebook_put(const char *old_name, const char *name, const char *number)
{
	need();
	if (!name[0] || !number[0])
		return false;
	int k = old_name ? phonebook_find(old_name) : -1;
	int same = phonebook_find(name);
	/* (a new name that another entry has: that entry changes) */
	if (k < 0 || (same >= 0 && same != k)) {
		if (same >= 0 && k >= 0) {
			memmove(&entries[k], &entries[k + 1],
				(size_t)(n_entries - k - 1) * sizeof(PhoneEntry));
			n_entries--;
			same = phonebook_find(name);
		}
		k = same;
	}
	if (k < 0) {
		if (n_entries >= MAX_ENTRIES)
			return false;
		k = n_entries++;
	}
	_snprintf(entries[k].name, sizeof(entries[k].name), "%s", name);
	entries[k].name[sizeof(entries[k].name) - 1] = '\0';
	_snprintf(entries[k].number, sizeof(entries[k].number), "%s", number);
	entries[k].number[sizeof(entries[k].number) - 1] = '\0';
	qsort(entries, (size_t)n_entries, sizeof(PhoneEntry), by_name);
	save();
	refresh_all(name);
	return true;
}

/* Removes the entry called name, then writes the phone book and fills
   each control again. */
void phonebook_remove(const char *name)
{
	int k = phonebook_find(name);
	if (k < 0)
		return;
	memmove(&entries[k], &entries[k + 1],
		(size_t)(n_entries - k - 1) * sizeof(PhoneEntry));
	n_entries--;
	save();
	refresh_all(NULL);
}

/*
 *    the New and Edit dialog
 */

/* the entry that the dialog changes: its name before ("" for a new
   one), then the name and number typed */
static PhoneEntry editing;
static char editing_old[64];

/* The dialog of one entry: OK keeps the name and number typed. */
static INT_PTR CALLBACK entry_proc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
	(void)lp;
	switch (m) {
	case WM_INITDIALOG:
		SetWindowText(d, editing_old[0] ? "Edit Entry" : "New Entry");
		SendDlgItemMessage(d, IDC_P_NAME, EM_LIMITTEXT,
				   sizeof(editing.name) - 1, 0);
		SendDlgItemMessage(d, IDC_P_NUMBER, EM_LIMITTEXT,
				   sizeof(editing.number) - 1, 0);
		SetDlgItemText(d, IDC_P_NAME, editing.name);
		SetDlgItemText(d, IDC_P_NUMBER, editing.number);
		return TRUE;
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case IDOK:
			GetDlgItemText(d, IDC_P_NAME, editing.name,
				       sizeof(editing.name));
			GetDlgItemText(d, IDC_P_NUMBER, editing.number,
				       sizeof(editing.number));
			if (!editing.name[0] || !editing.number[0]) {
				MessageBox(d, "Type a name and a number.",
					   "Phone Book", MB_OK | MB_ICONINFORMATION);
				return TRUE;
			}
			EndDialog(d, IDOK);
			return TRUE;
		case IDCANCEL:
			EndDialog(d, IDCANCEL);
			return TRUE;
		}
		break;
	}
	return FALSE;
}

/* Shows the dialog for the entry called name (NULL: a new entry, with
   number as its number) and keeps what the user typed. */
static void edit_entry(HWND owner, const char *name, const char *number)
{
	memset(&editing, 0, sizeof(editing));
	editing_old[0] = '\0';
	int k = name ? phonebook_find(name) : -1;
	if (k >= 0) {
		editing = entries[k];
		strcpy(editing_old, entries[k].name);
	} else if (number) {
		_snprintf(editing.number, sizeof(editing.number), "%s", number);
		editing.number[sizeof(editing.number) - 1] = '\0';
	}
	if (DialogBoxParam(app.inst, MAKEINTRESOURCE(IDD_PHONEBOOK), owner,
			   entry_proc, 0) != IDOK)
		return;
	if (!phonebook_put(editing_old[0] ? editing_old : NULL, editing.name,
			   editing.number))
		MessageBox(owner, "The phone book is full.", "Phone Book",
			   MB_OK | MB_ICONINFORMATION);
}

/*
 *    the control
 */

static void fit_columns(HWND lv);

/* Gives the view of the control w, or NULL. */
static View *view_of(HWND w)
{
	for (int i = 0; i < n_views; i++)
		if (views[i].w == w)
			return &views[i];
	return NULL;
}

/* Gives the name of the entry selected in the control w, or NULL. */
static const char *selected(HWND w)
{
	HWND lv = GetDlgItem(w, IDC_P_LIST);
	int r = ListView_GetNextItem(lv, -1, LVNI_SELECTED);
	const PhoneEntry *e = phonebook_entry(r);
	return e ? e->name : NULL;
}

/* Enables Edit and Remove when an entry is selected. */
static void buttons(HWND w)
{
	bool sel = selected(w) != NULL;
	EnableWindow(GetDlgItem(w, IDC_P_EDIT), sel);
	EnableWindow(GetDlgItem(w, IDC_P_REMOVE), sel);
}

/* Fills the list of the control w with the entries, select (if not
   NULL) selected. */
static void fill(HWND w, const char *select)
{
	HWND lv = GetDlgItem(w, IDC_P_LIST);
	ListView_DeleteAllItems(lv);
	for (int i = 0; i < n_entries; i++) {
		char name[80], number[160];
		to_ansi(entries[i].name, name, sizeof(name));
		to_ansi(entries[i].number, number, sizeof(number));
		LVITEM it;
		memset(&it, 0, sizeof(it));
		it.mask = LVIF_TEXT;
		it.iItem = i;
		it.pszText = name;
		ListView_InsertItem(lv, &it);
		ListView_SetItemText(lv, i, 1, number);
		if (select && !lstrcmpi(entries[i].name, select)) {
			ListView_SetItemState(lv, i, LVIS_SELECTED | LVIS_FOCUSED,
					      LVIS_SELECTED | LVIS_FOCUSED);
			ListView_EnsureVisible(lv, i, FALSE);
		}
	}
	fit_columns(lv);
	buttons(w);
}

/* Fills each control again, select (if not NULL) selected. */
static void refresh_all(const char *select)
{
	for (int i = 0; i < n_views; i++)
		fill(views[i].w, select);
}

/* Gives the number of the entry selected in w to the page: dial true
   dials it. */
static void pick(HWND w, bool dial)
{
	View *v = view_of(w);
	const char *name = selected(w);
	int k = name ? phonebook_find(name) : -1;
	if (v && v->fn && k >= 0)
		v->fn(entries[k].number, dial);
}

/* the list's window procedure before ours (one for all the lists) */
static WNDPROC list_old;

/* The list of a control: Enter dials the entry selected, Delete removes
   it. */
static LRESULT CALLBACK list_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
	if (m == WM_KEYDOWN && wp == VK_RETURN) {
		pick(GetParent(w), true);
		return 0;
	}
	if (m == WM_GETDLGCODE && lp) {
		MSG *msg = (MSG *)lp;
		if (msg->message == WM_KEYDOWN && msg->wParam == VK_RETURN)
			return DLGC_WANTMESSAGE;
	}
	return CallWindowProc(list_old, w, m, wp, lp);
}

/* Sets the widths of the columns of the list lv to fill its client
   area, so that the list has no horizontal scroll bar. */
static void fit_columns(HWND lv)
{
	RECT r;
	GetClientRect(lv, &r);
	int cw = r.right - r.left;
	if (cw < 40)
		return;
	int nw = cw * 45 / 100;
	ListView_SetColumnWidth(lv, 0, nw);
	ListView_SetColumnWidth(lv, 1, cw - nw);
}

/* Puts the parts of the control w (cw by ch pixels) in their places:
   the buttons at the right of the list when the control is wide, else
   below it. */
static void layout(HWND w, int cw, int ch)
{
	int bw = 80, bh = 24;
	MoveWindow(GetDlgItem(w, IDC_P_BOX), 0, 0, cw, ch, TRUE);
	HWND lv = GetDlgItem(w, IDC_P_LIST);
	int ids[3] = { IDC_P_NEW, IDC_P_EDIT, IDC_P_REMOVE };
	if (cw >= 400) {
		int lh = ch - 22 - 12;
		if (lh < 3 * (bh + 6))
			lh = 3 * (bh + 6);
		MoveWindow(lv, 12, 22, cw - 24 - bw - 12, lh, TRUE);
		for (int i = 0; i < 3; i++)
			MoveWindow(GetDlgItem(w, ids[i]), cw - 12 - bw,
				   22 + i * (bh + 6), bw, bh, TRUE);
	} else {
		int lh = ch - 22 - bh - 20;
		if (lh < 30)
			lh = 30;
		MoveWindow(lv, 12, 22, cw - 24, lh, TRUE);
		int x = 12, gap = 6;
		bw = (cw - 24 - 2 * gap) / 3;
		if (bw > 80)
			bw = 80;
		for (int i = 0; i < 3; i++, x += bw + gap)
			MoveWindow(GetDlgItem(w, ids[i]), x, 22 + lh + 8, bw, bh,
				   TRUE);
	}
	fit_columns(lv);
}

/* The window procedure of the control: its buttons and its list. */
static LRESULT CALLBACK book_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
	switch (m) {
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case IDC_P_NEW: {
			/* (the number that the page has now, as the start) */
			char n[128];
			n[0] = '\0';
			GetWindowText(GetDlgItem(GetParent(w),
						 (int)GetWindowLongPtr(w, GWLP_USERDATA)),
				      n, sizeof(n));
			edit_entry(app.main, NULL, n);
			return 0;
		}
		case IDC_P_EDIT:
			if (selected(w)) {
				char name[64];
				strcpy(name, selected(w));
				edit_entry(app.main, name, NULL);
			}
			return 0;
		case IDC_P_REMOVE:
			if (selected(w)) {
				char name[64], q[128];
				strcpy(name, selected(w));
				_snprintf(q, sizeof(q), "Remove %s from the phone "
					  "book?", name);
				q[sizeof(q) - 1] = '\0';
				if (MessageBox(app.main, q, "Phone Book",
					       MB_OKCANCEL | MB_ICONQUESTION) == IDOK)
					phonebook_remove(name);
			}
			return 0;
		}
		return 0;
	case WM_NOTIFY: {
		NMHDR *h = (NMHDR *)lp;
		if (h->idFrom != IDC_P_LIST)
			break;
		if (h->code == NM_DBLCLK) {
			pick(w, true);
		} else if (h->code == LVN_ITEMCHANGED) {
			NMLISTVIEW *nl = (NMLISTVIEW *)lp;
			if ((nl->uNewState & LVIS_SELECTED) &&
			    !(nl->uOldState & LVIS_SELECTED))
				pick(w, false);
			buttons(w);
		}
		return 0;
	}
	case WM_SIZE:
		layout(w, LOWORD(lp), HIWORD(lp));
		return 0;
	case WM_CTLCOLORSTATIC:
	case WM_CTLCOLORBTN:
	case WM_DRAWITEM:
		return SendMessage(GetParent(w), m, wp, lp);
	case WM_DESTROY:
		for (int i = 0; i < n_views; i++)
			if (views[i].w == w) {
				views[i] = views[--n_views];
				break;
			}
		break;
	}
	return DefWindowProc(w, m, wp, lp);
}

/* Makes a phone book control on parent (see app.h). */
HWND phonebook_new(HWND parent, int id, int number_id, PhonebookFn fn)
{
	static bool registered;
	if (!registered) {
		WNDCLASS wc;
		memset(&wc, 0, sizeof(wc));
		wc.lpfnWndProc = book_proc;
		wc.hInstance = app.inst;
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
		wc.lpszClassName = "DModemPhonebook";
		RegisterClass(&wc);
		registered = true;
	}
	need();
	HWND w = CreateWindowEx(WS_EX_CONTROLPARENT, "DModemPhonebook", "",
				WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, parent,
				(HMENU)(INT_PTR)id, app.inst, NULL);
	/* (the page's Number box, for New) */
	SetWindowLongPtr(w, GWLP_USERDATA, (LONG_PTR)number_id);
	make_child("BUTTON", "Phone Book", BS_GROUPBOX, w, IDC_P_BOX);
	HWND lv = make_child(WC_LISTVIEW, "", WS_TABSTOP | LVS_REPORT |
			     LVS_SINGLESEL | LVS_SHOWSELALWAYS, w, IDC_P_LIST,
			     WS_EX_CLIENTEDGE);
	ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT);
	LVCOLUMN c;
	memset(&c, 0, sizeof(c));
	c.mask = LVCF_TEXT | LVCF_WIDTH;
	c.pszText = (char *)"Name";
	c.cx = 140;
	ListView_InsertColumn(lv, 0, &c);
	c.pszText = (char *)"Number";
	c.cx = 160;
	ListView_InsertColumn(lv, 1, &c);
	WNDPROC old = (WNDPROC)SetWindowLongPtr(lv, GWLP_WNDPROC,
						(LONG_PTR)list_proc);
	if (!list_old)
		list_old = old;
	make_child("BUTTON", "Ne&w...", WS_TABSTOP, w, IDC_P_NEW);
	make_child("BUTTON", "&Edit...", WS_TABSTOP, w, IDC_P_EDIT);
	make_child("BUTTON", "Remo&ve", WS_TABSTOP, w, IDC_P_REMOVE);
	if (n_views < MAX_VIEWS) {
		views[n_views].w = w;
		views[n_views].fn = fn;
		n_views++;
	}
	fill(w, NULL);
	return w;
}
