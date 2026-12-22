#include "arcade.h"
#define SOUND_CPU
#include "z80.h"
#include "ym2151.h"
#include "esp_heap_caps.h"
volatile byte soundirq,latch[4];
volatile unsigned peak,fm,voices,audiocount,zpc;
static byte *zr,select_reg;
static int ack(int line){z80_set_irq_line(0,CLEAR_LINE);return 255;}
static void fmwrite(byte v){
    YM2151WriteReg(0,select_reg,v);
#if BENCH
    if(select_reg==8&&(v&120))fm++;
#endif
}
#if TURTLES
static byte sreg,voice,kreg[14];
static int title=-1;
static struct {unsigned addr,frac,rate;int active;} ch[2];
static void start(int i){
    byte *p=kreg+i*6;
    ch[i].addr=p[2]+256*p[3]+65536*(p[4]&1);
    ch[i].frac=0;ch[i].active=1;
#if BENCH
    voices++;
#endif
}
// Standalone uPD7759. Each stream is a sequence of silent, fixed,
// variable-length and repeat blocks, addressed by a big endian table.
static int pos,nib,ticks,delta,step_index,sample,repeat,back,started;
static void speak(void){
    const byte *r=pcm+0x20000;
    if(pos||voice>r[0]||!(sreg&2))return;
    pos=be(r+5+2*voice)*2+1;
    nib=ticks=sample=step_index=repeat=started=0;
#if BENCH
    voices++;
#endif
}
static int speech(void){
    static const int shift[]={-1,-1,0,0,1,2,2,3};
    static const byte steps[]={1,2,3,4,5,6,7,9,11,13,16,19,23,28,33,40};
    const byte *r=pcm+0x20000;
    if(!pos)return 0;
    ticks-=10;
    while(ticks<=0){
        if(pos>=0x20000){pos=0;return 0;}
        if(nib){
            int v=r[pos]>>(nib&1?0:4);
            if(nib&1)pos++;
            nib--;
            int m=v&7;
            int d=(steps[step_index]*(2*m+1))>>2;
            sample+=(v&8)?-d:d;
            if(sample>255)sample=255;if(sample< -256)sample=-256;
            step_index+=shift[m];if(step_index<0)step_index=0;if(step_index>15)step_index=15;
            ticks+=delta;
        }else{
            if(repeat){repeat--;pos=back;}
            int cmd=r[pos++];
            if(!cmd&&started){pos=0;return 0;}
            if(cmd)started=1;
            switch(cmd>>6){
                case 0:ticks+=256*((cmd&63)+1);sample=step_index=0;break;
                case 3:repeat=(cmd&7)+1;back=pos;break;
                default:
                    delta=(cmd&63)+1;
                    if(pos>=0x20000){pos=0;return 0;}
                    nib=cmd<128?256:r[pos++]+1;
                    if(nib&1)nib++;
            }
        }
    }
    return sample*48;
}
int arcade_zread(unsigned a){
    if(a<32768)return zrom[a];
    if(a<0x8800)return zr[a&2047];
    if(a==0x9000)return sreg;
    if(a==0xa000)return latch[0];
    if(a==0xc001){
        int status=YM2151ReadStatus(0);
        // The YM timer advances only once per output slice. Stop polling
        // the IRQ flag once the ROM has completed this iteration.
        if(!(status&2)&&z80_get_pc()==0x4ef)z80_ICount=0;
        return status;
    }
    if(a==0xf000)return !pos;
    if(a==0xb005||a==0xb00b)start(a==0xb00b);
    return 0;
}
void arcade_zwrite(unsigned a,unsigned v){
    if(a>=0x8000&&a<0x8800)zr[a&2047]=v;
    else if(a==0x9000){
        if(v&4){if(title<0)title=0;}else title=-1;
        if(!(v&2))pos=0;
        sreg=v;
    }else if(a>=0xb000&&a<=0xb00d){
        int r=a&15,i=r/6;
        kreg[r]=v;
        if(i<2){
            if(r%6<2){
                unsigned pitch=kreg[i*6]+((kreg[i*6+1]&1)<<8);
                ch[i].rate=(uint32_t)(3579545.0*65536/(4*RATE*(512-pitch)));
            }
            if(r%6==5)start(i);
        }
    }else if(a==0xc000)select_reg=v;
    else if(a==0xc001)fmwrite(v);
    else if(a==0xd000)voice=v;
    else if(a==0xe000&&!v)speak();
}
static int samples(void){
    int s=speech();
    if(title>=0){
        int off=0x40000+2*(title>>2);
        int v=pcm[off]+256*pcm[off+1];
        s+=(((v>>4)&511)-256)*(1<<(v>>13));
        title+=5;if(title>=0x100000)title=-1;
    }
    for(int i=0;i<2;i++)if(ch[i].active){
        int vol=(kreg[12]>>(i?0:4))&15;
        s+=((pcm[ch[i].addr]&127)-64)*vol*12;
        ch[i].frac+=ch[i].rate;
        while(ch[i].frac>=65536){
            ch[i].frac-=65536;
            if(++ch[i].addr>=0x20000||(pcm[ch[i].addr]&128)){
                if(kreg[13]&(1<<i))start(i);else ch[i].active=0;
                break;
            }
        }
    }
    return s;
}
#else
#include "k053260.h"
#endif
void soundinit(void){
    zr=heap_caps_calloc(2048,1,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!zr||YM2151Init(1,ASTERIX?4000000:3579545,RATE))abort();
    z80_reset(NULL);z80_set_irq_callback(ack);
}
void mix(int16_t *out){
    int16_t a[32],b[32],*buf[]={a,b};
    static int cycles;
    for(int j=0;j<8;j++){
        if(__atomic_exchange_n(&soundirq,0,__ATOMIC_ACQ_REL))z80_set_irq_line(0,ASSERT_LINE);
        cycles+=(ASTERIX?6000000:3579545)/500;
#if ASTERIX
        do{
            if(armed){
                cycles-=z80_execute(32);
                armed=0;z80_set_nmi_line(ASSERT_LINE);
            }
            nmi_budget=0;
            if(cycles>0)cycles-=z80_execute(cycles);
            cycles+=nmi_budget;
        }while(armed&&cycles>0);
#else
#if !TURTLES
        if(armed){cycles-=z80_execute(180);armed=0;z80_set_nmi_line(ASSERT_LINE);}
#endif
        if(cycles>0)cycles-=z80_execute(cycles);
 #endif
        YM2151UpdateOne(0,buf,32);
        for(int i=0;i<32;i++){
            int v=(a[i]+b[i])/2+samples();
            // Leave headroom for concurrent sampled speech, music and hits.
            v=(v*(ASTERIX?5:3))/4;
            if(abs(v)>24576)v=(v<0?-1:1)*(24576+(abs(v)-24576)/4);
            if(v>32767)v=32767;if(v< -32767)v=-32767;
#if BENCH
            if(abs(v)>peak)peak=abs(v);
#endif
            *out++=v;*out++=v;
        }
    }
#if BENCH
    zpc=z80_get_pc();audiocount++;
#endif
}
