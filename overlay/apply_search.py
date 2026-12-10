"""v3.676 bounded structural search; runs after v3.675 overlay."""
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

s='#include "HroSearchCore.h"\n#include <unordered_map>\n#include <chrono>\n'+s

# Use indexed local neighbours rather than a quadratic boundary cross product.
a=s.index("bool connectWalkableRegions(Gnd* gnd, Gat* gat)")
b=s.index("bool pruneTinyWalkableRegions",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
replace("const int maximumConnections = 128;", "const int maximumConnections = 24;")
section("\t\t\tconst int mainStep =", "\n\t\t\tif (bestDistance == std::numeric_limits<long long>::max())",
        """			std::vector<unsigned char> targetBoundary(std::size_t(gat->width)*gat->height,0);
			for (auto pos:regions[targetRegion].boundary)
				targetBoundary[std::size_t(pos.y)*gat->width+pos.x]=1;
			for (auto from:regions[0].boundary) {
				for(int dy=-12;dy<=12;++dy) for(int dx=-12+std::abs(dy);dx<=12-std::abs(dy);++dx) {
					const int x=from.x+dx,y=from.y+dy;
					if(x<0 || y<0 || x>=gat->width || y>=gat->height ||
						!targetBoundary[std::size_t(y)*gat->width+x]) continue;
					glm::ivec2 to(x,y);
					const float heightDelta=averageGatHeight(from)-averageGatHeight(to);
					if(!hro_structure::shortConnection(dx,dy,heightDelta)) continue;
					const long long distance=(long long)dx*dx+(long long)dy*dy+
						(long long)(std::abs(heightDelta)*400.0f);
					if(distance<bestDistance){bestDistance=distance;mainCell=from;targetCell=to;}
				}
			}
""")
s=prefix+s+suffix

a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]

# Only elongated models require a hard constraint. Broad model footprints
# are soft evidence, not a reason to glue an entire mine together.
replace("std::set<std::pair<int,int>> protectedSeams;",
        "std::set<std::pair<int,int>> protectedSeams, modelSeams;")
replace("auto protect = [&](int a, int b) {",
        "auto protect = [&](int a, int b, bool hard) {")
replace("protectedSeams.emplace((std::min)(a,b),(std::max)(a,b));",
        "(hard ? protectedSeams : modelSeams).emplace((std::min)(a,b),(std::max)(a,b));")
replace("const int x0=(std::max)(0,int(std::floor((minX-0.3f)/blockSize)));",
        """const bool hard=(std::max)(spanX,spanY)>=4.0f &&
			(std::max)(spanX,spanY)>=2.5f*(std::max)(0.5f,(std::min)(spanX,spanY));
		const int x0=(std::max)(0,int(std::floor((minX-0.3f)/blockSize)));""")
replace("if(x<x1) protect(i,i+1);","if(x<x1) protect(i,i+1,hard);")
replace("if(y<y1) protect(i,i+columns);","if(y<y1) protect(i,i+columns,hard);")
# Weighted region partition: hard seams stay intact; soft connections
# cannot merge a macro region beyond 45% of the visible terrain.
section("\tauto mustJoin =", "\n\t// Pack whole irregular regions.",
        """	std::vector<hro_search::Link> structuralLinks;
	auto addLink=[&](int first,int second,bool horizontal) {
		const int openings=seamOpenings(first,second,horizontal);
		const int run=continuousSeam(first,horizontal);
		const bool hard=protectedSeams.count({first,second})!=0;
		const int score=openings*5+run*4+(modelSeams.count({first,second})?20:0);
		structuralLinks.push_back({first,second,score,hard});
	};
	for(int block:terrainBlocks) {
		const int x=block%columns,y=block/columns;
		if(x+1<columns && isTerrainBlock[block+1]) addLink(block,block+1,true);
		if(y+1<rows && isTerrainBlock[block+columns]) addLink(block,block+columns,false);
	}
	auto split=hro_search::partition(terrainWeights,std::move(structuralLinks),6+strength/25);
	auto regions=std::move(split.groups);
	if(regions.size()<2 || split.maxNovelty<minimumNovelty)
		return failRemake(std::string(i18n::spanish ?
			"Las estructuras protegidas impiden una remodelacion suficiente. Diferencia posible: " :
			"Protected structures prevent sufficient remodeling. Possible difference: ")+
			std::to_string(split.maxNovelty)+"%. "+
			(i18n::spanish?"Prueba un fragmento menor.":"Try a smaller fragment size."));

	// Precalculate ground border masks and cache edge comparisons. Previously
	// each placement reread terrain and compared every GAT edge from scratch.
	std::vector<std::vector<std::vector<unsigned char>>> floorEdge(blockCount,
		std::vector<std::vector<unsigned char>>(4,std::vector<unsigned char>(blockSize,0)));
	for(int block:terrainBlocks) for(int face=0;face<4;++face)
		for(int k=0;k<blockSize;++k) {
			const int x=(block%columns)*blockSize+(face==0?0:face==1?blockSize-1:k);
			const int y=(block/columns)*blockSize+(face==2?0:face==3?blockSize-1:k);
			floorEdge[block][face][k]=gnd->cubes[x][y]->tileUp!=-1;
		}
	std::unordered_map<unsigned long long,hro_search::Fit> fits;
	auto getFit=[&](int a,int side,int b,int opposite) {
		const auto key=((unsigned long long)a*blockCount+b)*4+side;
		auto it=fits.find(key);
		if(it!=fits.end()) return it->second;
		auto f=hro_search::fit(edge[a][side],edge[b][opposite],floorEdge[a][side],floorEdge[b][opposite]);
		if(fits.size()<100000)fits.emplace(key,f);
		return f;
	};
	hro_search::Budget budget{3000000};
	const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
	bool exhausted=false;
""")
replace("for (int attempt = 0; attempt < 768; ++attempt)",
        "for (int attempt = 0; attempt < 96 && !exhausted && candidates.size()<24; ++attempt)")
replace("bool valid = true; int contacts = 0, surfaceContacts = 0, openMatches = 0; long long openingsScore = 0;",
        """if(exhausted) break;
					if(!budget.take(1) || std::chrono::steady_clock::now()>=deadline) {exhausted=true;break;}
					bool valid = true; int contacts = 0, surfaceContacts = 0, openMatches = 0, nearMatches=0; long long openingsScore = 0;""")
replace("const int destination = y * columns + x;\n\t\t\t\t\t\tif (occupied[destination])",
        """const int destination = y * columns + x;
						if(!budget.take()) {exhausted=true;valid=false;break;}
						if (occupied[destination])""")
section("\t\t\t\t\t\t\tconst int other=candidate[neighbour];", "\n\t\t\t\t\t\t};",
        """							const auto f=getFit(source,side,candidate[neighbour],otherSide);
							surfaceContacts+=f.ground;openMatches+=f.open;nearMatches+=f.nearbyMatches;
							openingsScore+=f.score;""")
replace("if (!valid || (placedRegions && (surfaceContacts<2 || (regionWalkable && openMatches==0)))) continue;",
        """if (!valid || (placedRegions && (surfaceContacts<1 || (regionWalkable && openMatches==0 && nearMatches==0)))) continue;""")
replace("if (placements.empty()) { placementFailed = true; break; }",
        "if (exhausted || placements.empty()) { placementFailed = true; break; }")
replace("if (placementFailed) continue;",
        "if (exhausted) break;\n\t\tif (placementFailed) continue;")
replace("if (candidates.empty())\n\t\treturn failRemake((i18n::spanish ?",
        """if(candidates.empty() && exhausted)
		return failRemake(std::string(i18n::spanish ?
			"Busqueda limitada para evitar bloqueos. Diferencia maxima: " :
			"Search limited to avoid freezing. Maximum difference: ")+std::to_string(bestNovelty)+"%.");
	if (candidates.empty())
		return failRemake((i18n::spanish ?""")
replace("const int finalists = std::min(128, (int)candidates.size());",
        "const int finalists = std::min(24, (int)candidates.size());")
s=prefix+s+suffix
# OpenPopup and BeginPopupModal must use the exact same label/ID.
# In this ImGui version the ### suffix is not equivalent to the old bare ID.
# Keep the translated title but share the label at both call sites.
popup_label = 'i18n::spanish ? "Remodelar mapa###RemakeMapPopup" : "Remake map###RemakeMapPopup"'
replace('ImGui::OpenPopup("RemakeMapPopup")',
        'ImGui::OpenPopup(' + popup_label + ')')
replace('ImGui::BeginPopupModal("RemakeMapPopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize)',
        'ImGui::BeginPopupModal(' + popup_label + ', nullptr, ImGuiWindowFlags_AlwaysAutoResize)')
if s.count(popup_label) != 2 or 'ImGui::OpenPopup("RemakeMapPopup")' in s:
    raise RuntimeError("Remake popup open/display IDs must match")
replace('ImGui::TextDisabled("Lower values preserve more walls and terrain from the source map.");',
        'ImGui::TextDisabled("%s", i18n::spanish ? "Una intensidad baja conserva mas paredes y terreno original." : "Lower values preserve more walls and terrain from the source map.");')
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
