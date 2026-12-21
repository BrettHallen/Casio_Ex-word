/*
 * dp2probe: USB connect probe for DATAPLUS 2 EX-word units (XD-LP4700, 07cf:6101 "CESG502").
 *
 * libexword sends its connect packet once and gives up. The DP2 only enters
 * communication standby after 訳/決定 is pressed on the device, so this tool
 * opens and configures the device, listens on the bulk-IN and interrupt-IN
 * endpoints for 60 s (DP2 has an extra interrupt endpoint 0x83 that libexword
 * ignores), sends a connect every 10 s, and prints anything the device sends.
 *
 * It sends Casio's "host ready" vendor request (0x41/0x01), then one
 * EX-word-framed CONNECT and one DISCONNECT, printing everything received.
 * Connect through a USB hub/dock: direct to an Apple Silicon Mac the vendor
 * request fails and the pipes stall.
 *
 * Read-only from the device's point of view: it only sends OBEX CONNECT/DISCONNECT.
 *
 * Build (macOS, Homebrew libusb):
 *   cc -O2 -o dp2probe dp2probe.c $(pkg-config --cflags --libs libusb-1.0)
 * Run: ./dp2probe [text|library]   (default text)
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <libusb.h>

#define VID 0x07cf
#define PID 0x6101

static void dump(const char *tag, const unsigned char *b, int n)
{
	printf("%s (%d):", tag, n);
	for (int i = 0; i < n; i++)
		printf(" %02X", b[i]);
	printf("\n");
	fflush(stdout);
}

int main(int argc, char **argv)
{
	unsigned char locale = 0x20; /* Japanese */
	unsigned char ver = locale;  /* text mode */
	if (argc > 1 && strcmp(argv[1], "library") == 0)
		ver = locale - 0x0f;

	libusb_context *ctx = NULL;
	if (libusb_init(&ctx) < 0) {
		fprintf(stderr, "libusb_init failed\n");
		return 1;
	}

	libusb_device_handle *h = NULL;
	for (int t = 0; t < 30 && !h; t++) {
		h = libusb_open_device_with_vid_pid(ctx, VID, PID);
		if (!h) {
			printf("waiting for 07cf:6101 to appear... (%d)\n", t + 1);
			fflush(stdout);
			sleep(1);
		}
	}
	if (!h) {
		fprintf(stderr, "device not found (is the cable in and the 通信する screen up?)\n");
		return 1;
	}

	libusb_device *dev = libusb_get_device(h);
	struct libusb_device_descriptor dd;
	libusb_get_device_descriptor(dev, &dd);
	printf("found %04x:%04x bcdDevice %04x, %d config(s)\n", dd.idVendor, dd.idProduct,
	       dd.bcdDevice, dd.bNumConfigurations);

	int cfg = -1;
	libusb_get_configuration(h, &cfg);
	printf("current configuration: %d\n", cfg);
	if (cfg != 1) {
		int r = libusb_set_configuration(h, 1);
		printf("set_configuration(1): %s\n", libusb_error_name(r));
	}

	struct libusb_config_descriptor *cd = NULL;
	unsigned char ep_in = 0, ep_out = 0, ep_int = 0;
	int ifnum = 0;
	if (libusb_get_active_config_descriptor(dev, &cd) == 0) {
		for (int i = 0; i < cd->bNumInterfaces; i++) {
			const struct libusb_interface_descriptor *id = &cd->interface[i].altsetting[0];
			printf("interface %d class %02x/%02x/%02x, %d endpoint(s)\n", id->bInterfaceNumber,
			       id->bInterfaceClass, id->bInterfaceSubClass, id->bInterfaceProtocol,
			       id->bNumEndpoints);
			for (int k = 0; k < id->bNumEndpoints; k++) {
				const struct libusb_endpoint_descriptor *e = &id->endpoint[k];
				printf("  ep %02x attr %02x maxpkt %d\n", e->bEndpointAddress, e->bmAttributes,
				       e->wMaxPacketSize);
				if ((e->bmAttributes & 3) == LIBUSB_TRANSFER_TYPE_INTERRUPT && (e->bEndpointAddress & 0x80))
					ep_int = e->bEndpointAddress;
				if ((e->bmAttributes & 3) == LIBUSB_TRANSFER_TYPE_BULK) {
					if ((e->bEndpointAddress & 0x80) && !ep_in) {
						ep_in = e->bEndpointAddress;
						ifnum = id->bInterfaceNumber;
					} else if (!(e->bEndpointAddress & 0x80) && !ep_out) {
						ep_out = e->bEndpointAddress;
					}
				}
			}
		}
		libusb_free_config_descriptor(cd);
	}
	if (!ep_in || !ep_out) {
		fprintf(stderr, "no bulk endpoints found\n");
		return 1;
	}

	int r = libusb_claim_interface(h, ifnum);
	printf("claim interface %d: %s\n", ifnum, libusb_error_name(r));
	libusb_clear_halt(h, ep_in);
	libusb_clear_halt(h, ep_out);

	/*
	 * Casio's Windows driver (CESG502.sys, "PVUSB") sends one vendor control
	 * request right after it configures the device, before any app opens it:
	 * URB_FUNCTION_VENDOR_INTERFACE, OUT, bRequest 0x01, wValue 0, wIndex 0,
	 * wLength 0  ->  bmRequestType 0x41. libexword never sends it.
	 */
	r = libusb_control_transfer(h, 0x41, 0x01, 0, 0, NULL, 0, 1000);
	printf("vendor request 41/01 (host ready): %s\n", r < 0 ? libusb_error_name(r) : "OK");
	fflush(stdout);

	/*
	 * On the XD-LP4700 this request returns an I/O error and every endpoint
	 * stalls afterwards, which looks like the device dropping off the bus and
	 * coming back (re-enumerating). So close the handle, wait for 07cf:6101 to
	 * reappear, and open it again without repeating the request.
	 */
	if (r < 0) {
		int old_addr = libusb_get_device_address(dev), old_bus = libusb_get_bus_number(dev);
		printf("device was bus %d addr %d\n", old_bus, old_addr);
		libusb_release_interface(h, ifnum);
		libusb_close(h);
		h = NULL;
		libusb_exit(ctx);
		ctx = NULL;
		printf("waiting for the device to re-enumerate (up to 20 s)...\n");
		fflush(stdout);
		for (int t = 0; t < 20 && !h; t++) {
			sleep(1);
			libusb_init(&ctx);
			libusb_device **list;
			ssize_t cnt = libusb_get_device_list(ctx, &list);
			int seen = 0;
			for (ssize_t i = 0; i < cnt; i++) {
				struct libusb_device_descriptor d2;
				libusb_get_device_descriptor(list[i], &d2);
				if (d2.idVendor != VID || d2.idProduct != PID)
					continue;
				seen = 1;
				int addr = libusb_get_device_address(list[i]);
				printf("  [%2ds] 07cf:6101 present at bus %d addr %d%s\n", t + 1,
				       libusb_get_bus_number(list[i]), addr, addr == old_addr ? " (same)" : " (NEW)");
				if (addr != old_addr || t >= 9)
					libusb_open(list[i], &h);
			}
			if (!seen)
				printf("  [%2ds] device not on the bus\n", t + 1);
			fflush(stdout);
			libusb_free_device_list(list, 1);
			if (!h) {
				libusb_exit(ctx);
				ctx = NULL;
			}
		}
		if (!h) {
			printf("device did not come back. What does the dictionary screen show now?\n");
			return 1;
		}
		dev = libusb_get_device(h);
		libusb_get_device_descriptor(dev, &dd);
		printf("re-opened %04x:%04x bcdDevice %04x\n", dd.idVendor, dd.idProduct, dd.bcdDevice);
		r = libusb_claim_interface(h, ifnum);
		printf("claim interface %d: %s\n", ifnum, libusb_error_name(r));
		libusb_clear_halt(h, ep_in);
		libusb_clear_halt(h, ep_out);
		libusb_clear_halt(h, ep_int);
	}

	printf("\n>>> CONNECT at 3 s, DISCONNECT at 8 s, done at 12 s. Watch the dictionary screen.\n\n");
	fflush(stdout);

	unsigned char seq = 0;
	unsigned char rx[512];
	int n, bad = 0;
	for (int t = 0; t < 12; t++) {
		/* t=3: seq'd CONNECT, t=8: seq'd DISCONNECT (EX-word framing only). */
		if (t == 3 || t == 8) {
			unsigned char con[11] = {seq, 0x80, 0x00, 0x0A, ver, 0x40, 0x10, 0x00, 0x40, 0x00, locale};
			unsigned char dis[4] = {seq, 0x81, 0x00, 0x03};
			int isc = (t == 3);
			n = 0;
			r = libusb_bulk_transfer(h, ep_out, isc ? con : dis, isc ? (int)sizeof con : (int)sizeof dis, &n, 1000);
			printf("[%2ds] %s write: %s (%d bytes)  expect RX %02X then A0...\n", t,
			       isc ? "CONNECT" : "DISCONNECT", libusb_error_name(r), n, seq);
			seq++;
		}
		if (ep_int) {
			n = 0;
			r = libusb_interrupt_transfer(h, ep_int, rx, sizeof rx, &n, 500);
			if (n > 0)
				dump("      INT RX", rx, n);
			else if (r != LIBUSB_ERROR_TIMEOUT)
				printf("      int read: %s\n", libusb_error_name(r));
		}
		n = 0;
		r = libusb_bulk_transfer(h, ep_in, rx, sizeof rx, &n, 400);
		if (n > 0)
			dump("      BULK RX", rx, n);
		else if (r != LIBUSB_ERROR_TIMEOUT)
			printf("      bulk read: %s\n", libusb_error_name(r));
		if (r == LIBUSB_ERROR_PIPE || r == LIBUSB_ERROR_IO) {
			if (++bad >= 5) {
				printf("endpoints keep failing (%s); stopping.\n", libusb_error_name(r));
				break;
			}
		} else {
			bad = 0;
		}
		if (r == LIBUSB_ERROR_NO_DEVICE) {
			printf("device went away\n");
			break;
		}
		if (t % 5 == 0) {
			printf("[%2ds] listening...\n", t);
		}
		fflush(stdout);
	}

	libusb_release_interface(h, ifnum);
	libusb_close(h);
	libusb_exit(ctx);
	return 0;
}
