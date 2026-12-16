#include "generator.h"
#include "util.h"
#include "finders.h"
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
static Generator g;
static unsigned char colors[256][3];
static unsigned char pixels[256*256*5];
void init(int dim, uint32_t lo, uint32_t hi){setupGenerator(&g,MC_26_4,0);applySeed(&g,dim,((uint64_t)hi<<32)|lo);initBiomeColors(colors);}
unsigned char *tile(int x,int z,int scale,int y,int sw,int sh,int underground){Range r={.scale=scale,.x=x,.z=z,.sx=sw,.sz=sh,.y=scale==1?y:y/4,.sy=1};int *a=allocCache(&g,r);if(!a)return 0;if(genBiomes(&g,a,r)){free(a);return 0;}for(int i=0;i<sw*sh;i++){int b=a[i]&255;if(!underground&&g.dim==0&&(b==lush_caves||b==dripstone_caves||b==deep_dark||b==sulfur_caves||b==ice_caves)){int xx=(x+i%sw)*scale,zz=(z+i/sw)*scale;b=sampleBiomeNoise(&g.bn,0,xx>>2,0,zz>>2,0,SAMPLE_NO_DEPTH)&255;}for(int k=0;k<3;k++)pixels[i*4+k]=colors[b][k];pixels[i*4+3]=255;pixels[sw*sh*4+i]=b;}free(a);return pixels;}

static int markers[120000];
int *structure_points(int type,int x0,int z0,int x1,int z1){
 int n=0;StructureConfig sc;Pos p;
 if(type==1000&&g.dim==0){p=getSpawn(&g);if(p.x>=x0&&p.x<x1&&p.z>=z0&&p.z<z1){markers[1]=p.x;markers[2]=p.z;n=1;}}
 else if(type==Stronghold&&g.dim==0){StrongholdIter it;initFirstStronghold(&it,g.mc,g.seed);for(int i=0;i<128;i++){nextStronghold(&it,&g);p=it.pos;if(p.x>=x0&&p.x<x1&&p.z>=z0&&p.z<z1){markers[1+n*2]=p.x;markers[2+n*2]=p.z;n++;}}}
 else if(getStructureConfig(type,g.mc,&sc)&&sc.dim==g.dim&&sc.regionSize>0){int step=sc.regionSize*16;for(int z=(int)floor((double)z0/step);z<=(int)floor((double)z1/step)&&n<59999;z++)for(int x=(int)floor((double)x0/step);x<=(int)floor((double)x1/step)&&n<59999;x++){if(getStructurePos(type,g.mc,g.seed,x,z,&p)&&p.x>=x0&&p.x<x1&&p.z>=z0&&p.z<z1&&isViableStructurePos(type,&g,p.x,p.z,0)){markers[1+n*2]=p.x;markers[2+n*2]=p.z;n++;}}}
 markers[0]=n;return markers;
}
static int histogram[512];
int *biome_histogram(int radius,int underground){for(int b=0;b<256;b++){histogram[b]=0;histogram[256+b]=isOverworld(g.mc,b)&&biomeExists(g.mc,b)&&(underground||(b!=lush_caves&&b!=dripstone_caves&&b!=deep_dark&&b!=sulfur_caves&&b!=ice_caves));}for(int z=-radius;z<radius;z+=16)for(int x=-radius;x<radius;x+=16){int b=sampleBiomeNoise(&g.bn,0,x>>2,0,z>>2,0,SAMPLE_NO_DEPTH);if(b>=0&&b<256)histogram[b]++;if(underground)for(int y=-48;y<=48;y+=32){b=getBiomeAt(&g,4,x>>2,y>>2,z>>2);if(b>=0&&b<256)histogram[b]++;}}return histogram;}
int biome_score(uint32_t lo,uint32_t hi,int radius,int underground,int mushroom,int all){
 init(0,lo,hi);if(mushroom<0&&getBiomeAt(&g,1,0,63,0)!=mushroom_fields)return -1;if(mushroom>0){int candidate=0;for(int z=-mushroom-8;z<=mushroom+8&&!candidate;z+=4)for(int x=-mushroom-8;x<=mushroom+8;x+=4){if(sampleBiomeNoise(&g.bn,0,x>>2,0,z>>2,0,SAMPLE_NO_DEPTH)==mushroom_fields){candidate=1;break;}}if(!candidate)return -1;int hit=0;for(int z=-mushroom;z<=mushroom&&!hit;z++)for(int x=-mushroom;x<=mushroom;x++){if(x< -radius||x>=radius||z< -radius||z>=radius||x*x+z*z>mushroom*mushroom)continue;if(getBiomeAt(&g,1,x,63,z)==mushroom_fields){hit=1;break;}}if(!hit)return -1;}if(!all)return 257;unsigned char seen[256]={0};int total=0,found=0;
 for(int b=0;b<256;b++)if(isOverworld(g.mc,b)&&biomeExists(g.mc,b)&&(underground||(b!=lush_caves&&b!=dripstone_caves&&b!=deep_dark&&b!=sulfur_caves&&b!=ice_caves)))total++;
 for(int z=-radius;z<radius;z+=16)for(int x=-radius;x<radius;x+=16){int b=sampleBiomeNoise(&g.bn,0,x>>2,0,z>>2,0,SAMPLE_NO_DEPTH);if(b>=0&&b<256)seen[b]=1;if(underground){for(int y=-48;y<=48;y+=32){b=getBiomeAt(&g,4,x>>2,y>>2,z>>2);if(b>=0&&b<256)seen[b]=1;}}}
 for(int b=0;b<256;b++)if(seen[b]&&isOverworld(g.mc,b)&&biomeExists(g.mc,b)&&(underground||(b!=lush_caves&&b!=dripstone_caves&&b!=deep_dark&&b!=sulfur_caves&&b!=ice_caves)))found++;
 return total*256+found;
}

int near_biome(int biome,int radius,int border){if(radius<0){for(int z=-border;z<border;z+=4)for(int x=-border;x<border;x+=4)if(getBiomeAt(&g,1,x,63,z)==biome)return 1;return 0;}int candidate=0;for(int z=-radius-8;z<=radius+8&&!candidate;z+=4)for(int x=-radius-8;x<=radius+8;x+=4)if(sampleBiomeNoise(&g.bn,0,x>>2,0,z>>2,0,SAMPLE_NO_DEPTH)==biome){candidate=1;break;}if(!candidate)return 0;for(int z=-radius;z<=radius;z++)for(int x=-radius;x<=radius;x++){if(x< -border||x>=border||z< -border||z>=border||x*x+z*z>radius*radius)continue;if(getBiomeAt(&g,1,x,63,z)==biome)return 1;}return 0;}

static float heights[256*256];
float *terrain_height(int x,int z,int scale,int sw,int sh){if(g.dim!=0)return 0;for(int j=0;j<sh;j+=2)for(int i=0;i<sw;i+=2){int xx=(x+i)*scale,zz=(z+j)*scale;float v;if(mapApproxHeight(&v,0,&g,0,xx>>2,zz>>2,1,1))return 0;for(int dy=0;dy<2&&j+dy<sh;dy++)for(int dx=0;dx<2&&i+dx<sw;dx++)heights[(j+dy)*sw+i+dx]=v;}return heights;}

int verify_biomes(int radius,int underground){unsigned char seen[256]={0};int total=0,found=0;for(int b=0;b<256;b++)if(isOverworld(g.mc,b)&&biomeExists(g.mc,b)&&(underground||(b!=lush_caves&&b!=dripstone_caves&&b!=deep_dark&&b!=sulfur_caves&&b!=ice_caves)))total++;for(int z=-radius;z<radius;z+=4)for(int x=-radius;x<radius;x+=4){int b=getBiomeAt(&g,1,x,63,z);if(b>=0&&b<256)seen[b]=1;b=sampleBiomeNoise(&g.bn,0,x>>2,0,z>>2,0,SAMPLE_NO_DEPTH);if(b>=0&&b<256)seen[b]=1;if(underground)for(int y=-48;y<=48;y+=16){b=getBiomeAt(&g,4,x>>2,y>>2,z>>2);if(b>=0&&b<256)seen[b]=1;}}for(int b=0;b<256;b++)if(seen[b]&&isOverworld(g.mc,b)&&biomeExists(g.mc,b)&&(underground||(b!=lush_caves&&b!=dripstone_caves&&b!=deep_dark&&b!=sulfur_caves&&b!=ice_caves)))found++;return total*256+found;}
