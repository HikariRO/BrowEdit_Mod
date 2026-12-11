"""Install the independent BMP export menu after the existing overlays."""
from pathlib import Path
import re
p=Path("source/browedit/windows/MenuBar.cpp")
s=p.read_text(encoding="utf-8")
# The File menu's Exit hotkey is unchanged by localisation.
pattern=r"(?m)^([ \t]*)hotkeyMenuItem\([^\n]*HotkeyAction::Global_Exit[^\n]*\);[ \t]*$"
matches=list(re.finditer(pattern,s))
if len(matches)!=1:
    raise RuntimeError(f"Expected one File menu exit anchor, got {len(matches)}")
m=matches[0]
s=s[:m.start()]+m.group(1)+"hro_minimap_ui::menu(activeMapView ? activeMapView->map : nullptr);\n"+s[m.start():]
anchor="hro_validation::draw();"
if s.count(anchor)!=1:
    raise RuntimeError("Expected one validator popup anchor")
s=s.replace(anchor,anchor+" hro_minimap_ui::draw();",1)
s='#include <browedit/HroMinimapUI.h>\n'+s
p.write_text(s,encoding="utf-8")
