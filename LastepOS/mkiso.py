#!/usr/bin/env python3
"""Собирает загрузочный ISO (El Torito, эмуляция дискеты 1.44 МБ) из os.img.
Использование: python3 mkiso.py os.img LastepOS.iso"""
import struct, sys, time

SEC = 2048
src, dst = sys.argv[1], sys.argv[2]
img = open(src, "rb").read()
assert len(img) == 1474560, "ожидается образ дискеты 1.44 МБ"
img_secs = (len(img) + SEC - 1) // SEC            # 720

PVD, BR, TERM, CAT, ROOT, PT_L, PT_M, IMG = 16, 17, 18, 19, 20, 21, 22, 23
total = IMG + img_secs

def both32(v): return struct.pack("<I", v) + struct.pack(">I", v)
def both16(v): return struct.pack("<H", v) + struct.pack(">H", v)
def pad(b, n): return b + b" " * (n - len(b))

t = time.gmtime()
dir_date = bytes([t.tm_year - 1900, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, 0])
vol_date = time.strftime("%Y%m%d%H%M%S", t).encode() + b"00" + b"\x00"
zero_date = b"0" * 16 + b"\x00"

def dirrec(name, extent, length, flags):
    body = struct.pack("<B", 0) + both32(extent) + both32(length) + dir_date   # ext attr len, extent, size, date
    body += struct.pack("<BBB", flags, 0, 0) + both16(1) + struct.pack("<B", len(name)) + name
    if len(name) % 2 == 0: body += b"\x00"
    return bytes([len(body) + 1]) + body

root_rec = dirrec(b"\x00", ROOT, SEC, 2)

# --- Primary Volume Descriptor ---
p = bytearray(SEC)
p[0] = 1; p[1:6] = b"CD001"; p[6] = 1
p[8:40] = pad(b"", 32); p[40:72] = pad(b"LASTEPOS", 32)
p[80:88] = both32(total)
p[120:124] = both16(1); p[124:128] = both16(1); p[128:132] = both16(SEC)
p[132:140] = both32(10)
p[140:144] = struct.pack("<I", PT_L); p[148:152] = struct.pack(">I", PT_M)
p[156:190] = root_rec
for off, n in ((190, 128), (318, 128), (446, 128), (574, 128), (702, 37), (739, 37), (776, 37)):
    p[off:off + n] = b" " * n
p[813:830] = vol_date; p[830:847] = vol_date; p[847:864] = zero_date; p[864:881] = vol_date
p[881] = 1

# --- Boot Record (El Torito) ---
b = bytearray(SEC)
b[0] = 0; b[1:6] = b"CD001"; b[6] = 1
b[7:39] = b"EL TORITO SPECIFICATION".ljust(32, b"\x00")
b[71:75] = struct.pack("<I", CAT)

# --- Terminator ---
e = bytearray(SEC); e[0] = 255; e[1:6] = b"CD001"; e[6] = 1

# --- Boot catalog ---
c = bytearray(SEC)
c[0] = 1; c[1] = 0; c[4:28] = b"LASTEPOS".ljust(24, b"\x00"); c[30] = 0x55; c[31] = 0xAA
s = sum(struct.unpack("<16H", bytes(c[0:32]))) & 0xFFFF
c[28:30] = struct.pack("<H", (-s) & 0xFFFF)
c[32] = 0x88            # загрузочная запись
c[33] = 2               # эмуляция дискеты 1.44 МБ
c[34:36] = struct.pack("<H", 0)    # сегмент загрузки по умолчанию (0x7C0)
c[36] = 0
c[38:40] = struct.pack("<H", 1)    # сколько виртуальных секторов грузить
c[40:44] = struct.pack("<I", IMG)  # LBA образа

# --- Корневой каталог ---
r = bytearray(SEC)
recs = root_rec + dirrec(b"\x01", ROOT, SEC, 2) + dirrec(b"BOOT.IMG;1", IMG, len(img), 0)
r[0:len(recs)] = recs

# --- Таблицы путей ---
def pt(order):
    return struct.pack(order + "BBIH", 1, 0, ROOT, 1) + b"\x00" + b"\x00"
ptl = bytearray(SEC); ptl[0:10] = pt("<")
ptm = bytearray(SEC); ptm[0:10] = pt(">")

out = bytearray(SEC * 16)
for blk in (p, b, e, c, r, ptl, ptm):
    out += blk
out += img.ljust(img_secs * SEC, b"\x00")
assert len(out) == total * SEC
open(dst, "wb").write(out)
print(f"{dst}: {len(out)} байт, образ дискеты на LBA {IMG}")
