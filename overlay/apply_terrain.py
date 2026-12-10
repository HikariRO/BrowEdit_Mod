"""v3.681: distinguish painted black void, rank by connectivity, repair safe seams."""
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

# Declare after GND definition: include directly to avoid depending on PCH.
s='#include "HroTerrainCore.h"\n#include <browedit/components/Gnd.h>\n'+s
replace("void repairBlockSeams(Gnd* gnd, Gat* gat,",
        """bool hroVisibleTile(Gnd* gnd, int i) {
		if(i<0 || std::size_t(i)>=gnd->tiles.size() || !gnd->tiles[i])return false;
		const int t=gnd->tiles[i]->textureIndex;
		return t>=0 && std::size_t(t)<gnd->textures.size() && gnd->textures[t] &&
			!hro_terrain::blackTexture(gnd->textures[t]->file);
	}

	bool hroVisibleFloor(Gnd* gnd,int x,int y) {
		return hroVisibleTile(gnd,gnd->cubes[x][y]->tileUp);
	}

	void repairBlockSeams(Gnd* gnd, Gat* gat,""")
replace("const bool connect = left->tileUp != -1 && right->tileUp != -1 && gatConnects;",
        """const bool connect = hroVisibleFloor(gnd,seamX-1,y) && hroVisibleFloor(gnd,seamX,y) && gatConnects &&
					hro_structure::compatibleCut(left->h2,left->h4,right->h1,right->h3,false);""")
replace("const bool connect = topCube->tileUp != -1 && bottomCube->tileUp != -1 && gatConnects;",
        """const bool connect = hroVisibleFloor(gnd,x,seamY-1) && hroVisibleFloor(gnd,x,seamY) && gatConnects &&
					hro_structure::compatibleCut(topCube->h3,topCube->h4,bottomCube->h1,bottomCube->h2,false);""")
# Replace arbitrary wall creation on new cuts.
wallStart=s.index("void repairBlockSeams(Gnd* gnd, Gat* gat,")
wallEnd=s.index("struct WalkableRegion",wallStart)
wallPrefix,wallSuffix=s[:wallStart],s[wallEnd:]
s=s[wallStart:wallEnd]
# Existing original seams still bypass repair, and collision closing remains unchanged.
replace("left->tileSide = (left->tileUp != -1 || right->tileUp != -1) ? sampleSide : -1;",
        """left->tileSide = hro_terrain::seamWall(hroVisibleFloor(gnd,seamX-1,y),hroVisibleFloor(gnd,seamX,y),
						left->h2,left->h4,right->h1,right->h3) ?
						(hroVisibleTile(gnd,left->tileSide)?left->tileSide:sampleSide) : -1;""")
replace("topCube->tileFront = (topCube->tileUp != -1 || bottomCube->tileUp != -1) ? sampleFront : -1;",
        """topCube->tileFront = hro_terrain::seamWall(hroVisibleFloor(gnd,x,seamY-1),hroVisibleFloor(gnd,x,seamY),
						topCube->h3,topCube->h4,bottomCube->h1,bottomCube->h2) ?
						(hroVisibleTile(gnd,topCube->tileFront)?topCube->tileFront:sampleFront) : -1;""")
# Ignore black texture when selecting a replacement wall material.
replace("sampleSide == -1 && cube->tileSide != -1",
        "sampleSide == -1 && hroVisibleTile(gnd,cube->tileSide)")
replace("sampleFront == -1 && cube->tileFront != -1",
        "sampleFront == -1 && hroVisibleTile(gnd,cube->tileFront)")
s=wallPrefix+s+wallSuffix
# Remove the old blanket seam strip flattener. A bounded route search below
# opens only individually verified cells over existing visible terrain.
section("\t\tconst int maximumBridgeOffset = 8;", "\n\t}\n\n\tstruct WalkableRegion", "\t\t// Offset passages are handled by the topology-aware route search below.")
section("\tbool connectWalkableRegions(Gnd* gnd, Gat* gat, const hro_topology::Stats& original)",
        "\n\t// Tiny navigable islands",
        """	bool connectWalkableRegions(Gnd* gnd, Gat* gat, const hro_topology::Stats& original,
		const std::vector<int>& layout,int columns,int rows,int blockSize)
	{
		const int w=gat->width,h=gat->height,bs=blockSize*2;
		auto newVertical=[&](int bx,int by) {
			if(bx<=0||bx>=columns||by<0||by>=rows)return false;
			const int a=layout[by*columns+bx-1],b=layout[by*columns+bx];
			return b!=a+1 || a/columns!=b/columns;
		};
		auto newHorizontal=[&](int bx,int by) {
			if(by<=0||by>=rows||bx<0||bx>=columns)return false;
			return layout[by*columns+bx]!=layout[(by-1)*columns+bx]+columns;
		};
		auto seamBand=[&](int x,int y) {
			const int bx=x/bs,by=y/bs,rx=x%bs,ry=y%bs;
			return (rx<4&&newVertical(bx,by))||(rx>=bs-4&&newVertical(bx+1,by))||
			       (ry<4&&newHorizontal(bx,by))||(ry>=bs-4&&newHorizontal(bx,by+1));
		};
		auto visible=[&](int i){return hroVisibleFloor(gnd,(i%w)/2,(i/w)/2);};
		auto heightAt=[&](int i) {
			const int x=i%w,y=i/w;
			auto a=gat->cubes[x][y];
			if(hro_validation::walkable(a->gatType))
				return a->h1/4+a->h2/4+a->h3/4+a->h4/4;
			auto c=gnd->cubes[x/2][y/2];
			const float u=(x%2)*0.5f+0.25f,v=(y%2)*0.5f+0.25f;
			return (c->h1*(1-u)+c->h2*u)*(1-v)+(c->h3*(1-u)+c->h4*u)*v;
		};
		auto canOpen=[&](int i){return visible(i)&&seamBand(i%w,i/w)&&std::isfinite(heightAt(i));};
		auto canCross=[&](int i,int j) {
			if(!visible(i)||!visible(j)||!std::isfinite(heightAt(i))||!std::isfinite(heightAt(j))||
				std::abs(heightAt(i)-heightAt(j))>5.0f)return false;
			const int x=(i%w)/2,y=(i/w)/2,nx=(j%w)/2,ny=(j/w)/2;
			if(x!=nx) {
				const int left=(std::min)(x,nx);
				auto a=gnd->cubes[left][y],b=gnd->cubes[left+1][y];
				const bool newSeam=(left+1)%blockSize==0&&newVertical((left+1)/blockSize,y/blockSize);
				return hro_structure::compatibleCut(a->h2,a->h4,b->h1,b->h3,a->tileSide!=-1&&!newSeam);
			}
			if(y!=ny) {
				const int top=(std::min)(y,ny);
				auto a=gnd->cubes[x][top],b=gnd->cubes[x][top+1];
				const bool newSeam=(top+1)%blockSize==0&&newHorizontal(x/blockSize,(top+1)/blockSize);
				return hro_structure::compatibleCut(a->h3,a->h4,b->h1,b->h2,a->tileFront!=-1&&!newSeam);
			}
			return true;
		};
		for(int attempt=0;attempt<24;++attempt) {
			if(hro_topology::connectivity(original,gatTopology(gat)))return true;
			auto regions=findWalkableRegions(gnd,gat);
			if(regions.empty())return false;
			std::vector<int> owner(std::size_t(w)*h,-1),starts;
			for(int ri=0;ri<(int)regions.size();++ri)
				for(auto p:regions[ri].cells)owner[p.y*w+p.x]=ri;
			for(auto p:regions[0].boundary)if(visible(p.y*w+p.x))starts.push_back(p.y*w+p.x);
			auto path=hro_terrain::connection(w,h,owner,starts,canOpen,canCross,12);
			if(path.empty())return false;
			for(std::size_t k=0;k<path.size();++k) {
				const int i=path[k],x=i%w,y=i/w;
				auto a=gat->cubes[x][y];
				if(!hro_validation::walkable(a->gatType)) {
					auto c=gnd->cubes[x/2][y/2];
					const float u=(x%2)*0.5f,v=(y%2)*0.5f;
					auto sample=[&](float fx,float fy){return (c->h1*(1-fx)+c->h2*fx)*(1-fy)+(c->h3*(1-fx)+c->h4*fx)*fy;};
					a->h1=sample(u,v);a->h2=sample(u+0.5f,v);
					a->h3=sample(u,v+0.5f);a->h4=sample(u+0.5f,v+0.5f);a->gatType=0;
				}
				if(!k)continue;
				const int j=path[k-1],px=(j%w)/2,py=(j/w)/2,gx=x/2,gy=y/2;
				if(px!=gx)gnd->cubes[(std::min)(px,gx)][gy]->tileSide=-1;
				if(py!=gy)gnd->cubes[gx][(std::min)(py,gy)]->tileFront=-1;
			}
		}
		return hro_topology::connectivity(original,gatTopology(gat));
	}
""")

a=s.index("bool BrowEdit::remakeMap(")
b=s.index("\nvoid BrowEdit::ShowRemakeMapPopup()",a)
prefix,suffix=s[:a],s[b:]
s=s[a:b]
replace("mask[std::size_t(y)*grid->width+x] = grid->cubes[x][y]->tileUp != -1;",
        "mask[std::size_t(y)*grid->width+x] = hroVisibleFloor(grid,x,y);")
# The original right/bottom reserved GAT border must not become an internal
# path when padding is added. Only modify the cloned map.
replace("const int columns = gnd->width / blockSize;",
        """for(int y=0;y<sourceGat->height;++y)
		gat->cubes[sourcePadX*2+sourceGat->width-1][sourcePadY*2+y]->gatType=1;
	for(int x=0;x<sourceGat->width;++x)
		gat->cubes[sourcePadX*2+x][sourcePadY*2+sourceGat->height-1]->gatType=1;
	const int columns = gnd->width / blockSize;""")
replace("terrainCells += gnd->cubes[startX + x][startY + y]->tileUp != -1;",
        """{
				const int gx=startX+x,gy=startY+y;
				bool passable=false;
				for(int sx=0;sx<2;++sx)for(int sy=0;sy<2;++sy)
					passable|=hro_validation::walkable(gat->cubes[gx*2+sx][gy*2+sy]->gatType);
				terrainCells += hro_terrain::meaningful(hroVisibleFloor(gnd,gx,gy),passable);
			}""")
# Keep blocks containing models even if their terrain is entirely black.
replace("if (terrainBlocks.size() < 2) return failRemake();",
        """remade->rootNode->traverse([&](Node* node) {
		auto obj=node->getComponent<RswObject>();if(!obj)return;
		const float fx=(gnd->width*5.0f+obj->position.x)/10.0f;
		const float fy=gnd->height+1.0f-(gnd->height*5.0f+10.0f-obj->position.z)/10.0f;
		if(!std::isfinite(fx)||!std::isfinite(fy)||fx<0||fy<0||fx>=gnd->width||fy>=gnd->height)return;
		int block=(int(fy)/blockSize)*columns+int(fx)/blockSize;
		if(!terrainWeights[block]){terrainWeights[block]=1;terrainBlocks.push_back(block);}
	});
	if (terrainBlocks.size() < 2) return failRemake();""")
replace("if(a->tileUp==-1 || b->tileUp==-1) continue;",
        "if(!hroVisibleFloor(gnd,x,y) || !hroVisibleFloor(gnd,x+(horizontal?1:0),y+(horizontal?0:1))) continue;")
replace("floorEdge[block][face][k]=gnd->cubes[x][y]->tileUp!=-1;",
        "floorEdge[block][face][k]=hroVisibleFloor(gnd,x,y);")
replace("(gnd->cubes[x/2][y/2]->tileUp==-1 || gnd->cubes[nx/2][ny/2]->tileUp==-1))",
        "(!hroVisibleFloor(gnd,x/2,y/2) || !hroVisibleFloor(gnd,nx/2,ny/2)))")
replace("std::vector<int> eligible;",
        "std::vector<int> eligible;\n\tstd::vector<int> connectivityScores(finalists,0);")
replace("const int connected=largestWalkableComponent(gat,candidates[ci].second,columns,rows,blockSize);",
        """const int connected=largestWalkableComponent(gat,candidates[ci].second,columns,rows,blockSize);
		connectivityScores[ci]=connected;""")
replace("if(eligible.empty())",
        """std::stable_sort(eligible.begin(),eligible.end(),[&](int a,int b) {
		return connectivityScores[a]>connectivityScores[b];
	});
	if(eligible.empty())""")
replace("closeSmallGroundGaps(gnd, gat);",
        "// Preserve intentional black/empty terrain instead of filling holes indiscriminately.")
replace("if (!connectWalkableRegions(gnd, gat, originalTopology)) {",
        "if (!connectWalkableRegions(gnd, gat, originalTopology,best,columns,rows,blockSize)) {")
replace("int tried=0, failedConnections=0, failedQuality=0;",
        "int tried=0, failedConnections=0, failedQuality=0, bestRepaired=0;\n\tstd::size_t bestRegionCount=0;")
replace("++failedConnections;continue;",
        """const auto stats=gatTopology(gat);
		const int coverage=hro_terrain::rankConnectivity(stats.largest,originalTopology.largest);
		if(coverage>=bestRepaired){bestRepaired=coverage;bestRegionCount=stats.major;}
		++failedConnections;continue;""")
replace('std::to_string(failedQuality)+".");',
        """std::to_string(failedQuality)+
			(i18n::spanish?". Mejor conectividad: ":". Best connectivity: ")+std::to_string(bestRepaired)+"%"+
			(i18n::spanish?", regiones grandes: ":", major regions: ")+std::to_string(bestRegionCount)+".");""")
s=prefix+s+suffix
p.write_bytes(s.replace("\n","\r\n" if crlf else "\n").encode("latin-1"))
