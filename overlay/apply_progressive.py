"""v3.682 progressive topology-first search; keep existing final geometry gates."""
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
s='#include "HroProgressiveCore.h"\n'+s
a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
replace("auto split=hro_search::partition(terrainWeights,std::move(structuralLinks),6+strength/25);",
        """auto rigidGroups=hro_progressive::fixedGroups(terrainWeights,structuralLinks);
	auto split=hro_search::partition(terrainWeights,std::move(structuralLinks),6+strength/25);""")
# Macro-region partition limits must not prevent the finer rigid-group search.
a=s.index("\tif(regions.size()<2 || split.maxNovelty<minimumNovelty)")
b=s.index("\t// Precalculate ground border masks",a)
s=s[:a]+s[b:]
replace("const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);",
        """// Progressive search uses the actual padded GAT mask and compatible
	// GND seams before the existing full geometry and model validation.
	const int pw=columns*blockSize*2,ph=rows*blockSize*2;
	std::vector<unsigned char> sourceWalk(std::size_t(pw)*ph,0);
	for(int y=0;y<ph;++y)for(int x=0;x<pw;++x)
		sourceWalk[std::size_t(y)*pw+x]=hro_validation::walkable(gat->cubes[x][y]->gatType);
	auto canJoin=[&](int first,int second,bool horizontal,int k) {
		const int fx=(first%columns)*blockSize+(horizontal?blockSize-1:k/2);
		const int fy=(first/columns)*blockSize+(horizontal?k/2:blockSize-1);
		const int sx=(second%columns)*blockSize+(horizontal?0:k/2);
		const int sy=(second/columns)*blockSize+(horizontal?k/2:0);
		if(!hroVisibleFloor(gnd,fx,fy)||!hroVisibleFloor(gnd,sx,sy))return false;
		auto l=gnd->cubes[fx][fy],r=gnd->cubes[sx][sy];
		return horizontal?hro_structure::compatibleCut(l->h2,l->h4,r->h1,r->h3,false):
			hro_structure::compatibleCut(l->h3,l->h4,r->h1,r->h2,false);
	};
	const auto progressiveDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
	const auto progressive=hro_progressive::search(terrainWeights,rigidGroups,columns,rows,
		minimumNovelty,hro_remake::minimumNovelty(10),random,
		[&](const std::vector<int>& layout){
			return hro_topology::acceptable(originalTopology,hro_progressive::scanLayout(
				layout,columns,rows,blockSize*2,sourceWalk,canJoin));
		},[&](){return std::chrono::steady_clock::now()>=progressiveDeadline;});
	bestNovelty=(std::max)(bestNovelty,progressive.best);
	for(const auto& layout:progressive.candidates)
		if(uniqueLayouts.insert(hro_remake::terrainKey(layout,terrainWeights)).second)
			candidates.emplace_back(-1000000000000LL-hro_remake::novelty(layout,terrainWeights,columns),layout);
	const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);""")
replace("for (int attempt = 0; attempt < 96 && !exhausted && candidates.size()<24; ++attempt)",
        """for (int attempt = 0; attempt < 96 && !exhausted && candidates.size()<24 &&
		regions.size()>=2 && split.maxNovelty>=minimumNovelty; ++attempt)""")
# Prioritize requested novelty, then the progressive candidates over layouts
# that only had a favourable raw (unrepaired) collision count.
replace("return connectivityScores[a]>connectivityScores[b];",
        """const bool ap=candidates[a].first<-1000000000000LL,bp=candidates[b].first<-1000000000000LL;
		const bool ar=hro_remake::novelty(candidates[a].second,terrainWeights,columns)>=minimumNovelty;
		const bool br=hro_remake::novelty(candidates[b].second,terrainWeights,columns)>=minimumNovelty;
		if(ap&&bp&&ar!=br)return ar;
		if(ap!=bp)return ap;
		if(ap&&bp)return candidates[a].first<candidates[b].first;
		return connectivityScores[a]>connectivityScores[b];""")
replace('std::to_string(bestRegionCount)+".");',
        """std::to_string(bestRegionCount)+
			(i18n::spanish?", movimientos seguros: ":", safe moves: ")+std::to_string(progressive.accepted)+
			(i18n::spanish?", diferencia progresiva: ":", progressive difference: ")+std::to_string(progressive.best)+"%.");""")
s=prefix+s+suffix
# The previous local repair sampled the centre and then added half a cell,
# extrapolating beyond the GND quad for the right/bottom half. Sample corners.
replace("const float u=(x%2)*0.5f,v=(y%2)*0.5f;", "const float u=(x%2)*0.5f,v=(y%2)*0.5f;") if False else None
replace("const float u=(x%2)*0.5f,v=(y%2)*0.5f;", "const float u=(x%2)*0.5f,v=(y%2)*0.5f;") if False else None
# The v3.681 overlay already uses corner coordinates in the actual opening
# code; its centre-height estimator intentionally uses +0.25.
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
