"""v3.679 retry actual candidate geometry and preserve installation settings."""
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

# Local repairs may link through an intermediate region. Do not demand
# every region have a direct connection to the largest one.
a=s.index("bool connectWalkableRegions(Gnd* gnd, Gat* gat)")
b=s.index("bool pruneTinyWalkableRegions",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
section("\t\t\tstd::vector<unsigned char> targetBoundary", "\n\t\t\tif (bestDistance == std::numeric_limits<long long>::max())",
        """			std::vector<int> boundaryOwner(std::size_t(gat->width)*gat->height,-1);
			for(int ri=0;ri<(int)regions.size();++ri) {
				if(ri && (int)regions[ri].cells.size()<minimumUsefulRegion) continue;
				for(auto pos:regions[ri].boundary)
					boundaryOwner[std::size_t(pos.y)*gat->width+pos.x]=ri;
			}
			for(int ri=0;ri<(int)regions.size();++ri) {
				if(ri && (int)regions[ri].cells.size()<minimumUsefulRegion) continue;
				for(auto from:regions[ri].boundary) {
					for(int dy=-12;dy<=12;++dy) for(int dx=-12+std::abs(dy);dx<=12-std::abs(dy);++dx) {
						const int x=from.x+dx,y=from.y+dy;
						if(x<0 || y<0 || x>=gat->width-1 || y>=gat->height-1) continue;
						const int other=boundaryOwner[std::size_t(y)*gat->width+x];
						if(other<=ri) continue;
						glm::ivec2 to(x,y);
						const float heightDelta=averageGatHeight(from)-averageGatHeight(to);
						if(!hro_structure::shortConnection(dx,dy,heightDelta)) continue;
						const long long distance=(long long)dx*dx+(long long)dy*dy+
							(long long)(std::abs(heightDelta)*400.0f);
						if(distance<bestDistance){bestDistance=distance;mainCell=from;targetCell=to;}
					}
				}
			}
""")
s=prefix+s+suffix

a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
# A high pre-repair score is not a guarantee of success. Keep several
# candidates and try their real GND/GAT repair in a bounded transaction.
section("\tconst int finalists = std::min(24, (int)candidates.size());",
        "\t// Keep the source elevations of all regions.",
        """	const int finalists = std::min(24, (int)candidates.size());
	std::vector<int> eligible;
	for(int ci=0;ci<finalists;++ci) {
		const int connected=largestWalkableComponent(gat,candidates[ci].second,columns,rows,blockSize);
		if(originalLargest>0 && (long long)connected*100 >=
			(long long)originalLargest*hro_remake::minimumPreRepairConnectivity(strength))
			eligible.push_back(ci);
	}
	if(eligible.empty())
		return failRemake(i18n::tr("No safe layout preserved the source map navigation. Try another seed or a lower remake strength."));

""")
replace("\tauto oldGndCubes = gnd->cubes;",
        """	// Record mutable fields, not copies of owning pointers. The terrain
	// permutation is bijective, and the repair helpers change cube fields.
	const auto originalGndPointers=gnd->cubes;
	const auto originalGatPointers=gat->cubes;
	struct GndState { float heights[4]; int tiles[3]; };
	struct GatState { float heights[4]; int type; };
	std::vector<GndState> gndState;
	std::vector<GatState> gatState;
	gndState.reserve(std::size_t(gnd->width)*gnd->height);
	gatState.reserve(std::size_t(gat->width)*gat->height);
	for(const auto& col:originalGndPointers) for(auto c:col) {
		GndState state{};
		for(int k=0;k<4;++k)state.heights[k]=c->heights[k];
		for(int k=0;k<3;++k)state.tiles[k]=c->tileIds[k];
		gndState.push_back(state);
	}
	for(const auto& col:originalGatPointers) for(auto c:col) {
		GatState state{};
		for(int k=0;k<4;++k)state.heights[k]=c->heights[k];
		state.type=c->gatType;gatState.push_back(state);
	}
	auto restoreTerrain=[&]() {
		gnd->cubes=originalGndPointers;gat->cubes=originalGatPointers;
		std::size_t index=0;
		for(const auto& col:gnd->cubes) for(auto c:col) {
			const auto& state=gndState[index++];
			for(int k=0;k<4;++k)c->heights[k]=state.heights[k];
			for(int k=0;k<3;++k)c->tileIds[k]=state.tiles[k];
		}
		index=0;
		for(const auto& col:gat->cubes) for(auto c:col) {
			const auto& state=gatState[index++];
			for(int k=0;k<4;++k)c->heights[k]=state.heights[k];
			c->gatType=state.type;
		}
	};
	const int coveredWidth=columns*blockSize,coveredHeight=rows*blockSize;
	const auto repairDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
	int tried=0, failedConnections=0, failedQuality=0;
	bool terrainAccepted=false;
	for(int ci:eligible) {
		if(tried>=6 || (tried && std::chrono::steady_clock::now()>=repairDeadline)) break;
		if(tried)restoreTerrain();
		++tried;
		best=candidates[ci].second;
		auto oldGndCubes = gnd->cubes;""")
replace("\tconst int coveredWidth = columns * blockSize;\n\tconst int coveredHeight = rows * blockSize;",
        "\t// Covered dimensions are shared by all candidate trials.")
replace("""if (!connectWalkableRegions(gnd, gat))
		return failRemake(i18n::spanish ? "No se pudieron unir las regiones con conexiones locales seguras." :
			"Could not join regions with safe local connections.");
	if (!pruneTinyWalkableRegions(gnd, gat))
		return failRemake();""",
        """if (!connectWalkableRegions(gnd, gat) || !pruneTinyWalkableRegions(gnd, gat)) {
		++failedConnections;continue;
	}""")
replace("""if (originalWalkable <= 0 || finalWalkable * 100 < originalWalkable * 90)
		return failRemake(i18n::spanish ? "La reconstruccion perdio demasiado terreno transitable. Prueba otra semilla o menor intensidad." :
			"The remake lost too much walkable terrain. Try another seed or lower strength.");""",
        """if (originalWalkable <= 0 || finalWalkable * 100 < originalWalkable * 90 ||
		!hro_structure::preservesSurface(originalSurface,surfaceOf(gnd))) {
		++failedQuality;continue;
	}
	// Check navigation and geometry BEFORE moving any RSW objects. The
	// full validator is also run after the accepted candidate's relocation.
	const auto trialReport=hro_validation::validate(remade);
	const auto& bn=originalReport.navigation;const auto& an=trialReport.navigation;
	if(!hro_structure::retainsNavigation(bn.visibleWalk,an.visibleWalk,bn.regions,an.regions,bn.noGround.total,an.noGround.total) ||
		an.steep.total>bn.steep.total+(std::max)(std::size_t(8),bn.visibleWalk/100)) {
		++failedQuality;continue;
	}
	terrainAccepted=true;break;
	}
	if(!terrainAccepted) {
		restoreTerrain();
		return failRemake(std::string(i18n::spanish?"Ninguna reconstruccion supero la reparacion. Intentos: ":"No remake passed repair. Attempts: ")+
			std::to_string(tried)+(i18n::spanish?", conexiones fallidas: ":", failed connections: ")+std::to_string(failedConnections)+
			(i18n::spanish?", calidad insuficiente: ":", insufficient quality: ")+std::to_string(failedQuality)+".");
	}""")
s=prefix+s+suffix

# Ship the initial layout under a non-user filename; install it only
# when the user has no existing imgui.ini. Do not overwrite config.json.
replace("void BrowEdit::configBegin()\n{",
        """void BrowEdit::configBegin()
{
	std::error_code layoutError;
	if(!std::filesystem::exists("imgui.ini",layoutError) && !layoutError)
		std::filesystem::copy_file("imgui.default.ini","imgui.ini",std::filesystem::copy_options::none,layoutError);""")
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
