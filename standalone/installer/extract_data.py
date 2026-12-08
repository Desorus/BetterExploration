# Extracts the eight modified entries used to build Better Exploration.
# The game data is not part of the source. It is taken from a released
# Install_BetterExploration.exe or DesorusMods_Manager.exe, or from a game folder with
# the standalone form of Better Exploration installed (and all three expansions present).
# Usage: python3 extract_data.py <DesorusMods_Manager.exe | Install_BetterExploration.exe | game folder> [--standalone]
# --standalone: only the data of the standalone form is needed.
# The manager of the Better Exploration package has all the data; the other two only the data of the standalone form.
import os, sys, struct, zlib

FILES = {                                   # output file: crc32 of the modified entry (game version 1.8.0)
    'options_page.bin':      0x0e067724,    # DataPC_patch_01.forge, Interface options page
    'legend.bin':            0xf917c28b,    # DataPC_patch_01.forge, map legend
    'legend_ui.bin':         0xe67a6059,    # DataPC_patch_01.forge, world map UI
    'legend_ireland.bin':    0x2b9972b8,    # dlc_20\DataPC_20_dlc.forge
    'legend_paris.bin':      0xe7b11475,    # DataPC_207_dlc_patch_01.forge
    'legend_ragnarok.bin':   0xb1307774,    # dlc_148\DataPC_148_dlc.forge
    'registry_ragnarok.bin': 0x3c76fda3,    # dlc_148\DataPC_148_dlc.forge
    'gameplay_page.bin':     0x47547f11,    # DataPC_patch_01.forge, options page with Exploration Beams
    'options_page_compass.bin': 0xed78eeab, # Interface options page, only Compass (manager form)
    'options_page_panel.bin':   0x0b21974b, # Interface options page, only Territory Panel (manager form)
}
MANAGER_ONLY = ('options_page_compass.bin', 'options_page_panel.bin')
FORGES = ['DataPC_patch_01.forge', os.path.join('dlc_20', 'DataPC_20_dlc.forge'),
          'DataPC_207_dlc_patch_01.forge', os.path.join('dlc_148', 'DataPC_148_dlc.forge')]
MAGIC = bytes.fromhex('33aafb5799fa0410')
found = {}

def keep(data):
    c = zlib.crc32(data)
    for name, crc in FILES.items():
        if c == crc:
            found[name] = data

def block_len(d, p):
    # uncompressed block (type 4): magic, u16 version, u8 type, u32 max chunk, u32 chunks,
    # chunks x (u32 size, u32 size), then per chunk u32 checksum + data
    n = struct.unpack_from('<I', d, p + 15)[0]
    sizes = [struct.unpack_from('<I', d, p + 19 + 8 * i)[0] for i in range(n)]
    return 19 + 8 * n + sum(4 + s for s in sizes)

src = sys.argv[1]
if os.path.isdir(src):                      # game folder: entries appended with a VHMODTR1 tag
    for rel in FORGES:
        path = os.path.join(src, rel)
        if not os.path.exists(path):
            continue
        with open(path, 'rb') as f:
            f.seek(0, 2); end = f.tell()
            while end >= 64:
                f.seek(end - 64); t = f.read(64)
                if t[:8] != b'VHMODTR1':
                    break
                length, pos = struct.unpack_from('<Iq', t, 12)
                f.seek(pos); keep(f.read(length))
                end = pos
else:                                       # released installer: each entry is two blocks
    data = open(src, 'rb').read()
    q = data.find(b'DMFD' + struct.pack('<I', 2))   # released manager: BetterExploration.forgedata inside it
    if q >= 0:
        n = struct.unpack_from('<I', data, q + 8)[0]; q += 16
        for i in range(n):
            size = struct.unpack_from('<I', data, q + 216)[0]
            keep(data[q + 224:q + 224 + size]); q += 224 + size
    p = data.find(MAGIC)
    while p >= 0:
        if data[p + 10] == 4 and p + 19 <= len(data):
            q = p + block_len(data, p)
            if data[q:q + 8] == MAGIC and data[q + 10] == 4:
                keep(data[p:q + block_len(data, q)])
        p = data.find(MAGIC, p + 1)

missing = [n for n in FILES if n not in found]
if '--standalone' in sys.argv[2:]:
    missing = [n for n in missing if n not in MANAGER_ONLY]
if missing and all(n in MANAGER_ONLY for n in missing):
    sys.exit('not found in ' + src + ': ' + ', '.join(missing) + '\n'
             'Install_BetterExploration.exe has only the data of the standalone form: use the DesorusMods_Manager.exe of the Better Exploration package')
if missing:
    sys.exit('not found in ' + src + ': ' + ', '.join(missing))
for name, d in found.items():
    open(name, 'wb').write(d)
    print(name, len(d), 'bytes')
