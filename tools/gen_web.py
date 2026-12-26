# Embeds tools/webpage.html into DayPulse/webpage.h
import sys
h = open("tools/webpage.html", encoding="utf-8").read()
assert ')=====' not in h
open("DayPulse/webpage.h", "w", encoding="utf-8").write(
  "// Generated from tools/webpage.html by tools/gen_web.py\n#pragma once\n#include <pgmspace.h>\n"
  "static const char WEBPAGE[] PROGMEM = R\"=====(" + h + ")=====\";\n")
