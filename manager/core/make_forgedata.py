# Builds BetterExploration.forgedata: the game data changes used by the DesorusMods core.
# Format (version 2): "DMFD", u32 version, u32 count, u32 parts (the parts the player chose;
# the manager writes it), then per entry: wchar path[96] (inside the game folder), u64 fid,
# u32 crc32 of the original entry, u32 optional (1 = skip if the file is missing),
# u32 needs (parts that must be chosen), u32 excludes (parts that must not be chosen),
# u32 size, u32 crc32 of the data, data.
# Parts: 1 Compass, 2 Territory Panel, 4 Legend, 8 Exploration Beams.
# Usage: python3 make_forgedata.py <folder with the .bin files> <output>
import struct, sys, zlib, os
COMPASS, PANEL, LEGEND, BEAMS = 1, 2, 4, 8
P01 = 'DataPC_patch_01.forge'
ENTRIES = [  # file, forge, fid, crc32 of the original entry (game 1.8.0), optional, needs, excludes
    ('options_page.bin',         P01, 0x1c8c79d4a51, 0x0cec2a52, 0, COMPASS | PANEL, 0),
    ('options_page_compass.bin', P01, 0x1c8c79d4a51, 0x0cec2a52, 0, COMPASS, PANEL),
    ('options_page_panel.bin',   P01, 0x1c8c79d4a51, 0x0cec2a52, 0, PANEL, COMPASS),
    ('legend.bin',               P01, 0x1901062d366, 0xe3a324c8, 0, LEGEND, 0),
    ('legend_ui.bin',            P01, 0x4591339711,  0x63b8639d, 0, LEGEND, 0),
    ('legend_ireland.bin',    'dlc_20\\DataPC_20_dlc.forge',   0x1dfa004147e, 0xa4ba1fe5, 1, LEGEND, 0),
    ('legend_paris.bin',      'DataPC_207_dlc_patch_01.forge', 0x1e27bc8a6ea, 0xd7d71b37, 1, LEGEND, 0),
    ('legend_ragnarok.bin',   'dlc_148\\DataPC_148_dlc.forge', 0x1e8db77b4fb, 0x936ee368, 1, LEGEND, 0),
    ('registry_ragnarok.bin', 'dlc_148\\DataPC_148_dlc.forge', 0x1dee453e5ef, 0x8328210c, 1, LEGEND, 0),
    ('gameplay_page.bin',        P01, 0x1c8c79d086a, 0x37aff6bb, 0, BEAMS, 0),
]
src, out = sys.argv[1], sys.argv[2]
b = bytearray(b'DMFD' + struct.pack('<III', 2, len(ENTRIES), COMPASS | PANEL | LEGEND | BEAMS))
for name, forge, fid, ocrc, opt, needs, excl in ENTRIES:
    data = open(os.path.join(src, name), 'rb').read()
    path = forge.encode('utf-16-le').ljust(192, b'\0')
    b += path + struct.pack('<QIIIIII', fid, ocrc, opt, needs, excl, len(data), zlib.crc32(data)) + data
open(out, 'wb').write(b)
print(out, len(b), 'bytes')
