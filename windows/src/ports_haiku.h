/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 D-Modem Authors
 *
 * ports_haiku.h - the USB devices of a Haiku computer (ports_haiku.cpp),
 *                 for ports.cpp. It uses neither the Windows headers
 *                 nor Haiku's, so that both files can include it.
 */
#ifndef DMODEM_PORTS_HAIKU_H
#define DMODEM_PORTS_HAIKU_H

/* A USB device, as the USB Kit tells it */
typedef struct HaikuUsbSerial {
	unsigned short vendor, product;
	int has_port;   /* usb_serial makes a usbN port for it */
	int modem;      /* a CDC-ACM interface that takes AT commands */
	char desc[128]; /* its maker and product, from the device */
} HaikuUsbSerial;

/* Gives the USB devices (at most max, hubs not included), in the order
   of their places on the USB buses. */
int haiku_usb_serial(HaikuUsbSerial *out, int max);

#endif
