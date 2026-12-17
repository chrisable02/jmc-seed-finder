#include "generator.h"
#include "util.h"
#include "finders.h"
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
static Generator g;
static unsigned char colors[256][3];
static unsigned char pixels[256*256*5];
void init(int dim, uint32_t lo, uint32_t hi) {
    static int initialized;
    uint64_t seed=((uint64_t)hi<<32)|lo;
    if (!initialized) {
        setupGenerator(&g,MC_26_4,0);
        initBiomeColors(colors);
        initialized=1;
    }
    if (g.dim!=dim || g.seed!=seed) applySeed(&g,dim,seed);
}
unsigned char *tile(int x,int z,int scale,int y,int sw,int sh,int underground){Range r={.scale=scale,.x=x,.z=z,.sx=sw,.sz=sh,.y=scale==1?y:y/4,.sy=1};int *a=allocCache(&g,r);if(!a)return 0;if(genBiomes(&g,a,r)){free(a);return 0;}for(int i=0;i<sw*sh;i++){int b=a[i]&255;if(!underground&&g.dim==0&&(b==lush_caves||b==dripstone_caves||b==deep_dark||b==sulfur_caves||b==ice_caves)){int xx=(x+i%sw)*scale,zz=(z+i/sw)*scale;b=sampleBiomeNoise(&g.bn,0,xx>>2,0,zz>>2,0,SAMPLE_NO_DEPTH)&255;}for(int k=0;k<3;k++)pixels[i*4+k]=colors[b][k];pixels[i*4+3]=255;pixels[sw*sh*4+i]=b;}free(a);return pixels;}

static int markers[120000];
int *structure_points(int type,int x0,int z0,int x1,int z1){
 int n=0;StructureConfig sc;Pos p;
 if(type==1000&&g.dim==0){p=getSpawn(&g);if(p.x>=x0&&p.x<x1&&p.z>=z0&&p.z<z1){markers[1]=p.x;markers[2]=p.z;n=1;}}
 else if(type==Stronghold&&g.dim==0){StrongholdIter it;initFirstStronghold(&it,g.mc,g.seed);for(int i=0;i<128;i++){nextStronghold(&it,&g);p=it.pos;if(p.x>=x0&&p.x<x1&&p.z>=z0&&p.z<z1){markers[1+n*2]=p.x;markers[2+n*2]=p.z;n++;}}}
 else if(getStructureConfig(type,g.mc,&sc)&&sc.dim==g.dim&&sc.regionSize>0){int step=sc.regionSize*16;for(int z=(int)floor((double)z0/step);z<=(int)floor((double)z1/step)&&n<59999;z++)for(int x=(int)floor((double)x0/step);x<=(int)floor((double)x1/step)&&n<59999;x++){if(getStructurePos(type,g.mc,g.seed,x,z,&p)&&p.x>=x0&&p.x<x1&&p.z>=z0&&p.z<z1&&isViableStructurePos(type,&g,p.x,p.z,0)){markers[1+n*2]=p.x;markers[2+n*2]=p.z;n++;}}}
 markers[0]=n;return markers;
}
// Java 26.4 climate data, from the same Cubiomes tree as sampleBiomeNoise.
#include "tables/btree264.h"
#include <string.h>

enum { NODE_COUNT = sizeof(btree264_nodes)/sizeof(*btree264_nodes), LAYERS = 4 };
typedef struct {
    int16_t low[5], high[5];
    uint16_t skip, leaf;
} Bounds;
typedef struct {
    int lo, hi, size;
    Bounds nodes[NODE_COUNT];
} LayerIndex;
static LayerIndex layers[LAYERS];
static int layerCount;

// Keep the original DFS order and bounding boxes. Each leaf belongs to one
// depth interval. A column needs the nearest leaf in each interval only once.
static void indexBranch(LayerIndex *layer, int i, int depth) {
    uint64_t node = btree264_nodes[i];
    int leaf = (node >> 56) == 255;
    const int32_t *range = btree264_param[(node >> 32) & 255];
    if (leaf && (range[0] != layer->lo || range[1] != layer->hi)) return;
    int pos = layer->size++;
    Bounds *b = &layer->nodes[pos];
    if (!leaf) {
        int step;
        do { step = btree264_steps[depth++]; } while (i + step >= NODE_COUNT);
        for (int k=0, j=node>>48; k<btree264_order && j<NODE_COUNT; k++, j+=step)
            indexBranch(layer, j, depth);
        if (layer->size == pos+1) { layer->size = pos; return; }
    }
    for (int k=0; k<5; k++) {
        const int32_t *v = btree264_param[(node >> (8*(k==4 ? 5 : k))) & 255];
        b->low[k]=v[0];
        b->high[k]=v[1];
    }
    b->leaf = leaf ? i : 0;
    b->skip = layer->size;
}

static void indexClimate(void) {
    if (layerCount) return;
    for (int i=0; i<NODE_COUNT; i++) {
        uint64_t node = btree264_nodes[i];
        if ((node >> 56) != 255) continue;
        const int32_t *v = btree264_param[(node >> 32) & 255];
        int k=0;
        while (k<layerCount && (layers[k].lo!=v[0] || layers[k].hi!=v[1])) k++;
        if (k==layerCount) {
            if (k>=LAYERS) abort(); // Revisit the index when upgrading Cubiomes.
            layers[k].lo=v[0]; layers[k].hi=v[1]; layerCount++;
            indexBranch(&layers[k],0,0);
        }
    }
}

// Upper endpoints are exclusive in 26.4, including zero-width ranges.
static inline uint64_t distance2(int p, int lo, int hi) {
    int64_t d = p>=hi ? p-hi+1 : p<lo ? lo-p : 0;
    return d*d;
}

typedef struct {
    double offset;
    uint64_t dist[LAYERS];
    int leaf[LAYERS];
} Column;

static inline void sampleColumn(Column *col, int x, int z) {
    // Match Cubiomes' rounding before quantization, including the float addition.
    const DoublePerlinNoise *noise = g.bn.climate;
    double px=x+sampleDoublePerlin(noise+NP_SHIFT,x,0,z)*4.0;
    double pz=z+sampleDoublePerlin(noise+NP_SHIFT,z,x,0)*4.0;
    float c=sampleDoublePerlin(noise+NP_CONTINENTALNESS,px,0,pz);
    float e=sampleDoublePerlin(noise+NP_EROSION,px,0,pz);
    float w=sampleDoublePerlin(noise+NP_WEIRDNESS,px,0,pz);
    float t=sampleDoublePerlin(noise+NP_TEMPERATURE,px,0,pz);
    float h=sampleDoublePerlin(noise+NP_HUMIDITY,px,0,pz);
    float params[]={c,e,-(fabsf(fabsf(w)-0.6666667F)-0.33333334F)*3.0F,w};
    col->offset=getSpline(g.bn.sp,params)+0.015F;
    int p[]={10000.f*t,10000.f*h,10000.f*c,10000.f*e,10000.f*w};
    for (int k=0; k<layerCount; k++) {
        const LayerIndex *layer=&layers[k];
        uint64_t best=UINT64_MAX;
        int winner=0;
        for (int j=0; j<layer->size;) {
            const Bounds *b=&layer->nodes[j];
            uint64_t d=0;
            for (int a=0; a<5; a++) d+=distance2(p[a],b->low[a],b->high[a]);
            if (d>=best) { j=b->skip; continue; }
            if (b->leaf) {
                best=d; winner=b->leaf;
                if (!d) break;
            }
            j++;
        }
        col->dist[k]=best; col->leaf[k]=winner;
    }
}

static inline int atDepth(const Column *col, int depth) {
    uint64_t best=UINT64_MAX;
    int winner=0;
    for (int k=0; k<layerCount; k++) {
        uint64_t d=col->dist[k]+distance2(depth,layers[k].lo,layers[k].hi);
        // The first leaf in the original table wins a tie.
        if (d<best || (d==best && col->leaf[k]<winner)) {
            best=d; winner=col->leaf[k];
        }
    }
    return (btree264_nodes[winner]>>48)&255;
}

static inline int atHeight(const Column *col, int y) {
    float d=1.0-y/128.0-83.0/160.0+col->offset;
    return atDepth(col,(int)(10000.f*d));
}

static inline int exactBiome(int x, int z) {
    int a,y,b;
    voronoiAccess3D(g.sha,x,63,z,&a,&y,&b);
    return sampleBiomeNoise(&g.bn,NULL,a,y,b,NULL,0);
}

static int histogram[512];
static int scan(int radius, int underground, int dense, int counts) {
    int total=0,found=0;
    memset(histogram,0,sizeof(histogram));
    for (int b=0;b<256;b++) {
        int cave=b==lush_caves||b==dripstone_caves||b==deep_dark||b==sulfur_caves||b==ice_caves;
        histogram[256+b]=isOverworld(g.mc,b)&&biomeExists(g.mc,b)&&(underground||!cave);
        total+=histogram[256+b];
    }
    if (underground) indexClimate();
    // Visit a sparse grid first, then the remaining offsets. Every original
    // point is retained unless every required biome already has a witness.
    int step=dense?4:16, stride=counts?step:64;
    for (int dz=0;dz<stride;dz+=step)
    for (int dx=0;dx<stride;dx+=step)
    for (int z=-radius+dz;z<radius;z+=stride)
    for (int x=-radius+dx;x<radius;x+=stride) {
        int ids[9], n=0;
        if (dense) ids[n++]=exactBiome(x,z);
        if (underground) {
            Column col;
            sampleColumn(&col,x>>2,z>>2);
            ids[n++]=atDepth(&col,0);
            for (int y=-48;y<=48;y+=dense?16:32) ids[n++]=atHeight(&col,y);
        } else {
            ids[n++]=sampleBiomeNoise(&g.bn,NULL,x>>2,0,z>>2,NULL,SAMPLE_NO_DEPTH);
        }
        for (int i=0;i<n;i++) {
            unsigned b=ids[i];
            if (b<256 && histogram[b]++==0) found+=histogram[256+b];
        }
        if (!counts && found==total) return total*256+found;
    }
    return total*256+found;
}

int *biome_histogram(int radius,int underground) {
    scan(radius,underground,0,1);
    return histogram;
}

int verify_biomes(int radius,int underground) {
    return scan(radius,underground,1,0);
}

int near_biome(int biome, int radius, int border) {
    if (radius<0) {
        // Visit the entire original 4-block lattice, covering distant regions first.
        for (int dz=0;dz<64;dz+=4)
        for (int dx=0;dx<64;dx+=4)
        for (int z=-border+dz;z<border;z+=64)
        for (int x=-border+dx;x<border;x+=64)
            if (exactBiome(x,z)==biome) return 1;
        return 0;
    }
    int candidate=0;
    for (int z=-radius-8;z<=radius+8&&!candidate;z+=4)
    for (int x=-radius-8;x<=radius+8;x+=4)
        if (sampleBiomeNoise(&g.bn,0,x>>2,0,z>>2,0,SAMPLE_NO_DEPTH)==biome) {
            candidate=1;
            break;
        }
    if (!candidate) return 0;

    // Adjacent blocks often share a Voronoi cell. Keep two rows at both
    // possible Y levels (15 and 16 at block height 63), tagged by actual z.
    typedef struct { int z, id; } Cell;
    int r=radius<border?radius:border, left=(-r-2)>>2;
    int width=((r-2)>>2)+2-left;
    Cell *cells=calloc(4*width,sizeof(Cell));
    int hit=0;
    for (int z=-r;z<=r&&z<border&&!hit;z++)
    for (int x=-r;x<=r&&x<border;x++) {
        if (x*x+z*z>radius*radius) continue;
        int a,y,b;
        voronoiAccess3D(g.sha,x,63,z,&a,&y,&b);
        Cell *cell=cells ? &cells[((b&1)*2+y-15)*width+a-left] : NULL;
        int id;
        if (cell && cell->id && cell->z==b) id=cell->id-1;
        else {
            id=sampleBiomeNoise(&g.bn,NULL,a,y,b,NULL,0);
            if (cell) *cell=(Cell){b,id+1};
        }
        if (id==biome) { hit=1; break; }
    }
    free(cells);
    return hit;
}

int biome_score(uint32_t lo,uint32_t hi,int radius,int underground,int mushroom,int all) {
    init(0,lo,hi);
    if (mushroom<0 && exactBiome(0,0)!=mushroom_fields) return -1;
    if (mushroom>0 && !near_biome(mushroom_fields,mushroom,radius)) return -1;
    return all ? scan(radius,underground,0,0) : 257;
}

static float heights[256*256];
float *terrain_height(int x,int z,int scale,int sw,int sh){if(g.dim!=0)return 0;for(int j=0;j<sh;j+=2)for(int i=0;i<sw;i+=2){int xx=(x+i)*scale,zz=(z+j)*scale;float v;if(mapApproxHeight(&v,0,&g,0,xx>>2,zz>>2,1,1))return 0;for(int dy=0;dy<2&&j+dy<sh;dy++)for(int dx=0;dx<2&&i+dx<sw;dx++)heights[(j+dy)*sw+i+dx]=v;}return heights;}

