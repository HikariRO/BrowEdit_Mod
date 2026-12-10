"""v3.678 actual mesh crossings and explicit adaptive-model mode."""
from pathlib import Path
p=Path("source/browedit/BrowEdit.cpp")
raw=p.read_bytes()
crlf=b"\r\n" in raw
s=raw.decode("latin-1").replace("\r\n","\n")

def replace(old,new):
    global s
    if s.count(old)!=1:
        raise RuntimeError(f"Expected one anchor, found {s.count(old)}: {old[:120]!r}")
    s=s.replace(old,new,1)

def section(start,end,new):
    global s
    if s.count(start)!=1: raise RuntimeError(f"Bad start: {start}")
    a=s.index(start)
    b=s.index(end,a)
    s=s[:a]+new+s[b:]

s='#include "HroModelSeams.h"\nnamespace { bool hroAdaptGroundModels = false; }\n'+s
# Use actual triangles rather than an AABB expanded by 0.3 GND cells.
replace("auto verts = collider->getAllVerticesWorldSpace();",
        "auto verts = collider->getVerticesWorldSpace();")
section("\t\t// Include a small tolerance for neighbouring pieces of the same track.",
        "\n\t});\n\t// Wide, uninterrupted",
        """		const bool elongated=(std::max)(spanX,spanY)>=4.0f &&
			(std::max)(spanX,spanY)>=2.5f*(std::max)(0.5f,(std::min)(spanX,spanY));
		auto point=[&](const glm::vec3& v) {
			return hro_model::Point{v.x/10.0f+sourcePadX,
				sourceGnd->height+1.0f-v.z/10.0f+sourcePadY};
		};
		// If there is a void or a steep height break anywhere under this model's
		// footprint, treat it conservatively as a possible bridge. Ground-level
		// adaptation only relaxes seams for models supported by terrain.
		bool bridgeRisk=false;
		const int x0=(std::max)(0,int(std::floor(minX)));
		const int y0=(std::max)(0,int(std::floor(minY)));
		const int x1=(std::min)(gnd->width-1,int(std::floor(maxX)));
		const int y1=(std::min)(gnd->height-1,int(std::floor(maxY)));
		for(int y=y0;y<=y1&&!bridgeRisk;++y) for(int x=x0;x<=x1;++x) {
			auto c=gnd->cubes[x][y];
			if(c->tileUp==-1){bridgeRisk=true;break;}
			if(x<x1) {
				auto n=gnd->cubes[x+1][y];
				if(std::abs(c->h2-n->h1)>5 || std::abs(c->h4-n->h3)>5){bridgeRisk=true;break;}
			}
			if(y<y1) {
				auto n=gnd->cubes[x][y+1];
				if(std::abs(c->h3-n->h1)>5 || std::abs(c->h4-n->h2)>5){bridgeRisk=true;break;}
			}
		}
		const bool hard=bridgeRisk || (elongated && !hroAdaptGroundModels);
		std::set<std::pair<int,int>> hits;
		for(std::size_t i=0;i+2<verts.size();i+=3)
			for(auto e:hro_model::crossings(point(verts[i]),point(verts[i+1]),point(verts[i+2]),columns,rows,blockSize))
				hits.emplace(e.a,e.b);
		for(auto e:hits) protect(e.first,e.second,hard);""")
# Strongly prefer keeping a model's original seam even when it is adaptable.
replace("const int score=openings*5+run*4+(modelSeams.count({first,second})?20:0);",
        "const int score=openings*5+run*4+(modelSeams.count({first,second})?150:0);")
replace("candidateVisualPenalty(gnd, candidate, columns, rows, blockSize);",
        "candidateVisualPenalty(gnd, candidate, columns, rows, blockSize) + hro_model::brokenPenalty(candidate,columns,modelSeams);")
# Provide a meaningful way forward from the exact error in the screenshot.
replace('(i18n::spanish?"Prueba un fragmento menor.":"Try a smaller fragment size."));',
        """(hroAdaptGroundModels ?
				(i18n::spanish?"Prueba un fragmento menor; los puentes siguen protegidos.":"Try a smaller fragment; bridges remain protected.") :
				(i18n::spanish?"Activa Adaptar vias y decoracion o reduce el fragmento.":"Enable Adapt tracks and decoration or reduce the fragment size.")));""")
# The existing modal already has an intensity control. Put the new option
# immediately below it; strict mode remains the default.
replace('ImGui::TextDisabled("%s", i18n::spanish ? "Una intensidad baja conserva mas paredes y terreno original." : "Lower values preserve more walls and terrain from the source map.");',
        """ImGui::TextDisabled("%s", i18n::spanish ? "Una intensidad baja conserva mas paredes y terreno original." : "Lower values preserve more walls and terrain from the source map.");
	ImGui::Checkbox(i18n::spanish ? "Adaptar vias y decoracion###HroAdaptGroundModels" : "Adapt tracks and decoration###HroAdaptGroundModels", &hroAdaptGroundModels);
	ImGui::TextWrapped("%s", i18n::spanish ?
		"Permite separar modelos sobre suelo firme cuando sea necesario. Los puentes detectados se protegen. Revisa las uniones de vias." :
		"Allows ground-supported models to separate when necessary. Detected bridges remain protected. Review track joins.");""")
# Correct the slider label, which was incorrectly displaying two percent signs.
replace('i18n::tr("Remake strength (%%)")',
        'i18n::spanish ? "Intensidad de reconstruccion (%)" : "Remake strength (%)"')
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
