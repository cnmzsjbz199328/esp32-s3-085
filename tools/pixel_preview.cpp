// Render the production shared art at native 128x128; no generated-image resampling.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "../firmware/StarRelayS3/src/ui/coop_art.h"
struct Raster {
 uint16_t p[128*128]={};
 void drawPixel(int x,int y,uint16_t c){if(x>=0&&x<128&&y>=0&&y<128)p[y*128+x]=c;}
 void fillScreen(uint16_t c){for(auto &v:p)v=c;}
 void fillRect(int x,int y,int w,int h,uint16_t c){for(int j=0;j<h;++j)for(int i=0;i<w;++i)drawPixel(x+i,y+j,c);}
 void drawFastHLine(int x,int y,int w,uint16_t c){fillRect(x,y,w,1,c);}
 void drawFastVLine(int x,int y,int h,uint16_t c){fillRect(x,y,1,h,c);}
 void drawLine(int x,int y,int xx,int yy,uint16_t c){int dx=abs(xx-x),sx=x<xx?1:-1,dy=-abs(yy-y),sy=y<yy?1:-1,e=dx+dy;for(;;){drawPixel(x,y,c);if(x==xx&&y==yy)break;int z=2*e;if(z>=dy)e+=dy,x+=sx;if(z<=dx)e+=dx,y+=sy;}}
 void fillCircle(int x,int y,int r,uint16_t c){for(int j=-r;j<=r;++j)for(int i=-r;i<=r;++i)if(i*i+j*j<=r*r)drawPixel(x+i,y+j,c);}
 void drawRect(int x,int y,int w,int h,uint16_t c){drawFastHLine(x,y,w,c);drawFastHLine(x,y+h-1,w,c);drawFastVLine(x,y,h,c);drawFastVLine(x+w-1,y,h,c);}
 void save(const char*name){FILE*f=fopen(name,"wb");fprintf(f,"P6\n128 128\n255\n");for(auto v:p){uint8_t r=(v>>11)&31,g=(v>>5)&63,b=v&31;fputc((r<<3)|(r>>2),f);fputc((g<<2)|(g>>4),f);fputc((b<<3)|(b>>2),f);}fclose(f);}
};
int main(int argc,char**argv){if(argc!=2)return 1;using namespace ui::relayart;
 for(int k=0;k<6;++k){Raster g;stars(&g);
  if(k<3){for(int i=0;i<8;++i){if(i<4+(k==2?2:0))g.fillRect(4+i*15,15,11,5,amber);else g.drawRect(4+i*15,15,11,5,steel);}platform(&g,4,93,37);platform(&g,88,93,36);astronaut(&g,22,92,Hero::Nova);astronaut(&g,106,92,Hero::Echo);brackets(&g,22,80,k>0);g.fillCircle(k?22:48,k?80:49,3,white);if(k==2)burst(&g,22,79,mint,2);}
  else {platform(&g,0,94,128);g.fillRect(57,94,47,20,sky);astronaut(&g,30,k==3?94:82,Hero::Nova,k,true);if(k==4){for(int x=57;x<104;x+=6)g.drawFastHLine(x,94,3,amber);}if(k==5)platform(&g,57,94,47);}
  char path[512];snprintf(path,sizeof(path),"%s/%s-%d.ppm",argv[1],k<3?"relay":"bridge",k%3);g.save(path);
 }
 for(int k=0;k<4;++k){Raster g;chapterScene(&g,k*600,k==3);
  char path[512];snprintf(path,sizeof(path),"%s/chapter-%d.ppm",argv[1],k);g.save(path);}
 for(int view=0;view<2;++view){Raster g;stars(&g);
  for(int slot=0;slot<2;++slot)astronaut(&g,slot==view?32:96,86,heroForSlot(slot));
  char path[512];snprintf(path,sizeof(path),"%s/identity-view-%d.ppm",argv[1],view);g.save(path);}
 return 0;}
