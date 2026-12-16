#include "generator.h"
#include "util.h"
#include <stdlib.h>
#include <stdint.h>
static Generator g;
static unsigned char colors[256][3];
static unsigned char pixels[256*256*4];
void init(int dim, uint32_t lo, uint32_t hi){setupGenerator(&g,MC_26_4,0);applySeed(&g,dim,((uint64_t)hi<<32)|lo);initBiomeColors(colors);}
unsigned char *tile(int x,int z,int scale,int y,int sw,int sh){Range r={.scale=scale,.x=x,.z=z,.sx=sw,.sz=sh,.y=scale==1?y:y/4,.sy=1};int *a=allocCache(&g,r);if(!a)return 0;if(genBiomes(&g,a,r)){free(a);return 0;}for(int i=0;i<sw*sh;i++){int b=a[i]&255;for(int k=0;k<3;k++)pixels[i*4+k]=colors[b][k];pixels[i*4+3]=255;}free(a);return pixels;}
