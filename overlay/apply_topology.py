"""v3.680 preserve source GAT topology and model-supported routes."""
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

s='#include "HroTopologyCore.h"\n'+s
# The seam repair must not close an already passable lane merely because
# its opposite cell is blocked. Only a genuinely new unsafe crossing
# between two passable cells requires blocking both.
replace("""auto closeGatPair = [](Gat::Cube* first, Gat::Cube* second) {
			first->gatType = 1;
			second->gatType = 1;
		};""",
        """auto closeGatPair = [](Gat::Cube* first, Gat::Cube* second) {
			if(hro_topology::closeBoth(hro_validation::walkable(first->gatType),hro_validation::walkable(second->gatType))) {
				first->gatType = 1;
				second->gatType = 1;
			}
		};""")
# Use all passable types when evaluating actual GAT connectivity.
a=s.index("int largestWalkableComponent(")
b=s.index("\n\tlong long blockSeamMismatch",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
replace("gat->cubes[source.x][source.y]->gatType != 0","!hro_validation::walkable(gat->cubes[source.x][source.y]->gatType)")
replace("gat->cubes[nextSource.x][nextSource.y]->gatType != 0","!hro_validation::walkable(gat->cubes[nextSource.x][nextSource.y]->gatType)")
s=prefix+s+suffix

a=s.index("void repairBlockSeams(")
b=s.index("\n\tstd::vector<WalkableRegion> findWalkableRegions",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
# Restrict substitutions to the seam function (the later helper definitions
# in this range do not use these variable names).
for old,new in [
("gat->cubes[gatLeftX][y * 2 + sub]->gatType == 0","hro_validation::walkable(gat->cubes[gatLeftX][y * 2 + sub]->gatType)"),
("gat->cubes[gatRightX][y * 2 + sub]->gatType == 0","hro_validation::walkable(gat->cubes[gatRightX][y * 2 + sub]->gatType)"),
("gatLeft->gatType != 0 || gatRight->gatType != 0","!hro_validation::walkable(gatLeft->gatType) || !hro_validation::walkable(gatRight->gatType)"),
("gat->cubes[x * 2 + sub][gatTopY]->gatType == 0","hro_validation::walkable(gat->cubes[x * 2 + sub][gatTopY]->gatType)"),
("gat->cubes[x * 2 + sub][gatBottomY]->gatType == 0","hro_validation::walkable(gat->cubes[x * 2 + sub][gatBottomY]->gatType)"),
("gatTop->gatType != 0 || gatBottom->gatType != 0","!hro_validation::walkable(gatTop->gatType) || !hro_validation::walkable(gatBottom->gatType)")]:
    replace(old,new)
s=prefix+s+suffix

replace("std::vector<WalkableRegion> findWalkableRegions(Gnd* gnd, Gat* gat)",
        """hro_topology::Stats gatTopology(Gat* gat) {
		std::vector<unsigned char> mask(std::size_t(gat->width)*gat->height,0);
		for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x)
			mask[std::size_t(y)*gat->width+x]=hro_validation::walkable(gat->cubes[x][y]->gatType);
		return hro_topology::scan(gat->width,gat->height,mask);
	}

	std::vector<WalkableRegion> findWalkableRegions(Gnd* gnd, Gat* gat)""")
replace("return gat->cubes[x][y]->gatType == 0 && gnd->cubes[x / 2][y / 2]->tileUp != -1;\n\t\t};",
        """return x<gat->width-1 && y<gat->height-1 && hro_validation::walkable(gat->cubes[x][y]->gatType);
		};""")
replace("bool connectWalkableRegions(Gnd* gnd, Gat* gat)",
        "bool connectWalkableRegions(Gnd* gnd, Gat* gat, const hro_topology::Stats& original)")
replace("auto regions = findWalkableRegions(gnd, gat);\n\t\t\tif (regions.empty()) return false;",
        """if(hro_topology::connectivity(original,gatTopology(gat))) return true;
			auto regions = findWalkableRegions(gnd, gat);
			if (regions.empty()) return false;""")
replace("if (targetRegion == -1) return true;",
        "if (targetRegion == -1) return hro_topology::connectivity(original,gatTopology(gat));")
replace("for(auto from:regions[ri].boundary) {",
        """for(auto from:regions[ri].boundary) {
					if(gnd->cubes[from.x/2][from.y/2]->tileUp==-1) continue;""")
replace("if(other<=ri) continue;",
        "if(other<=ri || gnd->cubes[x/2][y/2]->tileUp==-1) continue;")
replace("if (gatCube->gatType == 0 && gnd->cubes[gx / 2][gy / 2]->tileUp != -1) continue;",
        "if (hro_validation::walkable(gatCube->gatType)) continue;")
replace("\t\treturn false;\n\t}\n\n\t// Tiny navigable islands",
        "\t\treturn hro_topology::connectivity(original,gatTopology(gat));\n\t}\n\n\t// Tiny navigable islands")

a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
replace("const auto originalSurface = surfaceOf(sourceGnd);",
        "const auto originalSurface = surfaceOf(sourceGnd);\n\tconst auto originalTopology=gatTopology(sourceGat);")
# A block with a GAT bridge but no top texture is NOT empty padding.
replace("terrainWeights[block] = terrainCells;",
        """if(!terrainCells) {
			for(int x=0;x<blockSize*2 && !terrainCells;++x)
				for(int y=0;y<blockSize*2 && !terrainCells;++y)
					if(hro_validation::walkable(gat->cubes[startX*2+x][startY*2+y]->gatType))
						terrainCells=1;
		}
		terrainWeights[block] = terrainCells;""")
# Preserve original bridge seams even if the RSM renderer cache is missing.
replace("const bool hard=protectedSeams.count({first,second})!=0;",
        """bool bridgeSeam=false;
		const int bx=(first%columns)*blockSize*2,by=(first/columns)*blockSize*2;
		for(int k=0;k<blockSize*2;++k) {
			const int x=bx+(horizontal?blockSize*2-1:k),y=by+(horizontal?k:blockSize*2-1);
			const int nx=x+(horizontal?1:0),ny=y+(horizontal?0:1);
			if(hro_validation::walkable(gat->cubes[x][y]->gatType) &&
				hro_validation::walkable(gat->cubes[nx][ny]->gatType) &&
				(gnd->cubes[x/2][y/2]->tileUp==-1 || gnd->cubes[nx/2][ny/2]->tileUp==-1))
				bridgeSeam=true;
		}
		const bool hard=bridgeSeam || protectedSeams.count({first,second})!=0;""")
replace("if (!connectWalkableRegions(gnd, gat) || !pruneTinyWalkableRegions(gnd, gat)) {",
        "if (!connectWalkableRegions(gnd, gat, originalTopology)) {")
# Do not erase preexisting GAT bridge cells. No new unsupported GAT is
# introduced by this change: the existing void-count comparison remains.
replace("""for (int y = 0; y < gat->height; ++y)
		for (int x = 0; x < gat->width; ++x)
			if (gnd->cubes[x / 2][y / 2]->tileUp == -1)
				gat->cubes[x][y]->gatType = 1;""",
        "// Preserve source GAT over model-supported gaps. The final validator rejects increases.")
replace("if(!hro_structure::retainsNavigation(bn.visibleWalk,an.visibleWalk,bn.regions,an.regions,bn.noGround.total,an.noGround.total) ||",
        """if(!hro_topology::acceptable(originalTopology,gatTopology(gat)) ||
		an.visibleWalk*100ULL<bn.visibleWalk*95ULL || an.noGround.total>bn.noGround.total ||""")
replace("""!hro_structure::retainsNavigation(beforeNav.visibleWalk,afterNav.visibleWalk,
			beforeNav.regions,afterNav.regions,beforeNav.noGround.total,afterNav.noGround.total))""",
        """!hro_topology::acceptable(originalTopology,gatTopology(gat)) ||
		afterNav.visibleWalk*100ULL<beforeNav.visibleWalk*95ULL ||
		afterNav.noGround.total>beforeNav.noGround.total)""")
# Ensure the seed message correctly describes the bounded search.
replace('ImGui::TextDisabled(i18n::tr("The same seed and settings always generate the same map."));',
        'ImGui::TextDisabled("%s", i18n::spanish ? "La semilla reproduce la busqueda dentro de sus limites." : "The seed reproduces the search within its limits.");') if 'ImGui::TextDisabled(i18n::tr("The same seed and settings always generate the same map."));' in s else None
s=prefix+s+suffix
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
