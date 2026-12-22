// Simpsons World J, Konami CPU bus and 128-byte serial EEPROM
#include "konami.h"
static int bank,bankreg;
static byte nv[128]={
#include "eeprom.inc"
};
static unsigned bits,command,serial_out=0xffff;
static void serial_write(int v){
    if(v==255)return;
    if(!(v&8)){bits=command=0;serial_out=0xffff;}
    else if((v&16)&&!(bankreg&16)){
        command=(command<<1)|(v>>7);bits++;
        if(bits==13&&(command>>7)==24)serial_out=nv[command&127];
        else if(bits>13)serial_out=(serial_out<<1)|1;
        if(bits==21&&(command>>15)==28)nv[(command>>8)&127]=command;
    }
    bankreg=v;
}
static void lines(int b){bank=(b&63)*8192;}
int arcade_kread(unsigned a){
    a&=65535;
    if(a>=32768)return rom[0x70000+a];
    if(a>=24576)return rom[bank+(a&8191)];
    if(a>=16384){
        if(a==0x4856&&ram[0x856]==1)konami_ICount=0;
        if(a==0x4942&&!ram[0x86a]){
            int p=be(ram+0x942);
            if(p>=0x4000&&p<0x5fff&&be(ram+(p&8191))==65535)konami_ICount=0;
        }
        return ram[a&8191];
    }
    if(a<4096&&(bankreg&1))return palette[a];
    if(a>=8192&&(bankreg&2))return sprites[a&8191];
    switch(a){
    case 0x1f80:return coins;
    case 0x1f81:return 0x21|(((serial_out>>8)&1)<<4);
    case 0x1f90:case 0x1f91:case 0x1f92:case 0x1f93:return pads[a&3];
    case 0x1fc4:soundirq=1;return 0;
    case 0x1fc6:case 0x1fc7:return latch[a&3];
    case 0x1fc8:case 0x1fc9:
        if(control&32)return 0;
        return objects[((regs[6]<<17)|(regs[7]<<9)|(regs[4]<<1)|((a&1)^1))&0x3fffff];
    case 0x1fca:return 0;
    }
    return tile_read(a);
}
void arcade_kwrite(unsigned a,unsigned v){
    a&=65535;v&=255;
    if(a>=24576)return;
    if(a>=16384)ram[a&8191]=v;
    else if(a<4096&&(bankreg&1))palette[a]=v;
    else if(a>=8192&&(bankreg&2))sprites[a&8191]=v;
    else if((a&0xfff8)==0x1fa0)regs[a&7]=v;
    else if((a&0xfff0)==0x1fb0)prio[a&15]=v&63;
    else if(a==0x1fc0)control=v;
    else if(a==0x1fc2)serial_write(v);
    else if(a==0x1fc6||a==0x1fc7)latch[a&1]=v;
    else video[a]=v;
}
static int clear(int irq){konami_set_irq_line(irq,0);return 0;}
void initcpu(void){
    konami_reset(NULL);konami_cpu_setlines_callback=lines;
    konami_set_irq_callback(clear);
}
unsigned stepframe(int keys){
    input(keys);
    if(video[0x1d00]&4)konami_set_irq_line(0,1);
    konami_execute(25000);
    if((regs[5]&16)&&(bankreg&4))konami_set_irq_line(1,1);
    konami_execute(25000);
    return konami_get_pc();
}
