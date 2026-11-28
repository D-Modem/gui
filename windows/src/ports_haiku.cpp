/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * ports_haiku.cpp - the USB serial devices of a Haiku computer, from
 *                   the USB Kit, for ports.cpp ("Look for a modem").
 *
 * This file uses Haiku's headers and none of the Windows headers (their
 * types clash). ports.cpp calls haiku_usb_serial() and matches the
 * devices to the usbN ports of the usb_serial driver.
 */
#if defined(__HAIKU__)

#include "ports_haiku.h"

#include <USBKit.h>

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <algorithm>
#include <string>
#include <vector>

/* The vendors of the USB serial adapters that usb_serial knows: FTDI,
   KLSI, Prolific, Silicon Labs and WinChipHead */
static const uint16 serial_vendors[] = { 0x0403, 0x05e9, 0x067b, 0x10c4, 0x1a86 };

/* Gives the paths of the USB devices under dir (/dev/bus/usb), in the
   order of their names, each hub with the devices on it after it. */
static void walk(const std::string &dir, std::vector<std::string> *out)
{
	DIR *d = opendir(dir.c_str());
	if (!d)
		return;
	std::vector<std::string> names;
	struct dirent *e;
	while ((e = readdir(d)) != NULL)
		if (e->d_name[0] != '.')
			names.push_back(e->d_name);
	closedir(d);
	std::sort(names.begin(), names.end());
	for (const std::string &n : names) {
		std::string p = dir + "/" + n;
		struct stat st;
		if (stat(p.c_str(), &st) != 0)
			continue;
		if (S_ISDIR(st.st_mode))
			walk(p, out);
		else if (n != "hub")
			out->push_back(p);
	}
}

/* Tells if a device has a CDC-ACM interface (class 2, subclass 2), and
   if that interface takes AT commands (protocol 1, V.250): a modem. */
static bool acm(const BUSBDevice &dev, bool *at)
{
	*at = false;
	bool found = dev.Class() == 2 && dev.Subclass() == 2;
	if (found && dev.Protocol() == 1)
		*at = true;
	const BUSBConfiguration *c = dev.ActiveConfiguration();
	if (!c && dev.CountConfigurations() > 0)
		c = dev.ConfigurationAt(0);
	for (uint32 i = 0; c && i < c->CountInterfaces(); i++) {
		const BUSBInterface *itf = c->InterfaceAt(i);
		if (!itf || itf->Class() != 2 || itf->Subclass() != 2)
			continue;
		found = true;
		if (itf->Protocol() == 1)
			*at = true;
	}
	return found;
}

/* Gives the USB devices (at most max, hubs not included) in the order
   of their places on the USB buses, with the vendors and products, if
   usb_serial makes a port for each, and if each is a modem. */
int haiku_usb_serial(HaikuUsbSerial *out, int max)
{
	std::vector<std::string> paths;
	walk("/dev/bus/usb", &paths);
	int n = 0;
	for (const std::string &p : paths) {
		if (n >= max)
			break;
		BUSBDevice dev(p.c_str());
		if (dev.InitCheck() != B_OK || dev.IsHub())
			continue;
		bool at = false;
		bool is_acm = acm(dev, &at);
		bool serial = is_acm;
		for (uint16 v : serial_vendors)
			if (dev.VendorID() == v)
				serial = true;
		HaikuUsbSerial *s = &out[n];
		memset(s, 0, sizeof(*s));
		s->vendor = dev.VendorID();
		s->product = dev.ProductID();
		s->has_port = serial;
		s->modem = at;
		const char *maker = dev.ManufacturerString();
		const char *product = dev.ProductString();
		snprintf(s->desc, sizeof(s->desc), "%s%s%s", maker ? maker : "",
			 maker && *maker && product && *product ? " " : "",
			 product ? product : "");
		n++;
	}
	return n;
}

#endif
