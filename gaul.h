// Asterix Asia AAD. Main 68000 bus and K056832/K053244 register windows.
#include "m68k.h"
byte tile_regs[64];
unsigned spritebank;
static byte nv[128]={
#include "eeprom.inc"
};
static unsigned bits,command,outbit=65535;
static void select_nv(unsigned v){
    if(!(v&2)){bits=command=0;outbit=65535;}
    else if((v&4)&&!(control&4)){
        command=(command<<1)|(v&1);bits++;
        if(bits==13&&((command>>7)&31)==24)outbit=nv[command&127];
        else if(bits>13)outbit=outbit*2+1;
        if(bits==21&&((command>>15)&31)==28)nv[(command>>8)&127]=command;
    }
    control=v;
}
static unsigned voff(unsigned a){
    int bank=tile_regs[51];
    int page=(tile_regs[1]&2)?16:((bank>>1)&12)|(bank&3);
    return page*4096+(a&4095);
}
static int sprreg(unsigned r){
    if(r==6)memcpy(sprites+4096,sprites,2048);
    if(r==7)memset(sprites+4096,0,2048);
    if(r>=12)return objects[((spritebank<<19)|(regs[11]<<18)|(regs[8]<<10)|(regs[9]<<2)|((r&3)^1))&4194303];
    return 0;
}
static unsigned tilebank(void){
    return (tile_regs[52]|(tile_regs[55]<<4)|((control&32)<<1))&127;
}
unsigned m68k_read_memory_8(unsigned a){
    if(a<0x100000)return rom[(a&0x3ffff)|((a&0x80000)>>1)];
    if((a>>15)==32)return ram[a&32767];
    if((a>>12)==0x180)return sprites[a&4095];
    if((a>>12)==0x280)return palette[a&4095];
    if((a>>12)==0x400)return video[voff(a)];
    if((a>>13)==0x210)return tiles[tilebank()*8192+(a&8191)];
    if((a>>4)==0x20000)return sprreg(a&15);
    if((a>>5)==0x18000&&(a&1))return sprreg((a>>1)&15);
    switch(a){
        case 0x380000:return coins;
        case 0x380001:return pads[0];
        case 0x380002:return 6|((outbit>>8)&1);
        case 0x380003:return pads[1];
        case 0x380201:return latch[2];
        case 0x380203:return latch[3];
    }
    return 0;
}
unsigned m68k_read_memory_16(unsigned a){
    if(a<0x100000&&!(a&1))return be(rom+(a&0x3ffff)+((a&0x80000)>>1));
    if((a>>15)==32&&!(a&1)){
        int word=be(ram+(a&32767));
        // The AAD command queue parks here until the next video IRQ.
        if((word&32768)&&m68k_get_reg(NULL,M68K_REG_PC)==0x870&&
           a==0x100000+be(ram+0x4006))m68k_end_timeslice();
        return word;
    }
    unsigned v=m68k_read_memory_8(a)<<8;
    return v|m68k_read_memory_8(a+1);
}
unsigned m68k_read_memory_32(unsigned a){
    unsigned v=m68k_read_memory_16(a)<<16;
    return v|m68k_read_memory_16(a+2);
}
unsigned m68k_read_immediate_16(unsigned a){return m68k_read_memory_16(a);}
unsigned m68k_read_immediate_32(unsigned a){return m68k_read_memory_32(a);}
static byte dma[4];
static void copy_words(void){
    if(dma[0]!=0x64)return;
    unsigned a=(dma[1]<<16)|be(dma+2);
    unsigned from=m68k_read_memory_32(a),to=m68k_read_memory_32(a+4);
    if((from>>24)!=0x22)return;
    unsigned len=1+(to>>24);
    from&=0xffffff;to&=0xffffff;
    for(unsigned i=0;i<len;i++,to+=2,from+=2)
        if((to>>2)!=0xe0200)m68k_write_memory_16(to,m68k_read_memory_16(from));
}
void m68k_write_memory_8(unsigned a,unsigned v){
    v&=255;
    if((a>>15)==32)ram[a&32767]=v;
    else if((a>>12)==0x180)sprites[a&4095]=v;
    else if((a>>12)==0x280)palette[a&4095]=v;
    else if((a>>12)==0x400)video[voff(a)]=v;
    else if((a>>6)==0x11000)tile_regs[a&63]=v;
    else if((a>>4)==0x20000){regs[a&15]=v;sprreg(a&15);}
    else if((a>>5)==0x18000&&(a&1)){int r=(a>>1)&15;regs[r]=v;sprreg(r);}
    else if(a==0x380101)select_nv(v);
    else if(a==0x380201||a==0x380203)latch[(a>>1)&1]=v;
    else if(a==0x380301)soundirq=1;
    else if(a==0x380400)spritebank=(spritebank&255)|(v<<8);
    else if(a==0x380401)spritebank=(spritebank&0xff00)|v;
    else if((a&0xffffe1)==0x380501)prio[(a>>1)&15]=v&63;
    else if((a&0xfffffc)==0x380800){dma[a&3]=v;if((a&3)==3)copy_words();}
}
void m68k_write_memory_16(unsigned a,unsigned v){
    if((a>>15)==32&&!(a&1)){ram[a&32767]=v>>8;ram[(a&32767)+1]=v;return;}
    m68k_write_memory_8(a,v>>8);m68k_write_memory_8(a+1,v);
}
void m68k_write_memory_32(unsigned a,unsigned v){m68k_write_memory_16(a,v>>16);m68k_write_memory_16(a+2,v);}
void initcpu(void){m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();}
unsigned stepframe(int keys){
    input(keys);
    if(tile_regs[7]&1)m68k_set_irq(5);
    m68k_execute(12000000/60);
    return m68k_get_reg(NULL,M68K_REG_PC);
}
