#include <stdint.h>

#include "boot.h"

#define RAM_START UINT64_C(0x890000000)
#define RAM_END   UINT64_C(0x970000000)

uintptr_t eltay_sc_uboot_fdt(uintptr_t address) {
	const uintptr_t *argv = (const void *)address;
	const unsigned char *text;
	uintptr_t value = 0, pointer;
	unsigned i, digit;

	if ((address & 7) || address < RAM_START || address > RAM_END - 16) {
		return 0;
	}
	pointer = argv[1];
	if (pointer < RAM_START || pointer > RAM_END - 19) {
		return 0;
	}
	text = (const void *)pointer;
	if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
		text += 2;
	}
	for (i = 0; i < 16 && text[i]; ++i) {
		if (text[i] >= '0' && text[i] <= '9') {
			digit = text[i] - '0';
		}
		else if (text[i] >= 'a' && text[i] <= 'f') {
			digit = text[i] - 'a' + 10;
		}
		else if (text[i] >= 'A' && text[i] <= 'F') {
			digit = text[i] - 'A' + 10;
		}
		else {
			return 0;
		}
		value = value * 16 + digit;
	}
	return i && !text[i] ? value : 0;
}
