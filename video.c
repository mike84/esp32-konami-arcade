// K052109, K051960 and K053247. Keep decoded pixels packed to fit PSRAM.
#include "arcade.h"
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
DRAM_ATTR
#endif
static uint16_t colours[2048];
static uint16_t *screen;
#if ASTERIX
#ifdef ESP_PLATFORM
DRAM_ATTR
#endif
static uint32_t spreadbits[256],blank[1024];
// K053245 draws front to back. Tile pixels set a priority ceiling, then
// the first solid object pixel claims the position even behind a tile.
// The component linker puts this 63 KiB buffer in external RAM.
static byte coverage[W*H];
enum { CLAIMED=0x40, SHADED=0x80, NO_TILE=63 };
static int object_priority;
static inline uint32_t sprite_row(const byte *p){
    return spreadbits[p[0]]|(spreadbits[p[1]]<<1)|(spreadbits[p[2]]<<2)|(spreadbits[p[3]]<<3);
}
static void init_tiles(void){
    for(int i=0;i<256;i++)
        for(int bit=0;bit<8;bit++)spreadbits[i]|=((i>>(7-bit))&1u)<<(bit*4);
    const uint32_t *p=(const uint32_t*)tiles;
    for(int id=0;id<32768;id++,p+=8){
        unsigned used=p[0]|p[1]|p[2]|p[3]|p[4]|p[5]|p[6]|p[7];
        if(!used)blank[id>>5]|=1u<<(id&31);
    }
}
#endif
#if !ASTERIX
static void layer(int l,int base,int opaque){
    int r=l==2?8192:0, mode=(video[0x1c80]>>(l==2?3:0))&3;
    for(int y=0;y<H;){
        int sy=y+16;
        int row=mode==2?sy&248:mode==3?sy:0;
        int a=0x1a00+r+2*row;
        int sx=112+(l?(video[a]+video[a+1]*256)-6:0);
        if(l)sy+=video[r+0x180c];
        int o=l*2048+((sy&248)<<3);
        // Share one lookup across the visible rows of a tile unless
        // the board requests per-line scroll.
        int lines=8-(sy&7);
        if(l&&mode==3)lines=1;
        if(l&&mode==2&&lines>8-(y&7))lines=8-(y&7);
        if(lines>H-y)lines=H-y;
        for(int x=-(sx&7);x<W;x+=8){
            int pos=o+(((sx+x)&511)>>3);
            int c=video[pos],b=bankof(c);
            c=(c&243)|((b&3)<<2);
            int id=tileid(video[pos+8192],c,b>>2);
            int flip=(video[0x1e80]&4)&&(c&2)?7:0;
            const uint32_t *src=(const uint32_t*)(tiles+id*32);
            const uint16_t *pal=colours+16*(base+(c>>(TURTLES?5:6)));
            uint16_t *dst=screen+y*W;
            for(int ty=0;ty<lines;ty++,dst+=W){
                unsigned rowbits=src[((sy+ty)&7)^flip];
                if(!opaque&&!rowbits)continue;
                if(x>=0&&x<=W-8){
                    #define PIX(j,shift) do{int q=(rowbits>>(shift))&15;if(opaque||q)dst[x+(j)]=pal[q];}while(0)
                    PIX(0,4); PIX(1,0); PIX(2,12); PIX(3,8);
                    PIX(4,20);PIX(5,16);PIX(6,28); PIX(7,24);
                    #undef PIX
                }else for(int j=x<0?-x:0;j<8&&x+j<W;j++){
                    int pen=(rowbits>>((j^1)*4))&15;
                    if(opaque||pen)dst[x+j]=pal[pen];
                }
            }
        }
        y+=lines;
    }
}
#endif
static void cell(int x,int y,int w,int h,int fx,int fy,int id,int base,int shadow){
    x-=ASTERIX?16:112;y-=16;
    if(x>=W||y>=H||x+w<=0||y+h<=0||!w||!h)return;
    const byte *src=objects+128*(id&(TURTLES?16383:32767));
    int dx=65536/w,dy=65536/h;
    for(int j=y<0?-y:0;j<h&&y+j<H;j++){
        int v=((j*dy)>>12)^(fy?15:0);
        const byte *p=src+((TURTLES||ASTERIX)?((v&7)*4+(v&8)*8):v*8);
#if ASTERIX
        uint32_t left=sprite_row(p),right=sprite_row(p+32);
        if(!(left|right))continue;
#endif
        uint16_t *dst=screen+(y+j)*W;
        for(int i=x<0?-x:0;i<w&&x+i<W;i++){
            int u=((i*dx)>>12)^(fx?15:0);
#if ASTERIX
            int pen=((u&8?right:left)>>((u&7)*4))&15;
            if(!pen)continue;
            byte *mark=coverage+((y+j)*W+x+i);
            unsigned front=*mark;
            if(front==CLAIMED)continue;
            if(shadow&&pen==15){
                // Normal shadows darken scenery once and allow a solid
                // sprite behind them to replace the shaded background.
                if(!(front&SHADED)&&object_priority<=front){
                    unsigned rgb=__builtin_bswap16(dst[x+i]);
                    dst[x+i]=__builtin_bswap16((rgb&0xf7de)>>1);
                    *mark=front|SHADED;
                }
            }else{
                *mark=CLAIMED;
                if(object_priority<=(front&63))dst[x+i]=colours[base*16+pen];
            }
#else
            int pen=(p[TURTLES?((u&7)/2+(u&8)*4):((u>>1)^1)]>>((u&1)?0:4))&15;
            if(pen)dst[x+i]=shadow&&pen==15?((dst[x+i]&0xdef7)>>1):colours[base*16+pen];
#endif
        }
    }
}
static int order[256];
#if ASTERIX
#include "gaul_video.h"
#else
static void obj(int lo,int hi){
    const int spread[]={0,1,4,5,16,17,20,21};
    for(int i=0;i<(TURTLES?128:256);i++){
        if(order[i]<0)continue;
        const byte *p=sprites+order[i];
#if TURTLES
        int size=p[1]>>5,c=p[3],id=(be(p+1)&8191)|((c&16)<<9);
        static const byte widths[]={1,2,1,2,4,2,4,8},heights[]={1,1,2,2,2,4,4,8};
        int w=widths[size];int h=heights[size];
        int tx=0,ty=0,base=16+(c&15),shadow=c&128;
        id&=~(spread[w-1]|2*spread[h-1]);
        int ox=be(p+6)&511,oy=256-(be(p+4)&511),fx=p[6]&2,fy=p[4]&2;
        int zx=(128-(p[6]>>2))*512,zy=(128-(p[4]>>2))*512;
#else
        int c=be(p+12),pr=(c&0xf80)>>6;
        if(pr<=lo||pr>hi)continue;
        int code=be(p+2),id=code&~63;
        int tx=(code&1)|((code>>1)&2)|((code>>2)&4);
        int ty=((code>>1)&1)|((code>>2)&2)|((code>>3)&4);
        int w=1<<(p[0]&3),h=1<<((p[0]>>2)&3);
        int base=((prio[9]&12)<<3)+(c&31),shadow=c&1024;
        int fx=p[0]&16,fy=p[0]&32;
        int zy=be(p+8),zx=(p[0]&64)?zy:be(p+10);
        if(zx>8192||zy>8192)continue;
        zx=zx?(4194304+zx/2)/zx:8388608;zy=zy?(4194304+zy/2)/zy:8388608;
        int ox=(be(p+6)+53-be(regs))&1023;
        int oy=(-(int)(be(p+4)+be(regs+2)+23))&1023;
        if(ox>=768)ox-=1024;if(oy>=640)oy-=1024;
        ox-=zx*w>>13;oy-=zy*h>>13;
#endif
        for(int j=0;j<h;j++)for(int k=0;k<w;k++){
            int x=(k*zx+2048)>>12,y=(j*zy+2048)>>12;
            int a=fx?w-1-k:k,b=fy?h-1-j:j;
            int index=id+spread[(a+tx)&7]+2*spread[(b+ty)&7];
            cell(TURTLES?(ox+x)&511:ox+x,oy+y,((zx*(k+1)+2048)>>12)-x,
                ((zy*(j+1)+2048)>>12)-y,fx,fy,index,base,shadow);
        }
    }
}
void render(uint16_t *dst){
    screen=dst;
    for(int i=0;i<(TURTLES?1024:2048);i++){
        int v=TURTLES?palette[i*4+1]*256+palette[i*4+3]:be(palette+i*2);
        colours[i]=__builtin_bswap16(((v&31)<<11)|((v&992)<<1)|((v>>10)&31));
    }
    memset(order,-1,sizeof order);
#if TURTLES
    for(int i=0;i<1024;i+=8)if(sprites[i]&128)order[sprites[i]&127]=i;
    layer(2,40,1);
    if(prio[0]&1)obj(0,0);
    layer(1,32,0);
    if(!(prio[0]&1))obj(0,0);
    layer(0,0,0);
#else
    for(int i=0;i<4096;i+=16)if(sprites[i]&128)order[255-sprites[i+1]]=i;
    int l[]={0,1,2},b[]={(prio[9]&48)*2,(prio[10]&7)*16,(prio[10]&56)*2};
    for(int i=0;i<3;i++)for(int j=i+1;j<3;j++)if(prio[l[i]+2]<prio[l[j]+2]){
        int t=l[i];l[i]=l[j];l[j]=t;
    }
    for(int i=0;i<W*H;i++)dst[i]=colours[(prio[9]&3)*512];
    int last=64;
    for(int i=0;i<3;i++){
        int p=prio[l[i]+2];
        obj(p,last);layer(l[i],b[l[i]],0);last=p;
    }
    obj(-1,last);
#endif
}


#endif
