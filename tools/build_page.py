"""Packs web/index.html, the font and the time zones into MatrixClock/page.h.
Needs: pip install fonttools brotli tzdata. The font file is Manrope (SIL Open Font License)."""
import gzip, os, re, sys, collections
import tzdata
from fontTools import subset
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, "..")

# Each zone file ends with its rule for today and later, like CST6 or EST5EDT,M3.2.0,M11.1.0.
base = os.path.join(os.path.dirname(tzdata.__file__), "zoneinfo")
groups = collections.defaultdict(list)
for name in open(os.path.join(os.path.dirname(tzdata.__file__), "zones")).read().split():
    if "/" not in name and name != "UTC" or name.startswith(("Etc/", "US/", "Canada/", "Brazil/", "Chile/", "Mexico/", "SystemV/")): continue
    groups[open(os.path.join(base, name), "rb").read().rstrip(b"\n").split(b"\n")[-1].decode()].append(name)
zones = ";".join(f"{rule}={','.join(names)}" for rule, names in sorted(groups.items()))
assert max(map(len, groups)) < 47, "a rule is too long for Settings.zone"

html = open(os.path.join(ROOT, "web", "index.html"), encoding="utf-8").read().replace("/*ZONES*/", zones)
html = re.sub(r"[ \t]{2,}//[^\n\"'`]*$", "", html, flags=re.M)          # comments after code
html = re.sub(r"^\s*//.*\n", "", html, flags=re.M)
html = re.sub(r"\n\s+", "\n", html)
page = gzip.compress(html.encode(), 9, mtime=0)

font_out = os.path.join(ROOT, "web", "manrope-small.woff2")
if len(sys.argv) > 1:                                                    # python build_page.py manrope.woff2 makes the small font again
    o = subset.Options(); o.flavor = "woff2"; o.layout_features = ["kern", "tnum"]
    f = subset.load_font(sys.argv[1], o); s = subset.Subsetter(o); s.populate(unicodes=[*range(32, 127), 0xB0, 0x2019, 0x2026, *range(0xC0, 0x100)]); s.subset(f)
    subset.save_font(f, font_out, o)
font = open(font_out, "rb").read()

def array(name, data):
    body = "\n".join("  " + ",".join(map(str, data[i:i + 32])) + "," for i in range(0, len(data), 32))
    return f"static const uint8_t {name}[] PROGMEM = {{\n{body}\n}};\n"
with open(os.path.join(ROOT, "MatrixClock", "page.h"), "w") as f:
    f.write("// The web page, packed by tools/build_page.py from web/index.html. Change it there, not here.\n#pragma once\n#include <Arduino.h>\n\n")
    f.write(array("PAGE_HTML", page) + "\n" + array("PAGE_FONT", font))
print(f"page {len(page)} bytes, font {len(font)} bytes, {sum(map(len, groups.values()))} time zones")
