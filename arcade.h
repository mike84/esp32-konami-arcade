#pragma once
#include <stdint.h>
#include "config.h"
#define RATE 16000
#define W 288
#define H 224
typedef uint8_t byte;
extern byte *rom,*zrom,*tiles,*objects,*pcm,*ram,*video,*sprites,*palette;
#if ASTERIX
extern byte tile_regs[64];
extern unsigned spritebank;
void pcm_init(void *file);
#endif
extern byte regs[16],prio[16],control;
extern volatile byte latch[4],soundirq;
extern volatile unsigned peak,fm,voices,audiocount,zpc;
void mix(int16_t *out);
void soundinit(void);
void initcpu(void);
unsigned stepframe(int keys);
void render(uint16_t *pixels);
static inline unsigned be(const byte *p){return p[0]*256+p[1];}
static inline int bankof(int colour){
    int n=(colour>>2)&3;
    return (video[n&2?0x1f00:0x1d80]>>((n&1)*4))&15;
}
static inline unsigned tileid(unsigned id,unsigned c,unsigned bank){
#if TURTLES
    return (id|((c&3)<<8)|((c&16)<<6)|((c&12)<<9)|(bank<<13))&32767;
#else
    return (id|((c&63)<<8)|(bank<<14))&32767;
#endif
}
