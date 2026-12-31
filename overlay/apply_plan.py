"""Add an independent image-plan import and keep File actions visible."""
from pathlib import Path
p=Path("source/browedit/windows/MenuBar.cpp")
s=p.read_text(encoding="utf-8")
def replace(a,b):
    global s
    if s.count(a)!=1: raise RuntimeError(f"Expected one anchor, found {s.count(a)}: {a}")
    s=s.replace(a,b,1)
s='#include <browedit/HroPlanUI.h>\n'+s
replace('hotkeyMenuItem(i18n::tr("Open"), HotkeyAction::Global_Load);',
'''hotkeyMenuItem(i18n::tr("Open"), HotkeyAction::Global_Load);
        if (ImGui::MenuItem(i18n::spanish?"Nuevo desde minimapa...":"New from minimap..."))
            hro_plan_ui::open(this);
        if (ImGui::MenuItem(i18n::spanish?"Generar mapa nuevo desde abierto...":"Generate new map from open map...",nullptr,false,activeMapView!=nullptr))
            hro_plan_ui::open(this,true);
        if (ImGui::MenuItem(i18n::spanish?"Ultimo informe de generacion":"Last generation report",nullptr,false,!hro_plan_ui::state().report.empty()))
            hro_plan_ui::state().showReport=true;''')
# Remove the old remake entry and its setup block. The historical patch
# remains for upstream compatibility; no user-facing conservative action.
start=s.index('if (activeMapView && ImGui::MenuItem(i18n::tr("Remake current map...")))')
end=s.index('if(activeMapView)\n\t\t\thotkeyMenuItem(i18n::tr("Save ")',start)
block=s[start:end]
if block.count("ImGui::MenuItem(")!=1 or "hotkeyMenuItem(" in block:
    raise RuntimeError("Unexpected conservative remake menu block")
s=s[:start]+s[end:]
for label in ("Save as ","Export to folder","Export mapdata for lightmapping"):
    replace(f'if (activeMapView && ImGui::MenuItem(i18n::tr("{label}")))',
            f'if (ImGui::MenuItem(i18n::tr("{label}"),nullptr,false,activeMapView!=nullptr))')
replace('if(activeMapView)\n\t\t\thotkeyMenuItem(i18n::tr("Save ") + activeMapView->map->name, HotkeyAction::Global_Save);',
'''if(activeMapView)
            hotkeyMenuItem(i18n::tr("Save ") + activeMapView->map->name, HotkeyAction::Global_Save);
        else ImGui::MenuItem(i18n::spanish?"Guardar":"Save","Ctrl+S",false,false);''')
replace('hro_minimap_ui::draw();','hro_minimap_ui::draw(); hro_plan_ui::draw(this);')
p.write_text(s,encoding="utf-8")
