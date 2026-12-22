#include "arcade.h"
#include "cpuintrf.h"
byte *rom,*zrom,*tiles,*objects,*pcm,*ram,*video,*sprites,*palette;
byte regs[16],prio[16],control;
static byte coins,pads[4];
static void input(int k){
    static int port,held;
    if(!ASTERIX&&(k&512)&&!held) {
        if(k&16)port=0;
        if(k&8)port=1;
        if(k&32)port=2;
        if(k&2)port=3;
    }
    held=k&512;
    coins=held?255^(1<<port):255;
    memset(pads,255,4);
    pads[port]=255^((k&16?1:0)|(k&32?2:0)|(k&8?4:0)|(k&2?8:0)|
            (k&256?(TURTLES?32:16):0)|(k&128?(TURTLES?16:32):0)|
            (k&64?128:0)|(k&1024?48:0));
}
static int tile_read(unsigned o){
    if(!(control&(TURTLES?128:8)))return video[o];
    int c=video[0x1e00];
    int id=tileid((o&8191)>>5,c,bankof(c)>>2);
    const byte *p=tiles+id*32+(o&28);
    int v=0;
    for(int i=0;i<8;i++)v=(v<<1)|((p[i/2]>>((o&3)+(!(i&1)*4)))&1);
    return v;
}
#if ASTERIX
#include "gaul.h"
#elif TURTLES
#include "m68k.h"
static inline int tileoff(unsigned a){return ((a&0x6000)>>2)|((a&0xfff)>>1)|((a&1)<<13);}
unsigned m68k_read_memory_8(unsigned a){
    if(a<0x60000)return rom[a];
    if(a<0x64000)return ram[a&16383];
    if((a>>12)==0x80)return palette[a&4095];
    if((a>>15)==32)return tile_read(tileoff(a));
    if((a>>11)==0x280){
        static unsigned off,busy;
        if(a&1024){
            if(!(regs[0]&32))return sprites[a&1023];
            off=a&1020;
        }
        if((regs[0]&32)&&(a&1028))
            return objects[off+(regs[2]<<10)+((regs[3]&3)<<18)+((regs[3]&64)<<14)+(a&3)];
        if(!(a&7))return ++busy&1;
    }
    switch(a){
        case 0xa0001:return coins;
        case 0xa0003:return pads[0];
        case 0xa0005:return pads[1];
        case 0xa0007:return pads[2];
        case 0xa0015:return pads[3];
        case 0xa0013:return 0x5d;
    }
    return 255;
}
void m68k_write_memory_8(unsigned a,unsigned v){
    if((a>>14)==24)ram[a&16383]=v;
    else if((a>>12)==0x80)palette[a&4095]=v;
    else if((a>>15)==32)video[tileoff(a)]=v;
    else if((a>>10)==0x501)sprites[a&1023]=v;
    else if((a>>3)==0x28000)regs[a&7]=v;
    else if(a==0xa0001){
        if((control&8)&&!(v&8))soundirq=1;
        control=v;
    }else if(a==0xa0009)latch[0]=v;
    else if(a==0xc0001)prio[0]=v>>2;
}
unsigned m68k_read_memory_16(unsigned a){
    if(a<0x5ffff)return be(rom+a);
    if((a>>14)==24&&a<0x63fff){
        unsigned v=be(ram+(a&16383));
        // US-R command queue. A negative entry means wait for the next IRQ.
        if(a>=0x60380&&a<0x60400&&(v&32768)&&m68k_get_reg(NULL,M68K_REG_PC)==0x13d0)
            m68k_end_timeslice();
        return v;
    }
    return m68k_read_memory_8(a)*256+m68k_read_memory_8(a+1);
}
unsigned m68k_read_memory_32(unsigned a){return (m68k_read_memory_16(a)<<16)|m68k_read_memory_16(a+2);}
unsigned m68k_read_immediate_16(unsigned a){return a<0x5ffff?be(rom+a):m68k_read_memory_16(a);}
unsigned m68k_read_immediate_32(unsigned a){return m68k_read_memory_32(a);}
void m68k_write_memory_16(unsigned a,unsigned v){
    if((a>>14)==24&&a<0x63fff){ram[a&16383]=v>>8;ram[(a&16383)+1]=v;return;}
    m68k_write_memory_8(a,v>>8);m68k_write_memory_8(a+1,v&255);
}
void m68k_write_memory_32(unsigned a,unsigned v){m68k_write_memory_16(a,v>>16);m68k_write_memory_16(a+2,v&65535);}
void initcpu(void){m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();}
unsigned stepframe(int keys){
    input(keys);
    if(control&32)m68k_set_irq(5);
    m68k_execute(8000000/60);
    return m68k_get_reg(NULL,M68K_REG_PC);
}
#else
#include "springfield.h"
#endif
