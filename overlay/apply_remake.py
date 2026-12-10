"""Apply the v3.674 remake changes to the historical, already patched source.
All anchors must be unique; latin-1 roundtrip preserves upstream source bytes.
"""
from pathlib import Path
import re
p=Path("source/browedit/BrowEdit.cpp")
raw=p.read_bytes()
crlf=b"\r\n" in raw
s=raw.decode("latin-1").replace("\r\n","\n")

def replace(old,new):
    global s
    if s.count(old)!=1:
        raise RuntimeError(f"Expected one anchor, found {s.count(old)}: {old[:100]!r}")
    s=s.replace(old,new,1)

def section(start,end,new):
    global s
    if s.count(start)!=1: raise RuntimeError(f"Bad start: {start}")
    a=s.index(start)
    b=s.index(end,a)
    s=s[:a]+new+s[b:]

# Include after the original includes; do not modify any historical patch.
s='#include "HroRemakeCore.h"\n#include <set>\n'+s
# Restrict all substitutions to the remake function.
a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]

# Always align the full map footprint; formerly the remainder was erased.
replace("const int oldColumns = std::max(1, gnd->width / blockSize);",
        "const int oldColumns = (gnd->width + blockSize - 1) / blockSize;")
replace("const int oldRows = std::max(1, gnd->height / blockSize);",
        "const int oldRows = (gnd->height + blockSize - 1) / blockSize;")
replace("for (int x = 0; x < blockSize && !occupied; ++x)\n\t\t\t\t\tfor (int y = 0; y < blockSize && !occupied; ++y)",
        "for (int x = 0; x < blockSize && blockX * blockSize + x < gnd->width && !occupied; ++x)\n\t\t\t\t\tfor (int y = 0; y < blockSize && blockY * blockSize + y < gnd->height && !occupied; ++y)")
replace("if (coarseBlocks > 0 && occupiedBlocks * 100 >= coarseBlocks * 70)",
        "const bool dense = coarseBlocks > 0 && occupiedBlocks * 100 >= coarseBlocks * 70;\n\t\tif (dense || gnd->width % blockSize || gnd->height % blockSize)")
replace("const int densePadding = blockSize * 6;","const int densePadding = dense ? blockSize * 6 : 0;")
replace("const int padLeft = (newWidth - oldWidth) / 2;\n\t\t\tconst int padBottom = (newHeight - oldHeight) / 2;",
        "const int padLeft = dense ? blockSize * 3 : 0;\n\t\t\tconst int padBottom = dense ? blockSize * 3 : 0;")
replace("expandedDenseMap = true;","expandedDenseMap = dense;")
replace("std::vector<int> terrainBlocks;","std::vector<int> terrainBlocks;\n\tstd::vector<int> terrainWeights(blockCount, 0);")
replace("if (terrainCells >= minimumTerrainCells) terrainBlocks.push_back(block);",
        "terrainWeights[block] = terrainCells;\n\t\tif (terrainCells >= minimumTerrainCells) terrainBlocks.push_back(block);")
replace("strength = std::max(10, std::min(strength, 100));",
        """strength = std::max(10, std::min(strength, 100));
\tconst int minimumNovelty = hro_remake::minimumNovelty(strength);
\tstd::set<std::vector<int>> uniqueLayouts;
\tint bestNovelty = 0;
\tlong long originalWalkable = 0;
\tfor (int y = 0; y < gat->height; ++y)
\t\tfor (int x = 0; x < gat->width; ++x)
\t\t\tif (gat->cubes[x][y]->gatType == 0 && gnd->cubes[x / 2][y / 2]->tileUp != -1) ++originalWalkable;
\t// Edge signatures in source orientation: left, right, top, bottom.
\tstd::vector<std::vector<std::vector<unsigned char>>> edge(blockCount,
\t\tstd::vector<std::vector<unsigned char>>(4, std::vector<unsigned char>(blockSize * 2, 0)));
\tfor (int block : terrainBlocks)
\t\tfor (int i = 0; i < blockSize * 2; ++i)
\t\t{
\t\t\tconst int x = (block % columns) * blockSize * 2;
\t\t\tconst int y = (block / columns) * blockSize * 2;
\t\t\tauto open = [&](int gx, int gy) {
\t\t\t\treturn gat->cubes[gx][gy]->gatType == 0 && gnd->cubes[gx / 2][gy / 2]->tileUp != -1;
\t\t\t};
\t\t\tedge[block][0][i] = open(x, y+i);
\t\t\tedge[block][1][i] = open(x+blockSize*2-1, y+i);
\t\t\tedge[block][2][i] = open(x+i, y);
\t\t\tedge[block][3][i] = open(x+i, y+blockSize*2-1);
\t\t}""")
# Reorder the region list on alternating attempts without splitting regions.
replace("for (const auto& region : regions)\n\t\t{\n\t\t\tint minX",
        """auto placementOrder = regions;
\t\tif (attempt % 3 != 0 && placementOrder.size() > 2)
\t\t\tstd::shuffle(placementOrder.begin() + 1, placementOrder.end(), random);
\t\tfor (const auto& region : placementOrder)
\t\t{
\t\t\tint minX""")
replace("bool valid = true; int contacts = 0;",
        "bool valid = true; int contacts = 0; long long openingsScore = 0;")
replace("""if (x > 0) contacts += occupied[destination - 1];
\t\t\t\t\t\tif (x + 1 < columns) contacts += occupied[destination + 1];
\t\t\t\t\t\tif (y > 0) contacts += occupied[destination - columns];
\t\t\t\t\t\tif (y + 1 < rows) contacts += occupied[destination + columns];""",
        """auto contact = [&](int neighbour, int side, int otherSide) {
\t\t\t\t\t\t\tif (!occupied[neighbour]) return;
\t\t\t\t\t\t\t++contacts;
\t\t\t\t\t\t\topeningsScore += hro_remake::edgeScore(edge[source][side], edge[candidate[neighbour]][otherSide]);
\t\t\t\t\t\t};
\t\t\t\t\t\tif (x > 0) contact(destination - 1, 0, 1);
\t\t\t\t\t\tif (x + 1 < columns) contact(destination + 1, 1, 0);
\t\t\t\t\t\tif (y > 0) contact(destination - columns, 2, 3);
\t\t\t\t\t\tif (y + 1 < rows) contact(destination + columns, 3, 2);""")
replace("""score -= contacts * 250000LL;
\t\t\t\t\tif (offsetX == 0 && offsetY == 0) score += 1000000LL;""",
        """score -= contacts * 25000LL;
\t\t\t\t\tscore += openingsScore;
\t\t\t\t\t// Randomized yet reproducible exploration; avoid selecting the
\t\t\t\t\t// same few offsets in every attempt.
\t\t\t\t\tscore += (random() % (10000 + strength * 1000));""")
replace("const int choiceRange = std::max(1, std::min((int)placements.size(), 1 + strength / 25));",
        "const int choiceRange = std::max(1, std::min((int)placements.size(), 4 + strength / 5));")
# Keep the real diversity filter before expensive connectivity checks.
replace("if (candidate == identity) continue;",
        """const int novelty = hro_remake::novelty(candidate, terrainWeights, columns);
\t\tbestNovelty = std::max(bestNovelty, novelty);
\t\tif (novelty < minimumNovelty) continue;
\t\tif (!uniqueLayouts.insert(hro_remake::terrainKey(candidate, terrainWeights)).second) continue;""")
# Remove the single-small-region fallback entirely: it defeats novelty.
section("\t// Guaranteed conservative fallback:", "\tstd::sort(candidates.begin(), candidates.end()",
        """\tif (candidates.empty())
\t\treturn failRemake((i18n::spanish ? "No se encontro una distribucion suficientemente distinta. Diferencia maxima: " :
\t\t\t"No sufficiently different layout found. Maximum difference: ") + std::to_string(bestNovelty) +
\t\t\t"%. " + (i18n::spanish ? "Prueba otra semilla, un bloque menor o menor intensidad." : "Try another seed, smaller blocks or lower strength."));
""")
replace("const int finalists = std::min(64, (int)candidates.size());",
        "const int finalists = std::min(128, (int)candidates.size());")
replace("if (originalLargest <= 0 || connected * 100 >= originalLargest * 92)",
        "if (originalLargest > 0 && (long long)connected * 100 >= (long long)originalLargest * hro_remake::minimumPreRepairConnectivity(strength))")
# Preserve original absolute levels; only the new seam repair may modify height.
section("\t// Blocks taken from different parts of the source map", "\tauto oldGndCubes = gnd->cubes;",
        """\t// Keep the source elevations of all regions. Independent normalization
\t// created artificial cliffs even between regions that retained adjacency.
\t// Newly adjacent edges are adjusted by the existing seam repair.
\tstd::vector<float> blockHeightOffsets(blockCount, 0.0f);

""")
# Retain a meaningful portion of the source navigation after repair, before
# publishing the result; old failure path restores the previous output.
replace("\tstd::vector<int> destinationOfSource(blockCount);",
        """\tlong long finalWalkable = 0;
\tfor (int y = 0; y < gat->height; ++y)
\t\tfor (int x = 0; x < gat->width; ++x)
\t\t\tif (gat->cubes[x][y]->gatType == 0 && gnd->cubes[x / 2][y / 2]->tileUp != -1) ++finalWalkable;
\tif (originalWalkable <= 0 || finalWalkable * 100 < originalWalkable * 90)
\t\treturn failRemake(i18n::spanish ? "La reconstruccion perdio demasiado terreno transitable. Prueba otra semilla o menor intensidad." :
\t\t\t"The remake lost too much walkable terrain. Try another seed or lower strength.");

\tstd::vector<int> destinationOfSource(blockCount);""")
# Never allow the currently opened source file to become the overwrite target.
replace("const std::string basePath = config.ropath",
        """if (util::toLower(source->name) == util::toLower(relativeName))
\t{
\t\twindowData.remakeStatus = i18n::spanish ? "El mapa de salida no puede ser el original." : "Output map must not be the source.";
\t\treturn false;
\t}
\tconst std::string basePath = config.ropath""")
# Avoid relying on a utility whose name/encoding differs across BrowEdit builds.
replace("if (util::toLower(source->name) == util::toLower(relativeName))",
        """auto normalizedName = [](std::string value) {
\t\tfor (auto& ch : value) {
\t\t\tif (ch == '/') ch = '\\\\';
\t\t\tif (ch >= 'A' && ch <= 'Z') ch = char(ch - 'A' + 'a');
\t\t}
\t\treturn value;
\t};
\tif (normalizedName(source->name) == normalizedName(relativeName))""")
s=prefix+s+suffix
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
