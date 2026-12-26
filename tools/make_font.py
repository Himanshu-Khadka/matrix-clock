"""Builds MatrixClock/font.h from the letter drawings below. Run it again after changing a drawing."""
import os
HERE = os.path.dirname(os.path.abspath(__file__))

# Small letters, 5 dots tall. One row per string, groups separated by spaces.
SMALL = {
 "A": "### #.# ### #.# #.#", "B": "##. #.# ##. #.# ##.", "C": "### #.. #.. #.. ###", "D": "##. #.# #.# #.# ##.",
 "E": "### #.. ##. #.. ###", "F": "### #.. ##. #.. #..", "G": "### #.. #.# #.# ###", "H": "#.# #.# ### #.# #.#",
 "I": "# # # # #", "J": "..# ..# ..# #.# ###", "K": "#.# #.# ##. #.# #.#", "L": "#.. #.. #.. #.. ###",
 "M": "#...# ##.## #.#.# #...# #...#", "N": "#..# ##.# #.## #..# #..#", "O": "### #.# #.# #.# ###", "P": "### #.# ### #.. #..",
 "Q": "### #.# #.# ### ..#", "R": "##. #.# ##. #.# #.#", "S": "### #.. ### ..# ###", "T": "### .#. .#. .#. .#.",
 "U": "#.# #.# #.# #.# ###", "V": "#.# #.# #.# #.# .#.", "W": "#...# #...# #.#.# ##.## #...#", "X": "#.# #.# .#. #.# #.#",
 "Y": "#.# #.# ### .#. .#.", "Z": "### ..# .#. #.. ###",
 "0": "### #.# #.# #.# ###", "1": ".#. ##. .#. .#. ###", "2": "### ..# ### #.. ###", "3": "### ..# ### ..# ###",
 "4": "#.# #.# ### ..# ..#", "5": "### #.. ### ..# ###", "6": "### #.. ### #.# ###", "7": "### ..# ..# ..# ..#",
 "8": "### #.# ### #.# ###", "9": "### #.# ### ..# ###",
 " ": ".. .. .. .. ..", "!": "# # # . #", ".": ". . . . #", ",": ".. .. .. .# #.", "-": "... ... ### ... ...", ":": ". # . # .",
 "%": "#.# ..# .#. #.. #.#", "/": "..# ..# .#. #.. #..", "?": "### ..# .#. ... .#.", "'": "# # . . .", "+": "... .#. ### .#. ...",
}
# Clock digits, 6 wide, 7 tall, two-dot strokes.
BIG = {
 "0": ".####. ##..## ##..## ##..## ##..## ##..## .####.", "1": "..##.. .###.. ..##.. ..##.. ..##.. ..##.. .####.",
 "2": ".####. ##..## ....## ...##. ..##.. .##... ######", "3": ".####. ##..## ....## ..###. ....## ##..## .####.",
 "4": "...##. ..###. .####. ##.##. ###### ...##. ...##.", "5": "###### ##.... #####. ....## ....## ##..## .####.",
 "6": ".####. ##.... ##.... #####. ##..## ##..## .####.", "7": "###### ....## ...##. ..##.. ..##.. ..##.. ..##..",
 "8": ".####. ##..## ##..## .####. ##..## ##..## .####.", "9": ".####. ##..## ##..## .##### ....## ....## .####.",
 "-": "...... ...... ...... .####. ...... ...... ......", " ": "...... ...... ...... ...... ...... ...... ......",
}
# Medium digits for temperature and timer, 4 wide, 7 tall.
MID = {
 "0": ".##. #..# #..# #..# #..# #..# .##.", "1": ".#. ##. .#. .#. .#. .#. ###", "2": ".##. #..# ...# ..#. .#.. #... ####",
 "3": ".##. #..# ...# .##. ...# #..# .##.", "4": "..#. .##. .##. #.#. #### ..#. ..#.", "5": "#### #... ###. ...# ...# #..# .##.",
 "6": ".##. #... #... ###. #..# #..# .##.", "7": "#### ...# ..#. ..#. .#.. .#.. .#..", "8": ".##. #..# #..# .##. #..# #..# .##.",
 "9": ".##. #..# #..# .### ...# ...# .##.", "-": "... ... ... ### ... ... ...", ":": ". . # . # . .", " ": "... ... ... ... ... ... ...",
 "o": "## ## .. .. .. .. ..", "C": ".### #... #... #... #... #... .###", "F": "#### #... #... ###. #... #... #...",
}
# Text letters, 7 tall, given as columns (bit 0 = top row), from space to ~.
TEXT = """
00 00 00|5F|07 00 07|14 7F 14 7F 14|24 2A 7F 2A 12|23 13 08 64 62|36 49 56 20 50|07|1C 22 41|41 22 1C|2A 1C 7F 1C 2A|08 08 3E 08 08|
40 30|08 08 08 08|40|20 10 08 04 02|3E 41 41 3E|42 7F 40|62 51 49 46|22 49 49 36|18 14 12 7F|2F 49 49 31|3E 49 49 32|01 71 09 07|36 49 49 36|
26 49 49 3E|14|40 34|08 14 22|14 14 14 14|22 14 08|02 51 09 06|3E 41 5D 55 5E|7E 09 09 7E|7F 49 49 36|3E 41 41 22|7F 41 41 3E|7F 49 49 41|7F 09 09 01|
3E 41 49 7A|7F 08 08 7F|41 7F 41|20 40 40 3F|7F 08 14 63|7F 40 40 40|7F 02 0C 02 7F|7F 04 08 10 7F|3E 41 41 3E|7F 09 09 06|3E 41 61 7E|7F 09 19 66|
26 49 49 32|01 01 7F 01 01|3F 40 40 3F|1F 20 40 20 1F|3F 40 38 40 3F|63 14 08 14 63|07 08 70 08 07|61 51 49 45 43|7F 41|02 04 08 10 20|41 7F|04 02 01 02 04|
40 40 40 40|01 02|20 54 54 78|7F 48 44 38|38 44 44 28|38 44 48 7F|38 54 54 18|08 7E 09 02|08 54 54 3C|7F 08 04 78|7D|40 3D|7F 10 28 44|7F|
7C 04 78 04 78|7C 08 04 78|38 44 44 38|7C 14 14 08|08 14 14 7C|7C 08 04 08|48 54 54 24|04 3F 44 20|3C 40 20 7C|1C 20 40 20 1C|3C 40 30 40 3C|
44 28 10 28 44|0C 50 50 3C|44 64 54 4C|08 36 41|7F|41 36 08|10 08 10 08
"""

def cols(drawing):
    rows = drawing.split()
    w = len(rows[0]); assert all(len(r) == w for r in rows), drawing
    return [sum(1 << y for y, r in enumerate(rows) if r[x] == "#") for x in range(w)]

def table(name, glyphs, height):
    first, last = min(map(ord, glyphs)), max(map(ord, glyphs))
    data, index = [], []
    for c in range(first, last + 1):
        g = glyphs.get(chr(c), [])
        index.append((len(data), len(g))); data += g
    out = [f"static const uint8_t {name}_DATA[] = {{"]
    for i in range(0, len(data), 20): out.append("  " + ", ".join(f"0x{b:02X}" for b in data[i:i+20]) + ",")
    out += ["};", f"static const Glyph {name}_INDEX[] = {{"]
    for i in range(0, len(index), 12): out.append("  " + ", ".join(f"{{{a}, {b}}}" for a, b in index[i:i+12]) + ",")
    out += ["};", f"static const Font {name} = {{{first}, {last}, {height}, {name}_INDEX, {name}_DATA}};", ""]
    return out

text = [[int(b, 16) for b in g.split()] for g in TEXT.replace("\n", "").split("|")]
assert len(text) == 95, len(text)
lines = ["// Letters for the matrix. Made by tools/make_font.py: change the drawings there, not here.", "#pragma once", "#include <stdint.h>", "",
 "struct Glyph { uint16_t start; uint8_t width; };            // where a letter's columns begin, and how many",
 "struct Font { uint8_t first, last, height; const Glyph *index; const uint8_t *data; };", "",
 "// Each byte is one column of dots. Bit 0 is the top row.", ""]
lines += table("FONT_SMALL", {k: cols(v) for k, v in SMALL.items()}, 5)
lines += table("FONT_BIG", {k: cols(v) for k, v in BIG.items()}, 7)
lines += table("FONT_MID", {k: cols(v) for k, v in MID.items()}, 7)
lines += table("FONT_TEXT", {chr(32 + i): g for i, g in enumerate(text)}, 7)
open(os.path.join(HERE, "..", "MatrixClock", "font.h"), "w").write("\n".join(lines))
print("font.h written")
