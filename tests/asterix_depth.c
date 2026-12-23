// Host-only K053245 regression. Compile with video.c and the staged
// Asterix component include directory. No ROM or CPU emulation required.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "arcade.h"

static byte tile_data[1048576],obj_data[128*4],pages[17*4096];
static byte list[8192],pal[4096];
byte *tiles=tile_data,*objects=obj_data,*video=pages,*sprites=list,*palette=pal;
byte regs[16],prio[16],tile_regs[64],control;
unsigned spritebank;
static uint16_t frame[W*H];

static void word(byte *p,unsigned n){p[0]=n>>8;p[1]=n;}
static void object(int slot,int z,int raw,int attr,int x){
    byte *p=list+4096+slot*16;
    word(p,0x8000|z);word(p+2,raw);
    word(p+4,(-30)&1023);word(p+6,x+30);
    word(p+8,64);word(p+10,64);word(p+12,attr);
}
static void fill(int layer,int tile){
    for(int i=0;i<4096;i+=2)word(pages+layer*4096+i,tile);
}
static unsigned pixel(int x){
    render(frame);
    return __builtin_bswap16(frame[x]);
}
int main(void){
    word(tile_regs+10,0x55);
    for(int n=0;n<4;n++)word(tile_regs+2*(12+n),n*8);
    prio[0]=41;prio[2]=48;prio[4]=32;prio[9]=4;
    memset(tile_data+32,0x33,32);
    memset(tile_data+64,0x44,32);
    for(int i=128;i<384;i+=4)obj_data[i]=255; // pen 1
    word(pal+2*(512+1),31);
    word(pal+2*(528+1),31<<10);
    word(pal+6,31<<5);
    word(pal+8,0x7fff);
    const unsigned red=0xf800,blue=31,green=0x7c0;
    object(0,2,1,0x80,0);object(1,126,4,0x81,0);
    assert(pixel(0)==blue); // high Z wins
    object(0,126,1,0x80,0);
    assert(pixel(0)==red); // first RAM entry wins a Z tie
    object(0,2,1,0x80,0);object(1,126,4,0xa1,0);
    assert(pixel(0)==blue); // colour priority does not reorder sprites
    fill(3,1);
    assert(pixel(0)==green); // hidden front sprite still blocks rear sprite
    object(1,126,4,0x81,-1);
    assert(pixel(0)==blue); // left clipping and equality at the tile threshold
    assert(pixel(15)==red);
    memset(obj_data+256,0,4);
    assert(pixel(0)==red); // transparent pen leaves room for the next object
    memset(obj_data+256,255,4); // pen 15
    prio[4]=48;
    assert(pixel(0)==red&&pixel(15)==red); // shadows do not cover solid sprites
    memset(list,0,sizeof list);
    memset(obj_data+128,255,128);
    object(0,1,1,0x80,0);object(1,2,1,0x80,0);
    assert(pixel(0)==green/2); // overlapping shadows darken only once
    fill(2,2);
    assert(pixel(0)==0xffdf); // text layer always last
    puts("PASS Asterix depth, tile masking, ties, clipping, transparency, shadows and HUD");
}
