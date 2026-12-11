"""v3.687 restore the depth and close new black backing seams."""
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
s='#include "HroProgressiveCore.h"\n#include <string>\nnamespace { bool hroConservativeRemake = true; std::string hroLastRemakeSummary; }\n'+s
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
	std::vector<unsigned char> sourceFloor(std::size_t(gnd->width)*gnd->height,0);
	for(int y=0;y<gnd->height;++y)for(int x=0;x<gnd->width;++x)
		sourceFloor[std::size_t(y)*gnd->width+x]=hroVisibleFloor(gnd,x,y);
	int surfaceRejected=0;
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
	const auto progressiveDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(8);
	const auto progressive=hro_progressive::search(terrainWeights,rigidGroups,columns,rows,
		minimumNovelty,hroConservativeRemake?5:minimumNovelty,random,
		[&](const std::vector<int>& layout){
			if(!hro_topology::acceptable(originalTopology,hro_progressive::scanLayout(
				layout,columns,rows,blockSize*2,sourceWalk,canJoin)))return false;
			const auto candidateSurface=hro_progressive::scanSurface(layout,columns,rows,blockSize,sourceFloor);
			if(!hro_structure::preservesSurface(originalSurface,candidateSurface) ||
				!hro_structure::noNewDetached(originalSurface,candidateSurface)) {++surfaceRejected;return false;}
			return true;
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
		if(ap!=bp)return ap;
		if(ap&&ar!=br)return ar;
		if(ap&&bp)return candidates[a].first<candidates[b].first;
		return connectivityScores[a]>connectivityScores[b];""")
replace('std::to_string(bestRegionCount)+".");',
        """std::to_string(bestRegionCount)+
			(i18n::spanish?", movimientos seguros: ":", safe moves: ")+std::to_string(progressive.accepted)+
			(i18n::spanish?", diferencia progresiva: ":", progressive difference: ")+std::to_string(progressive.best)+"%.");""")
# Distinguish the existing quality gates. No thresholds are changed.
replace("int tried=0, failedConnections=0, failedQuality=0, bestRepaired=0;",
        """int tried=0, failedConnections=0, failedQuality=0, bestRepaired=0;
	int failedWalk=0,failedSurface=0,failedTopology=0,failedVisible=0,failedVoid=0,failedSteep=0;""")
replace("if(tried>=6 || (tried && std::chrono::steady_clock::now()>=repairDeadline)) break;",
        "if(tried>=12 || (tried && std::chrono::steady_clock::now()>=repairDeadline)) break;")
replace("""if (originalWalkable <= 0 || finalWalkable * 100 < originalWalkable * 90 ||
		!hro_structure::preservesSurface(originalSurface,surfaceOf(gnd))) {
		++failedQuality;continue;
	}""",
        """const bool walkOk=originalWalkable>0 && finalWalkable*100>=originalWalkable*90;
	const auto repairedSurface=surfaceOf(gnd);
	const bool surfaceOk=hro_structure::preservesSurface(originalSurface,repairedSurface) &&
		hro_structure::noNewDetached(originalSurface,repairedSurface);
	if(!walkOk || !surfaceOk) {
		if(!walkOk)++failedWalk;
		if(!surfaceOk)++failedSurface;
		++failedQuality;continue;
	}""")
replace("""if(!hro_topology::acceptable(originalTopology,gatTopology(gat)) ||
		an.visibleWalk*100ULL<bn.visibleWalk*95ULL || an.noGround.total>bn.noGround.total ||
		an.steep.total>bn.steep.total+(std::max)(std::size_t(8),bn.visibleWalk/100)) {
		++failedQuality;continue;
	}""",
        """const bool topologyOk=hro_topology::acceptable(originalTopology,gatTopology(gat));
	const bool visibleOk=an.visibleWalk*100ULL>=bn.visibleWalk*95ULL;
	const bool voidOk=an.noGround.total<=bn.noGround.total;
	const bool steepOk=an.steep.total<=bn.steep.total+(std::max)(std::size_t(8),bn.visibleWalk/100);
	if(!topologyOk || !visibleOk || !voidOk || !steepOk) {
		if(!topologyOk)++failedTopology;
		if(!visibleOk)++failedVisible;
		if(!voidOk)++failedVoid;
		if(!steepOk)++failedSteep;
		++failedQuality;continue;
	}""")
replace('std::to_string(progressive.best)+"%.");',
        """std::to_string(progressive.best)+"%. "+
			(i18n::spanish?"Calidad (rechazos): suelo ":"Quality (rejections): surface ")+std::to_string(failedSurface)+
			(i18n::spanish?", pasos ":", walkable ")+std::to_string(failedWalk)+
			(i18n::spanish?", topologia ":", topology ")+std::to_string(failedTopology)+
			(i18n::spanish?", suelo transitable ":", visible walk ")+std::to_string(failedVisible)+
			(i18n::spanish?", vacio ":", void ")+std::to_string(failedVoid)+
			(i18n::spanish?", desniveles ":", steep ")+std::to_string(failedSteep)+
			(i18n::spanish?". Suelo rechazado en busqueda: ":". Surface rejected during search: ")+
			std::to_string(surfaceRejected)+".");""")
# Restore BLACK.BMP backing only for source maps that had a completely
# tiled top surface and significant black texture coverage. Apply after
# candidate repair, before final validation. Only new blocked backing cells
# may receive heights; close missing black-to-black wall faces at new joins.
# Never modify GAT, existing heights, existing wall faces or source data.
replace("const auto finalReport = hro_validation::validate(remade);",
        """int backingTile=-1;
	std::size_t sourceTiled=0,sourceBlack=0;
	std::vector<float> sourceBackingHeights;
	for(int y=0;y<sourceGnd->height;++y)for(int x=0;x<sourceGnd->width;++x) {
		const int i=sourceGnd->cubes[x][y]->tileUp;
		if(!hro_validation::validTile(sourceGnd,i))continue;
		const auto t=sourceGnd->tiles[i]->textureIndex;
		if(t<0||std::size_t(t)>=sourceGnd->textures.size()||!sourceGnd->textures[t])continue;
		++sourceTiled;
		if(hro_terrain::blackTexture(sourceGnd->textures[t]->file)) {
			++sourceBlack;
			if(x==0||y==0||x+1==sourceGnd->width||y+1==sourceGnd->height) {
				auto c=sourceGnd->cubes[x][y];
				for(int k=0;k<4;++k)if(std::isfinite(c->heights[k]))sourceBackingHeights.push_back(c->heights[k]);
			}
		}
	}
	std::size_t restoredBacking=0,blackSeamsClosed=0;
	const float backingDepth=hro_terrain::backgroundDepth(sourceBackingHeights);
	if(hro_terrain::paintedBackground(std::size_t(sourceGnd->width)*sourceGnd->height,sourceTiled,sourceBlack)) {
		// Choose a valid black top face already present in the cloned map,
		// rather than assuming texture or lightmap indices are identical.
		for(int y=0;y<gnd->height&&backingTile<0;++y)for(int x=0;x<gnd->width;++x) {
			const int i=gnd->cubes[x][y]->tileUp;
			if(!hro_validation::validTile(gnd,i))continue;
			const auto t=gnd->tiles[i]->textureIndex;
			if(t<0||std::size_t(t)>=gnd->textures.size()||!gnd->textures[t])continue;
			if(hro_terrain::blackTexture(gnd->textures[t]->file)){backingTile=i;break;}
		}
		if(backingTile>=0) {
			std::vector<hro_terrain::BackingCell> backing(std::size_t(gnd->width)*gnd->height);
			for(int y=0;y<gnd->height;++y)for(int x=0;x<gnd->width;++x) {
				auto c=gnd->cubes[x][y];auto& b=backing[std::size_t(y)*gnd->width+x];
				b.top=c->tileUp!=-1;
				b.wall=c->tileSide!=-1||c->tileFront!=-1;
				for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)
					b.walk|=hro_validation::walkable(gat->cubes[x*2+dx][y*2+dy]->gatType);
			}
			const int gw=gnd->width,gh=gnd->height;
			std::vector<unsigned char> filled(backing.size(),0);
			for(int i:hro_terrain::backingCells(gw,gh,backing)) {
				auto c=gnd->cubes[i%gw][i/gw];
				c->tileUp=backingTile;
				// Do not change heights of a cell already carrying a wall.
				// Its existing geometry may be supporting an original model.
				if(!backing[i].wall&&!sourceBackingHeights.empty())
					for(int k=0;k<4;++k)c->heights[k]=backingDepth;
				filled[i]=1;
				++restoredBacking;
			}
			auto blackTop=[&](int x,int y) {
				const int t=gnd->cubes[x][y]->tileUp;
				if(!hro_validation::validTile(gnd,t))return false;
				const int ti=gnd->tiles[t]->textureIndex;
				return ti>=0&&std::size_t(ti)<gnd->textures.size()&&gnd->textures[ti]&&
					hro_terrain::blackTexture(gnd->textures[ti]->file);
			};
			// Close exposed black-only vertical faces after the permutation.
			// An existing wall is always kept, including original black walls.
			for(int y=0;y<gh;++y)for(int x=0;x<gw;++x) {
				const int i=y*gw+x;
				auto a=gnd->cubes[x][y];
				if(x+1<gw) {
					const int j=i+1;
					auto b=gnd->cubes[x+1][y];
					bool changed=filled[i]||filled[j];
					if((x+1)%blockSize==0) {
						const int l=best[(y/blockSize)*columns+x/blockSize];
						const int r=best[(y/blockSize)*columns+(x+1)/blockSize];
						changed=changed||r!=l+1||r/columns!=l/columns;
					}
					if(hro_terrain::backingGap(blackTop(x,y),blackTop(x+1,y),backing[i].walk,backing[j].walk,
						changed,a->tileSide!=-1,a->h2,a->h4,b->h1,b->h3)) {
						a->tileSide=backingTile;++blackSeamsClosed;
					}
				}
				if(y+1<gh) {
					const int j=i+gw;
					auto b=gnd->cubes[x][y+1];
					bool changed=filled[i]||filled[j];
					if((y+1)%blockSize==0) {
						const int t=best[(y/blockSize)*columns+x/blockSize];
						const int d=best[((y+1)/blockSize)*columns+x/blockSize];
						changed=changed||d!=t+columns;
					}
					if(hro_terrain::backingGap(blackTop(x,y),blackTop(x,y+1),backing[i].walk,backing[j].walk,
						changed,a->tileFront!=-1,a->h3,a->h4,b->h1,b->h2)) {
						a->tileFront=backingTile;++blackSeamsClosed;
					}
				}
			}
		}
	}
	const auto finalReport = hro_validation::validate(remade);""")
# Apply the same detached-floor gate to the final saved map.
replace("if (!hro_structure::preservesSurface(originalSurface,surfaceOf(gnd)) ||",
        """if (!hro_structure::preservesSurface(originalSurface,surfaceOf(gnd)) ||
		!hro_structure::noNewDetached(originalSurface,surfaceOf(gnd)) ||""")
# Report the actual achieved difference, not merely the requested intensity.
replace("\n\treturn true;\n}", """
	hroLastRemakeSummary=std::string(i18n::spanish?"Ultima remodelacion: ":"Last remake: ")+newName+
		(i18n::spanish?", diferencia real: ":", actual difference: ")+
		std::to_string(hro_remake::novelty(best,terrainWeights,columns))+"%."+
		(i18n::spanish?" Fondo negro restaurado: ":" Black backing restored: ")+std::to_string(restoredBacking)+"."+
		(i18n::spanish?" Uniones negras cerradas: ":" Black seams closed: ")+std::to_string(blackSeamsClosed)+"."+

		(hro_remake::novelty(best,terrainWeights,columns)<minimumNovelty?
			(i18n::spanish?" Modo conservador.":" Conservative mode."):"");
	return true;
}""")
s=prefix+s+suffix
replace('ImGui::Checkbox(i18n::spanish ? "Adaptar vias y decoracion###HroAdaptGroundModels" : "Adapt tracks and decoration###HroAdaptGroundModels", &hroAdaptGroundModels);',
        """ImGui::Checkbox(i18n::spanish ? "Permitir remodelacion conservadora###HroConservativeRemake" : "Allow conservative remake###HroConservativeRemake", &hroConservativeRemake);
	ImGui::TextWrapped("%s", i18n::spanish ?
		"Si no se alcanza la intensidad solicitada, permite una diferencia real de al menos 5%. La validacion del mapa no cambia." :
		"If the requested intensity cannot be reached, allow at least 5% actual difference. Map validation is unchanged.");
	if(!hroLastRemakeSummary.empty())ImGui::TextWrapped("%s",hroLastRemakeSummary.c_str());
	ImGui::Checkbox(i18n::spanish ? "Adaptar vias y decoracion###HroAdaptGroundModels" : "Adapt tracks and decoration###HroAdaptGroundModels", &hroAdaptGroundModels);""")
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
