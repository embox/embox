#include "fdt.h"

static uint32_t be32(const unsigned char *p) {
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8
	       | p[3];
}

static uint64_t be64(const unsigned char *p) {
	return (uint64_t)be32(p) << 32 | be32(p + 4);
}

static int equal(const unsigned char *p, unsigned n, const char *s) {
	unsigned i = 0;

	while (i < n && s[i] && p[i] == (unsigned char)s[i]) {
		++i;
	}
	return i < n && !p[i] && !s[i];
}

static int overlaps(uint64_t a, uint64_t n, uint64_t b, uint64_t m) {
	return a < b + m && b < a + n;
}

int eltay_fdt_check(const void *blob, uint32_t capacity, uint64_t base,
    uint64_t size, uint64_t fdt_pa) {
	const unsigned char *p = blob;
	struct node {
		const unsigned char *reg;
		uint32_t len, memory, reserved, ac, sc, ranges, dynamic, disabled;
	} nodes[32];
	uint32_t total, off, end, strings, string_size, rsv, depth = 0;
	unsigned ram_ok = 0, fdt_ok = 0, root_ok = 0;

	if (!p || capacity < 40 || be32(p) != 0xd00dfeed || !size
	    || base > UINT64_MAX - size) {
		return -1;
	}
	total = be32(p + 4);
	if (total < 40 || total > capacity || total > 0x200000
	    || fdt_pa > UINT64_MAX - total || overlaps(base, size, fdt_pa, total)
	    || be32(p + 20) != 17 || be32(p + 24) > 17) {
		return -1;
	}
	off = be32(p + 8);
	strings = be32(p + 12);
	rsv = be32(p + 16);
	string_size = be32(p + 32);
	if (off < 40 || (off & 3) || off > total || be32(p + 36) > total - off
	    || strings > total || string_size > total - strings || rsv < 40
	    || (rsv & 7)) {
		return -1;
	}
	end = off + be32(p + 36);
	for (;;) {
		uint64_t a, n;
		if (rsv > total || total - rsv < 16) {
			return -1;
		}
		a = be64(p + rsv);
		n = be64(p + rsv + 8);
		rsv += 16;
		if (!a && !n) {
			break;
		}
		if (!n || a > UINT64_MAX - n
		    || (overlaps(base, size, a, n) || overlaps(fdt_pa, total, a, n))) {
			return -1;
		}
	}
	while (off <= end && end - off >= 4) {
		uint32_t token = be32(p + off);
		off += 4;
		if (token == 1) {
			unsigned start = off;
			if (depth == 32) {
				return -1;
			}
			while (off < end && p[off]) {
				++off;
			}
			if (off == end) {
				return -1;
			}
			nodes[depth].reg = 0;
			nodes[depth].len = 0;
			nodes[depth].memory = 0;
			nodes[depth].disabled = 0;
			nodes[depth].ac = 0;
			nodes[depth].sc = 0;
			nodes[depth].ranges = 0;
			nodes[depth].dynamic = 0;
			nodes[depth].reserved =
			    depth && nodes[depth - 1].reserved
			        ? 2
			        : (depth == 1 && equal(p + start, off - start + 1, "reserved-memory")
			                  ? 1
			                  : 0);
			++depth;
			off = (off + 4) & ~3u;
		}
		else if (token == 3) {
			uint32_t len, name, available;
			struct node *n;
			if (!depth || end - off < 8) {
				return -1;
			}
			len = be32(p + off);
			name = be32(p + off + 4);
			off += 8;
			if (len > end - off || name >= string_size) {
				return -1;
			}
			available = string_size - name;
			name += strings;
			n = &nodes[depth - 1];
			if (equal(p + name, available, "device_type")) {
				n->memory = equal(p + off, len, "memory");
			}
			if (equal(p + name, available, "reg")) {
				n->reg = p + off;
				n->len = len;
			}
			if (equal(p + name, available, "size")) {
				n->dynamic = 1;
			}
			if (equal(p + name, available, "ranges")) {
				n->ranges = len ? 2 : 1;
			}
			if (equal(p + name, available, "status")) {
				n->disabled = !equal(p + off, len, "okay")
				              && !equal(p + off, len, "ok");
			}
			if (equal(p + name, available, "#address-cells")) {
				if (len != 4) {
					return -1;
				}
				n->ac = be32(p + off);
			}
			if (equal(p + name, available, "#size-cells")) {
				if (len != 4) {
					return -1;
				}
				n->sc = be32(p + off);
			}
			off = (off + len + 3) & ~3u;
		}
		else if (token == 2) {
			struct node *n;
			uint32_t i;
			if (!depth) {
				return -1;
			}
			n = &nodes[--depth];
			if (!depth) {
				root_ok = n->ac == 2 && n->sc == 2;
			}
			if (n->reserved == 1 && (n->ac != 2 || n->sc != 2 || n->ranges != 1)) {
				return -1;
			}
			if (n->reserved == 2 && n->dynamic && !n->reg) {
				return -1;
			}
			if ((n->memory && !n->disabled) || n->reserved == 2) {
				if (n->memory && depth != 1) {
					return -1;
				}
				if (!n->reg || !n->len || n->len % 16) {
					return -1;
				}
				for (i = 0; i < n->len; i += 16) {
					uint64_t a = be64(n->reg + i), bytes = be64(n->reg + i + 8);
					if (!bytes || a > UINT64_MAX - bytes) {
						return -1;
					}
					if (n->reserved == 2
					    && (overlaps(base, size, a, bytes)
					        || overlaps(fdt_pa, total, a, bytes))) {
						return -1;
					}
					if (n->memory && !n->disabled) {
						ram_ok |= base >= a && base + size <= a + bytes;
						fdt_ok |= fdt_pa >= a && fdt_pa + total <= a + bytes;
					}
				}
			}
		}
		else if (token == 9) {
			return !depth && root_ok && ram_ok && fdt_ok ? 0 : -1;
		}
		else if (token != 4) {
			return -1;
		}
	}
	return -1;
}
