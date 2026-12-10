"""v3.675 architectural seam protection and quality gates.
Runs after apply_remake.py (v3.674). Each edit must match exactly once.
"""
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

s='#include "HroStructureCore.h"\n#include "HroMapValidation.h"\n#include <browedit/components/RsmRenderer.h>\n'+s

# Restrict the old corridor builder to small local repairs, rather than
# painting arbitrary bridges over cliffs or through distant structures.
a=s.index("bool connectWalkableRegions(Gnd* gnd, Gat* gat)")
b=s.index("bool pruneTinyWalkableRegions",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
replace("const int minimumUsefulRegion = 16;", "const int minimumUsefulRegion = 4;")
replace("""const long long spatialDistance = (long long)delta.x * delta.x + (long long)delta.y * delta.y;""",
        """const float heightDelta = averageGatHeight(regions[0].boundary[a]) -
						averageGatHeight(regions[targetRegion].boundary[b]);
					if (!hro_structure::shortConnection(delta.x, delta.y, heightDelta)) continue;
					const long long spatialDistance = (long long)delta.x * delta.x + (long long)delta.y * delta.y;""")
replace("const float startHeight = averageGatHeight(mainCell);",
        """if (bestDistance == std::numeric_limits<long long>::max()) return false;
			const float startHeight = averageGatHeight(mainCell);""")
# Do not flatten existing playable cells; the repair can reuse them as
# endpoints, but their terrain and collision elevations remain original.
replace("""auto gatCube = gat->cubes[gx][gy];
						gatCube->gatType = 0;""",
        """auto gatCube = gat->cubes[gx][gy];
						if (gatCube->gatType == 0 && gnd->cubes[gx / 2][gy / 2]->tileUp != -1) continue;
						gatCube->gatType = 0;""")
replace("""cube->h1 = cube->h2 = cube->h3 = cube->h4 = height;
						if (cube->tileUp == -1) cube->tileUp = fallbackTile;""",
        """if (cube->tileUp == -1) {
							cube->h1 = cube->h2 = cube->h3 = cube->h4 = height;
							cube->tileUp = fallbackTile;
						}""")
s=prefix+s+suffix

a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]

replace("const std::string relativeName =",
        """// Validate the real source before touching output files.
	const auto originalReport = hro_validation::validate(source);
	auto surfaceOf = [](Gnd* grid) {
		std::vector<unsigned char> mask(std::size_t(grid->width)*grid->height, 0);
		for (int y=0;y<grid->height;++y)
			for (int x=0;x<grid->width;++x)
				mask[std::size_t(y)*grid->width+x] = grid->cubes[x][y]->tileUp != -1;
		return hro_structure::surface(grid->width,grid->height,mask);
	};
	if (!hro_validation::complete(sourceGnd) || !hro_validation::complete(sourceGat) ||
		originalReport.navigation.visibleWalk == 0) {
		windowData.remakeStatus = i18n::spanish ? "El mapa original no tiene una rejilla valida y transitable." : "Source map has no valid walkable grid.";
		return false;
	}
	const auto originalSurface = surfaceOf(sourceGnd);

	const std::string relativeName =""")

replace("bool expandedDenseMap = false;",
        """bool expandedDenseMap = false;
	int sourcePadX = 0, sourcePadY = 0;""")
replace("const int padBottom = dense ? blockSize * 3 : 0;",
        """const int padBottom = dense ? blockSize * 3 : 0;
			sourcePadX = padLeft; sourcePadY = padBottom;""")
# Establish model-protected seams in source coordinates, including padding.
# Use already-rendered model meshes (no file-name guessing). The conservative
# footprint is limited to long models that could represent rails, bridges,
# building edges, etc. A missing render cache is not treated as proof.
replace("std::vector<std::vector<int>> regions;",
        """std::set<std::pair<int,int>> protectedSeams;
	auto protect = [&](int a, int b) {
		if (a>=0 && b>=0 && a<blockCount && b<blockCount &&
			isTerrainBlock[a] && isTerrainBlock[b])
			protectedSeams.emplace((std::min)(a,b),(std::max)(a,b));
	};
	source->rootNode->traverse([&](Node* node) {
		auto model = node->getComponent<RswModel>();
		auto mesh = node->getComponent<Rsm>();
		auto renderer = node->getComponent<RsmRenderer>();
		auto collider = node->getComponent<RswModelCollider>();
		if (!model || !mesh || !renderer || !collider || !renderer->matrixCached ||
			!mesh->rootMesh || renderer->renderInfo.size() != std::size_t(mesh->meshCount)) return;
		auto verts = collider->getAllVerticesWorldSpace();
		if (verts.empty()) return;
		float minX=std::numeric_limits<float>::max(), minY=minX, maxX=-minX, maxY=-minX;
		for (const auto& v:verts) {
			if (!std::isfinite(v.x) || !std::isfinite(v.z)) return;
			const float x=v.x/10.0f+sourcePadX;
			const float y=sourceGnd->height+1.0f-v.z/10.0f+sourcePadY;
			minX=(std::min)(minX,x); maxX=(std::max)(maxX,x);
			minY=(std::min)(minY,y); maxY=(std::max)(maxY,y);
		}
		const float spanX=maxX-minX, spanY=maxY-minY;
		if ((std::max)(spanX,spanY)<3.0f || spanX>sourceGnd->width*0.5f ||
			spanY>sourceGnd->height*0.5f) return;
		// Include a small tolerance for neighbouring pieces of the same track.
		const int x0=(std::max)(0,int(std::floor((minX-0.3f)/blockSize)));
		const int y0=(std::max)(0,int(std::floor((minY-0.3f)/blockSize)));
		const int x1=(std::min)(columns-1,int(std::floor((maxX+0.3f)/blockSize)));
		const int y1=(std::min)(rows-1,int(std::floor((maxY+0.3f)/blockSize)));
		for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
			const int i=y*columns+x;
			if(x<x1) protect(i,i+1);
			if(y<y1) protect(i,i+columns);
		}
	});
	// Wide, uninterrupted, approximately level terrain is a structural seam
	// even when collision data alone would suggest separate regions.
	auto continuousSeam = [&](int first, bool horizontal) {
		std::vector<unsigned char> run(blockSize,0);
		const int bx=(first%columns)*blockSize, by=(first/columns)*blockSize;
		for(int k=0;k<blockSize;++k) {
			const int x=bx+(horizontal?blockSize-1:k);
			const int y=by+(horizontal?k:blockSize-1);
			auto a=gnd->cubes[x][y];
			auto b=gnd->cubes[x+(horizontal?1:0)][y+(horizontal?0:1)];
			if(a->tileUp==-1 || b->tileUp==-1) continue;
			if(horizontal)
				run[k]=hro_structure::compatibleCut(a->h2,a->h4,b->h1,b->h3,a->tileSide!=-1);
			else
				run[k]=hro_structure::compatibleCut(a->h3,a->h4,b->h1,b->h2,a->tileFront!=-1);
		}
		return hro_structure::longestRun(run);
	};
	auto mustJoin = [&](int first,int second,bool horizontal,int threshold) {
		return protectedSeams.count({first,second}) != 0 ||
			seamOpenings(first,second,horizontal)>=threshold ||
			continuousSeam(first,horizontal)*2>=threshold;
	};
	std::vector<std::vector<int>> regions;""")
replace("seamOpenings(block, block + 1, true) >= strongSeam",
        "mustJoin(block, block + 1, true, strongSeam)")
replace("seamOpenings(block, block + columns, false) >= strongSeam",
        "mustJoin(block, block + columns, false, strongSeam)")

# A region is not considered attached solely because two padded blocks touch.
# Demand visible ground contact and for a traversable region an opening
# compatible with its neighbour. Model-only/decoration regions can attach
# by surface contact without opening new navigation.
replace("bool placementFailed = false;","bool placementFailed = false;\n\t\tint placedRegions = 0;")
replace("int minX = columns, minY = rows, maxX = 0, maxY = 0;",
        """bool regionWalkable = false;
			for(int sourceBlock:region) for(const auto& side:edge[sourceBlock])
				for(auto v:side) if(v) regionWalkable=true;
			int minX = columns, minY = rows, maxX = 0, maxY = 0;""")
replace("bool valid = true; int contacts = 0; long long openingsScore = 0;",
        "bool valid = true; int contacts = 0, surfaceContacts = 0, openMatches = 0; long long openingsScore = 0;")
replace("++contacts;\n\t\t\t\t\t\t\topeningsScore += hro_remake::edgeScore(edge[source][side], edge[candidate[neighbour]][otherSide]);",
        """++contacts;
							const int other=candidate[neighbour];
							for(int k=0;k<blockSize;++k) {
								auto border=[&](int block,int face) {
									const int x=(block%columns)*blockSize+(face==0?0:face==1?blockSize-1:k);
									const int y=(block/columns)*blockSize+(face==2?0:face==3?blockSize-1:k);
									return gnd->cubes[x][y]->tileUp!=-1;
								};
								if(border(source,side) && border(other,otherSide)) ++surfaceContacts;
							}
							for(int k=0;k<blockSize*2;++k)
								if(edge[source][side][k] && edge[other][otherSide][k]) ++openMatches;
							openingsScore += hro_remake::edgeScore(edge[source][side], edge[other][otherSide]);""")
replace("if (!valid) continue;\n\t\t\t\t\tconst int centerX",
        """if (!valid || (placedRegions && (surfaceContacts<2 || (regionWalkable && openMatches==0)))) continue;
					const int centerX""")
replace("score += openingsScore;","score += openingsScore - surfaceContacts*5000LL;")
replace("occupied[destination] = 1;\n\t\t\t}\n\t\t}",
        "occupied[destination] = 1;\n\t\t\t}\n\t\t\t++placedRegions;\n\t\t}")

# Do not fill all enclosed cavities: pits and mine voids may be intentional.
replace("\tfillEnclosedAssemblyVoids(gnd, gat, blockSize, coveredWidth, coveredHeight);",
        "\t// Large enclosed voids are intentional terrain until explicitly proven otherwise.")
replace("if (!connectWalkableRegions(gnd, gat))\n\t\treturn failRemake();",
        """if (!connectWalkableRegions(gnd, gat))
		return failRemake(i18n::spanish ? "No se pudieron unir las regiones con conexiones locales seguras." :
			"Could not join regions with safe local connections.");""")
# Fix model ownership: GND::getPos includes a +10 world-Z offset.
replace("const int cellY = (int)std::floor(gnd->height - worldZ / 10.0f);",
        "const int cellY = (int)std::floor(gnd->height + 1.0f - worldZ / 10.0f);")
replace("object->position.z += ((destination / columns) - (sourceBlock / columns)) * blockSize * 10.0f;",
        """object->position.z += ((destination / columns) - (sourceBlock / columns)) * blockSize * 10.0f;
		if(auto renderer=node->getComponent<RsmRenderer>()) renderer->setDirty();""")
# Evaluate final terrain and navigation with the same core as the menu validator.
replace("\tgnd->recalculateNormals();",
        """const auto finalReport = hro_validation::validate(remade);
	const auto& beforeNav=originalReport.navigation;
	const auto& afterNav=finalReport.navigation;
	if (!hro_structure::preservesSurface(originalSurface,surfaceOf(gnd)) ||
		!hro_structure::retainsNavigation(beforeNav.visibleWalk,afterNav.visibleWalk,
			beforeNav.regions,afterNav.regions,beforeNav.noGround.total,afterNav.noGround.total))
		return failRemake(i18n::spanish ? "La validacion final detecto terreno fragmentado o perdida de navegacion." :
			"Final validation detected fragmented terrain or lost navigation.");
	// Do not introduce new hard structural errors or a large increase in
	// suspicious steep GAT steps compared with the reference map.
	for(const auto& issue:finalReport.issues) if(issue.error) {
		std::size_t prior=0;
		for(const auto& old:originalReport.issues)
			if(old.error && std::string(old.en)==issue.en) prior=old.count.total;
		if(issue.count.total>prior)
			return failRemake(i18n::spanish ? "La reconstruccion introdujo errores estructurales." : "Remake introduced structural errors.");
	}
	if(afterNav.steep.total>beforeNav.steep.total+(std::max)(std::size_t(8),beforeNav.visibleWalk/100))
		return failRemake(i18n::spanish ? "La reconstruccion introdujo demasiados desniveles." : "Remake introduced too many steep steps.");

	gnd->recalculateNormals();""")
replace("activeMapView = &mapViews.back();",
        "activeMapView = &mapViews.back();\n\twindowData.heightEdit.windowVisible = false;")
s=prefix+s+suffix
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
