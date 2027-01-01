/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * vt_edit.c - local editing (edit mode) and block transmission of a
 *             VT330 and VT340: the user changes the page here, and the
 *             Transmit key sends it.
 *
 * The rules are in chapters 8 and 9 of the VT330/VT340 Programmer
 * Reference Manual, volume 1 (EK-VT3XX-TP).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vtint.h"

/* ------------------------------------------------------------------ */
/* the settings */

/* the settings of edit mode as at power-up; the user's permission and
   the marks in the cells stay */
void edit_reset(dmc_vt *t)
{
	struct vt_edit *e = &t->edit;
	int available = e->available;
	memset(e, 0, sizeof(*e));
	e->available = available;
	e->key_immediate = 1;
	e->whole_region = 1;
	e->send_guarded = 1;
	e->send_all = 1;
	e->send_many = 1;
	e->send_immediate = 1;
	/* the terminal starts with protected characters that ED keeps. Hosts
	   that don't use its forms expect xterm's ED, which erases them */
	e->erase_all = !available;
	e->eol[0] = 13;
	e->neol = 1;
}

/* the setting a mode number changes, NULL for none
   private_: whether the sequence had a '?' */
static int *setting(dmc_vt *t, int m, int private_)
{
	struct vt_edit *e = &t->edit;
	if (!private_ && m == 6)
		return &e->erase_all;
	if (!e->available)
		return NULL;
	if (private_)
		switch (m) {
		case 10: return &e->on;
		case 11: return &e->by_line;
		case 13: return &e->compress;
		case 14: return &e->send_immediate;
		case 16: return &e->key_immediate;
		case 53: return &e->vt131;
		}
	else
		switch (m) {
		case 1: return &e->send_guarded;
		case 15: return &e->send_many;
		case 16: return &e->whole_region;
		case 17: return &e->send_all;
		}
	return NULL;
}

/* SM and RM: 1 if the mode is one of these
   m: the mode, private_: whether it came with a '?', on: set or reset */
int edit_mode(dmc_vt *t, int m, int private_, int on)
{
	int *s = setting(t, m, private_);
	if (!s)
		return 0;
	*s = on;
	t->changed = 1;
	return 1;
}

/* DECRPM's answer for a mode: 0 when it isn't one of these, 1 set, 2 reset */
int edit_mode_state(dmc_vt *t, int m, int private_)
{
	const int *s = setting(t, m, private_);
	return !s ? 0 : *s ? 1 : 2;
}

/* DECPRO: the attributes that protect characters in edit mode
   ps, n: its parameters */
static void protect_attributes(struct vt_edit *e, const int *ps, int n)
{
	static const struct { int p, attr; } table[] = {
		{ 1, A_BOLD }, { 4, A_ANY_UNDER }, { 5, A_BLINK },
		{ 7, A_INVERSE }, { 8, A_INVISIBLE }
	};
	int i;
	size_t k;
	for (i = 0; i < (n > 1 ? n : 1); i++) {
		int v = i < n ? ps[i] : 0;
		if (v == 0)
			e->protect_plain = 1;
		else if (v == 254)
			e->protect_plain = e->protect_attrs = 0;
		for (k = 0; k < sizeof(table) / sizeof(table[0]); k++) {
			if (v == table[k].p)
				e->protect_attrs |= table[k].attr;
			else if (v == table[k].p + 20)
				e->protect_attrs &= ~table[k].attr;
		}
	}
}

/* characters as DECTTC and DECTLTC give them: decimal codes
   ps, n: the parameters, out: 6 codes; how many there are */
static int end_codes(const int *ps, int n, uint8_t *out)
{
	int i, k = 0;
	for (i = 0; i < n && i < VT_EDIT_ENDS; i++)
		if (ps[i] <= 254)
			out[k++] = (uint8_t)ps[i];
	return k;
}

/* the control sequences of edit mode: 1 if it was one
   marker, inter, final: the sequence's characters (0: none)
   ps, n: its parameters */
int edit_csi(dmc_vt *t, int marker, int inter, int final, const int *ps, int n)
{
	static const uint8_t ends[] = { 0, 12, 3, 4, 13, 19 };
	struct vt_edit *e = &t->edit;
	if (!e->available)
		return 0;
	if (marker == '?' && !inter && final == '|') {
		e->neob = end_codes(ps, n, e->eob);
	} else if (marker == '?' && inter == '\'' && final == 's') {
		e->neol = end_codes(ps, n, e->eol);
	} else if (!marker && !inter && final == '|') {
		int v = n > 0 ? ps[0] : 0;
		e->neob = v >= 1 && v <= 5;
		if (e->neob)
			e->eob[0] = ends[v];
	} else if (!marker && !inter && final == '}') {
		if (e->on)
			protect_attributes(e, ps, n);
	} else {
		return 0;
	}
	return 1;
}

/* ------------------------------------------------------------------ */
/* areas and protection */

/* the cursor's place on the page, counted from its start */
static int place(const dmc_vt *t)
{
	return t->cy * t->cols + t->cx;
}

/* the attributes of the cell at a place */
static int attrs_at(const dmc_vt *t, int at)
{
	return st_attrs(t->screen[at / t->cols]->st[at % t->cols]);
}

/* SSA, SPA: an area starts at the cursor
   attr: A_SELECTED or A_PROTECTED */
void edit_start_area(dmc_vt *t, int attr)
{
	int *start = attr == A_SELECTED ? &t->edit.selected : &t->edit.guarded;
	*start = place(t) + 1;
}

/* ESA, EPA: it ends at the cursor, which is part of it */
void edit_end_area(dmc_vt *t, int attr)
{
	int *start = attr == A_SELECTED ? &t->edit.selected : &t->edit.guarded;
	int at, end = place(t);
	for (at = *start - 1; *start && at <= end; at++) {
		vt_style *s = &t->screen[at / t->cols]->st[at % t->cols];
		*s = st_with_attrs(*s, st_attrs(*s) | attr);
	}
	*start = 0;
}

/* whether the attribute protects a character in edit mode (DECPRO) */
static int plain_protection(const dmc_vt *t, int attrs)
{
	const struct vt_edit *e = &t->edit;
	const int looks = A_BOLD | A_ANY_UNDER | A_BLINK | A_INVERSE | A_INVISIBLE;
	return e->on && ((attrs & e->protect_attrs) ||
			 (e->protect_plain && !(attrs & looks)));
}

/* whether the erase functions and the user's keys leave a cell as it is */
int edit_keeps(const dmc_vt *t, int attrs)
{
	return ((attrs & A_PROTECTED) && !t->edit.erase_all) ||
		plain_protection(t, attrs);
}

/* the end of the cells from the cursor that may move on its line: the
   margin or the next protected cell (the cursor's column: none may) */
int edit_line_end(const dmc_vt *t)
{
	const struct vt_line *l = t->screen[t->cy];
	int x = t->cx;
	if (!t->edit.on)
		return t->right + 1;
	while (x <= t->right && !edit_keeps(t, st_attrs(l->st[x])))
		x++;
	return x;
}

/* the last line from the cursor's that may move in the region: above the
   next line with a protected cell (above the cursor's line: none may) */
int edit_last_line(const dmc_vt *t)
{
	int x, y;
	if (!t->edit.on)
		return t->bottom;
	for (y = t->cy; y <= t->bottom; y++)
		for (x = 0; x < t->cols; x++)
			if (edit_keeps(t, st_attrs(t->screen[y]->st[x])))
				return y - 1;
	return t->bottom;
}

/* the marks of selected areas belong to places, not to characters: kept
   while lines or cells move in edit mode
   from, to: the lines; NULL when there is nothing to keep */
uint8_t *edit_keep_marks(const dmc_vt *t, int from, int to)
{
	int base = from * t->cols, n = (to + 1) * t->cols - base, i;
	uint8_t *keep = t->edit.on && n > 0 ? (uint8_t *)malloc((size_t)n) : NULL;
	for (i = 0; keep && i < n; i++)
		keep[i] = (attrs_at(t, base + i) & A_SELECTED) != 0;
	return keep;
}

/* the marks put back (and keep freed) */
void edit_put_marks(dmc_vt *t, int from, int to, uint8_t *keep)
{
	int base = from * t->cols, n = (to + 1) * t->cols - base, i;
	for (i = 0; keep && i < n; i++) {
		vt_style *s = &t->screen[from + i / t->cols]->st[i % t->cols];
		int a = st_attrs(*s) & ~A_SELECTED;
		*s = st_with_attrs(*s, keep[i] ? a | A_SELECTED : a);
	}
	free(keep);
}

/* ------------------------------------------------------------------ */
/* block transmission */

/* the cells to send: places from..to (to not included), and the selected
   area to send alone (area_to 0: any) */
struct block {
	int from, to;
	int area_from, area_to;
	int level, preferred;
	int set;                /* the set in G2 (or G0) now, -1 the first */
};

/* whether a cell of the block is sent (GATM, SATM, MATM) */
static int eligible(const dmc_vt *t, const struct block *b, int at)
{
	const struct vt_edit *e = &t->edit;
	int a = attrs_at(t, at);
	if (at < b->from || at >= b->to)
		return 0;
	if (!e->send_guarded && ((a & A_PROTECTED) || plain_protection(t, a)))
		return 0;
	if (e->send_all)
		return 1;
	return (a & A_SELECTED) &&
		(!b->area_to || (at >= b->area_from && at < b->area_to));
}

/* designate a set for the characters that come next
   g: the set, -1 for the one a block starts with */
static void use_set(dmc_vt *t, struct block *b, int g)
{
	int seven = b->level < 2, real = g;
	char s[8];
	if (g == b->set)
		return;
	b->set = g;
	if (real < 0)
		real = seven ? G_ASCII : b->preferred;
	snprintf(s, sizeof(s), "\x1b%c%s",
		 seven ? '(' : gset_is96(real) ? '.' : '*', gset_designator(real));
	vt_reply(t, s);
}

/* a character of the block in the sets of the terminal: as UTF-8 when the
   host uses it, else from G2 (G0 at the VT100 level), or SUB */
static void send_char(dmc_vt *t, struct block *b, int32_t cp)
{
	int sets[3], i, c;
	if (cp <= 0)
		cp = ' ';
	if (cp < 0x7f) {
		if (b->level < 2)
			use_set(t, b, -1);
		buf_addc(&t->reply, (char)cp);
		return;
	}
	if (t->charset == CS_UTF8 && cp < 0xf0000) {
		utf8_put(&t->reply, (uint32_t)cp);
		return;
	}
	sets[0] = b->level < 2 ? G_DEC_GRAPHICS : b->preferred;
	sets[1] = G_DEC_TECHNICAL;
	sets[2] = G_DEC_GRAPHICS;
	for (i = 0; i < 3; i++)
		for (c = 0x21; c < 0x7f; c++)
			if (gset_map(sets[i], (uint32_t)c) == (uint32_t)cp) {
				use_set(t, b, sets[i] == b->preferred && b->level >= 2 ?
					-1 : sets[i]);
				buf_addc(&t->reply, (char)(b->level < 2 ? c : c | 0x80));
				return;
			}
	buf_addc(&t->reply, 0x1a);
}

/* whether two cells side by side belong to one field */
static int same_field(const dmc_vt *t, int at, int next)
{
	const int mark = A_PROTECTED;
	int a = attrs_at(t, at), b = attrs_at(t, next);
	return (a & mark) == (b & mark) &&
		plain_protection(t, a) == plain_protection(t, b);
}

/* the eligible fields of a line, then the end-of-line characters; nothing
   for a line without one. A record separator stands for a protected field
   that is not sent between two, and ends a field when spaces are not sent */
static void send_line(dmc_vt *t, struct block *b, int y)
{
	const struct vt_edit *e = &t->edit;
	const struct vt_line *l = t->screen[y];
	int base = y * t->cols, x = 0, fields = 0, last = -1, i;
	while (x < t->cols) {
		int from, end, stop;
		if (!eligible(t, b, base + x)) {
			x++;
			continue;
		}
		from = x;
		while (x + 1 < t->cols && eligible(t, b, base + x + 1) &&
		       same_field(t, base + x, base + x + 1))
			x++;
		end = ++x;
		if (fields++ && (e->compress || from != last))
			buf_addc(&t->reply, 0x1e);
		stop = end;
		while (e->compress && stop > from &&
		       (l->ch[stop - 1] == 0 || l->ch[stop - 1] == ' '))
			stop--;
		for (i = from; i < stop; i++)
			if (l->ch[i] != WIDE_TAIL)
				send_char(t, b, l->ch[i]);
		last = end;
	}
	for (i = 0; fields && i < e->neol; i++)
		buf_addc(&t->reply, (char)e->eol[i]);
}

/* the start of the selected area with a place, or before it; -1 for none */
static int area_start(const dmc_vt *t, int at)
{
	while (at >= 0 && !(attrs_at(t, at) & A_SELECTED))
		at--;
	while (at > 0 && (attrs_at(t, at - 1) & A_SELECTED))
		at--;
	return at;
}

/* the selected area with the cursor, or the next one (the cursor goes
   there), when only one is sent */
static void one_area(dmc_vt *t, struct block *b)
{
	int size = t->rows * t->cols, at = place(t), i;
	for (i = 0; i < size && !(attrs_at(t, at) & A_SELECTED); i++)
		at = (at + 1) % size;
	if (i == size) {
		b->area_to = b->area_from = -1;
		return;
	}
	if (i) {
		t->cy = at / t->cols;
		t->cx = at % t->cols;
		t->pending_wrap = 0;
	}
	b->area_from = area_start(t, at);
	while (at < size && (attrs_at(t, at) & A_SELECTED))
		at++;
	b->area_to = at;
}

/* the first cell of a line that the user may change: -1 for none */
static int first_open(const dmc_vt *t, int y)
{
	int x;
	for (x = 0; x < t->cols; x++)
		if (!edit_keeps(t, st_attrs(t->screen[y]->st[x])))
			return x;
	return -1;
}

/* DECXMIT: send the block that the modes select */
void edit_transmit(dmc_vt *t)
{
	struct vt_edit *e = &t->edit;
	struct block b;
	int y, i, at;
	if (!e->on)
		return;
	memset(&b, 0, sizeof(b));
	b.set = -1;
	dec_sets_in_use(t, &b.level, &b.preferred);
	if (!e->send_all && !e->send_many)
		one_area(t, &b);
	at = place(t) + (t->pending_wrap ? 1 : 0);
	b.from = t->top * t->cols;
	b.to = (t->bottom + 1) * t->cols;
	if (e->by_line) {
		b.from = t->cy * t->cols;
		b.to = b.from + t->cols;
	} else if (!e->whole_region) {
		b.to = at;
		if (e->vt131) {
			if (e->sent_to && e->sent_to <= at)
				b.from = e->sent_to;
			e->sent_to = at;
		} else if ((i = area_start(t, at - 1)) >= 0) {
			b.from = i;
		}
	}
	for (y = b.from / t->cols; y < t->rows && y * t->cols < b.to; y++)
		send_line(t, &b, y);
	use_set(t, &b, -1);
	for (i = 0; i < e->neob; i++)
		buf_addc(&t->reply, (char)e->eob[i]);
	if (e->by_line && t->newline_mode) {
		if (t->cy != t->bottom && t->cy < t->rows - 1)
			t->cy++;
		i = first_open(t, t->cy);
		t->cx = i < 0 ? 0 : i;
		t->pending_wrap = 0;
	}
	t->changed = 1;
}

/* ------------------------------------------------------------------ */
/* the user's keys */

int dmc_vt_set_local_editing(dmc_vt *t, int on)
{
	int now = on && (t->profile->features & F_EDIT);
	if (now != t->edit.available) {
		t->edit.available = now;
		edit_reset(t);
	}
	return t->edit.available;
}

int dmc_vt_editing(const dmc_vt *t)
{
	return t->edit.on;
}

/* whether the cell at a place of the region may be changed */
static int open_at(const dmc_vt *t, int at)
{
	return !edit_keeps(t, attrs_at(t, at));
}

/* go to the next (dir 1) or last (-1) field that may be changed, round the
   region: 0 if the region has no protected cell or no other one */
static int go_to_field(dmc_vt *t, int dir)
{
	int from = t->top * t->cols, size = (t->bottom - t->top + 1) * t->cols;
	int at = place(t) - from, i;
	if (at < 0 || at >= size)
		at = dir > 0 ? size - 1 : 0;
	for (i = 1; i <= size; i++) {
		int here = ((at + dir * i) % size + size) % size;
		if (open_at(t, from + here) &&
		    !open_at(t, from + (here + size - 1) % size)) {
			t->cy = (from + here) / t->cols;
			t->cx = (from + here) % t->cols;
			t->pending_wrap = 0;
			return 1;
		}
	}
	return 0;
}

/* whether the cursor is where the user can type: in a protected cell it
   goes to the next field first */
static int can_type(dmc_vt *t)
{
	return open_at(t, place(t)) || go_to_field(t, 1);
}

int dmc_vt_edit_char(dmc_vt *t, uint32_t cp)
{
	int w = wcwidth_of(cp), last;
	struct vt_line *l;
	if (!t->edit.on)
		return 0;
	if (cp < 0x20 || cp == 0x7f || w < 1)
		return 1;
	if (t->pending_wrap && t->cy < t->bottom) {
		t->cy++;
		t->cx = 0;
		t->pending_wrap = 0;
	}
	if (t->pending_wrap || !can_type(t) || edit_line_end(t) - t->cx < w) {
		vt_bell(t);
		return 1;
	}
	l = t->screen[t->cy];
	if (t->insert_mode)
		vt_insert_chars(t, w);
	line_set(l, t->cx, (int32_t)cp, l->st[t->cx]);
	if (w == 2)
		line_set(l, t->cx + 1, WIDE_TAIL, l->st[t->cx]);
	last = t->cx + w >= t->cols;
	t->cx += last ? w - 1 : w;
	t->pending_wrap = last;
	/* the end of a field: on to the next one */
	if (!last && !open_at(t, place(t)))
		go_to_field(t, 1);
	t->changed = 1;
	return 1;
}

/* the keys Clear Field and Clear Page: erase what the user may change
   page: the region, or only the field with the cursor */
static void clear_open(dmc_vt *t, int page)
{
	int from = t->top * t->cols, to = (t->bottom + 1) * t->cols, at;
	if (!page) {
		from = to = place(t);
		while (from % t->cols && open_at(t, from - 1) &&
		       same_field(t, from - 1, from))
			from--;
		to = t->cy * t->cols + edit_line_end(t);
		if (to > place(t)) {
			t->cx = from % t->cols;
			t->pending_wrap = 0;
		}
	}
	for (at = from; at < to; at++)
		if (open_at(t, at))
			line_clear(t->screen[at / t->cols], at % t->cols,
				   at % t->cols + 1,
				   t->screen[at / t->cols]->st[at % t->cols]);
}

/* the Transmit key: send, or ask the host first (STS) */
static void transmit_key(dmc_vt *t)
{
	if (t->edit.send_immediate)
		edit_transmit(t);
	else
		vt_reply(t, "\x1bS");
}

int dmc_vt_edit_key(dmc_vt *t, int key)
{
	struct vt_edit *e = &t->edit;
	if (key == DMC_EDIT_SWITCH && e->available) {
		if (e->key_immediate)
			e->on = !e->on;
		else
			vt_reply(t, e->on ? "\x1b[?10l" : "\x1b[?10h");
		t->changed = 1;
		return 1;
	}
	if (!e->on)
		return 0;
	switch (key) {
	case DMC_EDIT_TRANSMIT: transmit_key(t); break;
	case DMC_EDIT_RETURN:
		if (e->by_line) {
			t->cx = 0;
			transmit_key(t);
		} else {
			vt_carriage_return(t);
			if (t->newline_mode && t->cy < t->bottom)
				t->cy++;
		}
		t->pending_wrap = 0;
		break;
	case DMC_EDIT_TAB: if (!go_to_field(t, 1)) vt_tab(t, 1); break;
	case DMC_EDIT_BACKTAB: if (!go_to_field(t, -1)) vt_back_tab(t, 1); break;
	case DMC_EDIT_UP: vt_move_cursor(t, t->cx, t->cy - 1, 1); break;
	case DMC_EDIT_DOWN: vt_move_cursor(t, t->cx, t->cy + 1, 1); break;
	case DMC_EDIT_RIGHT: vt_move_cursor(t, t->cx + 1, t->cy, 0); break;
	case DMC_EDIT_LEFT: case DMC_EDIT_BACKSPACE:
		vt_move_cursor(t, t->cx - 1, t->cy, 0);
		break;
	case DMC_EDIT_HOME:
		vt_cursor_position(t, 0, t->origin_mode ? 0 : t->top);
		break;
	case DMC_EDIT_INSERT_MODE: t->insert_mode = !t->insert_mode; break;
	case DMC_EDIT_INSERT_LINE: vt_insert_lines(t, 1); break;
	case DMC_EDIT_DELETE_LINE: vt_delete_lines(t, 1); break;
	case DMC_EDIT_DELETE_CHAR: vt_delete_chars(t, 1); break;
	case DMC_EDIT_CLEAR_FIELD: clear_open(t, 0); break;
	case DMC_EDIT_CLEAR_PAGE: clear_open(t, 1); break;
	}
	t->changed = 1;
	return 1;
}
