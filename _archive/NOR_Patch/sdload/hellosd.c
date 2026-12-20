/* HELLOSD: first program loaded from the SD card by SDLOAD. No syscalls. */
#include "lcd.h"
__asm__(".section .sdhdr,\"a\"\n.ascii \"EXWSDBOOT1\\0\\0\\0\\0\\0\\0\"\n.text\n");
int entry(u32 *os_arg, u32 dispatcher) __attribute__((section(".text.entry")));
int entry(u32 *os_arg, u32 dispatcher)
{
	cur cc, *C = &cc;
	static const u16 bars[8] = { 0xf800, 0xfbe0, 0xffe0, 0x07e0, 0x07ff, 0x001f, 0xf81f, 0xffff };
	int i;
	for (i = 0; i < 8; i++) fill(0, i * 40, 528, 40, bars[i]);
	fill(40, 100, 448, 120, 0x0000);
	C->x = 7; C->y = 9;
	puts_(C, "HELLO FROM THE SD CARD!", 0x07e0); nl(C); C->x = 7;
	puts_(C, "Loaded by SDLOAD into 0x74000800", 0xffff); nl(C); C->x = 7;
	puts_(C, "os_arg ", 0xffff); hex(C, (u32)os_arg); puts_(C, "  sys ", 0xffff); hex(C, dispatcher); nl(C); nl(C); C->x = 7;
	puts_(C, "Press YAKU/KETTEI to return (or 60 s)", 0xffe0);
	wait_key(60);
	return -2;
}
