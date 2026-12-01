/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * safe_name_test.c - the names that received files get (xfer_safe_name):
 *                    no path, no leading or trailing dots and spaces, no
 *                    characters that Windows refuses, and no DOS device
 *                    names.
 */
#include <stdio.h>
#include <string.h>

#include "xfer.h"

static int failures;

/* the name that the sender's name gets, checked against want */
static void check(const char *name, const char *want)
{
	char out[XFER_NAME];
	xfer_safe_name(name, out, sizeof(out));
	if (strcmp(out, want)) {
		failures++;
		fprintf(stderr, "\"%s\": \"%s\", not \"%s\"\n", name, out, want);
	}
}

int main(void)
{
	/* no path */
	check("../../etc/passwd", "passwd");
	check("..\\..\\Windows\\win.ini", "win.ini");
	check("/abs/path/x", "x");
	check("C:\\x\\y.txt", "y.txt");
	check("a:b.txt", "a_b.txt");
	check("a*b?c\"d<e>f|g", "a_b_c_d_e_f_g");
	check("tab\there", "tab_here");
	/* leading and trailing dots and spaces */
	check("...", "received");
	check("  .hidden", "hidden");
	check("trail.", "trail");
	check("trail. . ", "trail");
	check("name.txt...", "name.txt");
	check("", "received");
	/* DOS device names, with any extension and in any case */
	check("CON", "_CON");
	check("con", "_con");
	check("PRN", "_PRN");
	check("AUX.dat", "_AUX.dat");
	check("nul.txt", "_nul.txt");
	check("COM1", "_COM1");
	check("com9.log", "_com9.log");
	check("LPT1.log", "_LPT1.log");
	check("lpt9", "_lpt9");
	check("CON.tar.gz", "_CON.tar.gz");
	check("CON .txt", "_CON .txt");
	check("CON.", "_CON");
	check("dir/NUL", "_NUL");
	check("CONIN$", "_CONIN$");
	/* names that only look like them */
	check("CONSOLE", "CONSOLE");
	check("COM10", "COM10");
	check("COM0.txt", "COM0.txt");
	check("LPT", "LPT");
	check("xCON", "xCON");
	check("ok name.zip", "ok name.zip");
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("all passed\n");
	return 0;
}
