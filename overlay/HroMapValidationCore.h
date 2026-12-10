#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace hro_validation {
inline bool walkable(int type) {
    // rAthena map_gat2cell: 1 and 5 are non-walkable.
    return type == 0 || type == 2 || type == 3 || type == 4 || type == 6;
}
struct Cell {
    int type = 1;
    bool ground = false;
    bool finite = true;
    float height = 0;
};
struct Point { int x = -1, y = -1; };
struct Count {
    std::size_t total = 0;
    std::vector<Point> samples;
    void add(int x = -1, int y = -1) {
        ++total;
        if (samples.size() < 12 && x >= 0 && y >= 0) samples.push_back({x,y});
    }
};
struct Scan {
    std::size_t walk = 0, visibleWalk = 0, regions = 0, largest = 0;
    Count noGround, invalidType, invalidHeight, isolated, steep;
    std::vector<Point> regionSamples;
};
inline Scan scan(int width, int height, const std::vector<Cell>& cells, float step = 10.0f) {
    Scan s;
    if (width <= 0 || height <= 0 || cells.size() != std::size_t(width)*std::size_t(height)) return s;
    // rAthena reserves the last row/column for map_getcell; keep them
    // out of reachability statistics, but still inspect their data.
    std::vector<unsigned char> available(cells.size(),0), seen(cells.size(),0);
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        const auto i=std::size_t(y)*width+x;
        const auto& c=cells[i];
        if(c.type<0 || c.type>6) s.invalidType.add(x,y);
        if(!c.finite || !std::isfinite(c.height)) s.invalidHeight.add(x,y);
        if(!walkable(c.type) || x==width-1 || y==height-1) continue;
        ++s.walk;
        if(!c.ground) { s.noGround.add(x,y); continue; }
        ++s.visibleWalk; available[i]=1;
    }
    const int dx[]={1,-1,0,0}, dy[]={0,0,1,-1};
    std::vector<std::size_t> queue;
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        const auto i=std::size_t(y)*width+x;
        if(!available[i]) continue;
        for(int d: {0,2}) {
            int nx=x+dx[d],ny=y+dy[d];
            if(nx>=width || ny>=height) continue;
            const auto j=std::size_t(ny)*width+nx;
            if(available[j] && cells[i].finite && cells[j].finite &&
               std::abs(cells[i].height-cells[j].height)>step) s.steep.add(x,y);
        }
        if(seen[i]) continue;
        queue.clear(); queue.push_back(i); seen[i]=1;
        for(std::size_t head=0;head<queue.size();++head) {
            auto a=queue[head]; int cx=int(a%width),cy=int(a/width);
            for(int d=0;d<4;++d) {
                int nx=cx+dx[d],ny=cy+dy[d];
                if(nx<0 || ny<0 || nx>=width || ny>=height) continue;
                auto j=std::size_t(ny)*width+nx;
                if(available[j] && !seen[j]) { seen[j]=1; queue.push_back(j); }
            }
        }
        ++s.regions;
        if(s.regionSamples.size()<12) s.regionSamples.push_back({x,y});
        if(queue.size()==1) s.isolated.add(x,y);
        s.largest=(std::max)(s.largest,queue.size());
    }
    return s;
}
}
