"""Revision with paired presentation plus the bounded GL-name table fix."""
from build091 import checked,once,surface,recipe
import sys
from pathlib import Path as P
def pages():
 h=checked('v09/app/hd.hpp','9f25b80a67b030e2b0a129ebec222348b7e2bda4c4960276a0b73b897c9dc024')
 return h[:h.index('static Page* page(')]+P('v091/pages.hpp').read_text()+h[h.index('static void drop('):]
def update():
 s=recipe().replace("work/v091","work/v091b")
 s=once(s,"    (out/'surface.hpp').write_text", "    (out/'hd.hpp').write_text(pages(),encoding='utf8')\n    (out/'surface.hpp').write_text")
 return once(s,"paths=[P('v091/build091.py')","paths=[P('v091/corrected.py'),P('v091/pages.hpp'),P('v091/build091.py')")
if __name__=='__main__':
 if not __debug__ or not set(sys.argv[1:])<={'--lab','--repeat','--avd'}:raise ValueError('flags')
 exec(compile(update(),'v09/build09.py','exec'))
