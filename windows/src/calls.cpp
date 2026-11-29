/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * calls.cpp - the Call menu's Call dialog: the sessions, as
 *             HyperTerminal's connection files have them (a name and a
 *             number: the entries of the phone book, phonebook.cpp),
 *             the number to dial chosen or typed; and Wait for a Call
 *             (ATS0=1).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "resource.h"

static char *dial_out;                  /* the number chosen, for the caller */
static int dial_max;

/* Fills the Session box with the names of the phone book, sel typed. */
static void fill(HWND d, const char *sel)
{
	HWND c = GetDlgItem(d, IDC_C_NAME);
	SendMessage(c, CB_RESETCONTENT, 0, 0);
	for (int i = 0; i < phonebook_count(); i++)
		SendMessage(c, CB_ADDSTRING, 0, (LPARAM)phonebook_entry(i)->name);
	SetWindowText(c, sel);
}

/* Puts the number of the session chosen in the list in the Phone
   number box. */
static void picked(HWND d)
{
	int i = (int)SendDlgItemMessage(d, IDC_C_NAME, CB_GETCURSEL, 0, 0);
	char name[64];
	if (i < 0)
		return;
	SendDlgItemMessage(d, IDC_C_NAME, CB_GETLBTEXT, (WPARAM)i, (LPARAM)name);
	int k = phonebook_find(name);
	if (k >= 0)
		SetDlgItemText(d, IDC_C_NUMBER, phonebook_entry(k)->number);
}

/* The Call dialog: a session chosen or typed, saved or deleted; Call
   gives its number to the caller. */
static INT_PTR CALLBACK call_proc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
	(void)lp;
	char name[64], number[128];
	switch (m) {
	case WM_INITDIALOG:
		fill(d, phonebook_count() ? phonebook_entry(0)->name : "");
		if (phonebook_count())
			SetDlgItemText(d, IDC_C_NUMBER, phonebook_entry(0)->number);
		return TRUE;
	case WM_COMMAND:
		GetDlgItemText(d, IDC_C_NAME, name, sizeof(name));
		GetDlgItemText(d, IDC_C_NUMBER, number, sizeof(number));
		switch (LOWORD(wp)) {
		case IDC_C_NAME:
			if (HIWORD(wp) == CBN_SELCHANGE)
				picked(d);
			return TRUE;
		case IDC_C_SAVE:
			if (!name[0] || !number[0]) {
				MessageBox(d, "Type a name and a number to save the session.",
					   "Call", MB_OK | MB_ICONINFORMATION);
				return TRUE;
			}
			phonebook_put(name, name, number);
			fill(d, name);
			return TRUE;
		case IDC_C_DELETE:
			if (phonebook_find(name) < 0)
				return TRUE;
			phonebook_remove(name);
			fill(d, "");
			SetDlgItemText(d, IDC_C_NUMBER, "");
			return TRUE;
		case IDOK:
			if (!number[0]) {
				MessageBox(d, "Type a number or a SIP address (sip:user@host) to call.",
					   "Call", MB_OK | MB_ICONINFORMATION);
				return TRUE;
			}
			_snprintf(dial_out, dial_max, "%s", number);
			dial_out[dial_max - 1] = '\0';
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

/* Shows the Call dialog. Returns true and the number in number when the
   user pushes Call. */
bool call_dialog(HWND parent, char *number, int n)
{
	phonebook_reload();
	dial_out = number;
	dial_max = n;
	return DialogBoxParam(app.inst, MAKEINTRESOURCE(IDD_CALL), parent,
			      call_proc, 0) == IDOK;
}

static bool waiting;

/* Gives true while the app waits for a call (ATS0=1). */
bool call_waiting()
{
	return waiting;
}

/* The result of ATS0: a refusal stops the wait. */
static void wait_done(const dmc_event *ev, void *data)
{
	(void)data;
	if (!ev->ok) {
		waiting = false;
		app_message(ev->result);
	}
}

/* Starts (on) or stops the wait for a call: ATS0=1 or ATS0=0. */
void call_wait(bool on)
{
	waiting = on;
	if (!link_open()) {
		/* (sent when the modem opens: call_opened) */
		return;
	}
	link_command(on ? "ATS0=1" : "ATS0=0", 0, wait_done, NULL);
	app_message(on ? "Waiting for a call: the modem answers at the first ring" :
		    "Not waiting for a call");
}

/* Sends ATS0=1 again when the modem opens during a wait. */
void call_opened()
{
	if (waiting)
		link_command("ATS0=1", 0, wait_done, NULL);
}
