#define PCM_LENGTH (ASTERIX?0x200000:0x140000)
#if ASTERIX && defined(ESP_PLATFORM)
// Four PCM channels can play unrelated samples. Retain recently used pages
// across key-ons to keep repeated hits and drum samples off the SD bus.
#define CACHE_PAGES 128
static FILE *source;
static int16_t tags[512],pages[CACHE_PAGES];
static unsigned age[CACHE_PAGES],tick;
static long sample_offset;
void pcm_init(void *file){
    source=file;sample_offset=ftell(source);
    memset(tags,-1,sizeof tags);memset(pages,-1,sizeof pages);
}
static inline byte read_sample(unsigned pos){
    unsigned page=pos>>12;
    int slot=tags[page];
    if(slot<0){
        slot=0;
        for(int i=1;i<CACHE_PAGES;i++)if(age[i]<age[slot])slot=i;
        if(pages[slot]>=0)tags[pages[slot]]=-1;
        if(fseek(source,sample_offset+page*4096,SEEK_SET)||
           fread(pcm+4096*slot,1,4096,source)!=4096)return 0;
        pages[slot]=page;tags[page]=slot;
    }
    age[slot]=++tick;
    return pcm[4096*slot+(pos&4095)];
}
#else
static inline byte read_sample(unsigned pos){return pcm[pos];}
#endif
static int armed,sbank=2;
#if ASTERIX
static int nmi_budget;
#endif
static byte reg[48],active;
typedef struct {unsigned start,size,rate,offset,decoded;int value;} channel;
static channel chan[4];
static void update(int i){
    byte *p=reg+8+i*8;
    channel *c=&chan[i];
    c->start=p[4]+256*p[5]+65536*p[6];
    c->size=p[2]+256*p[3];
    unsigned pitch=p[0]+256*(p[1]&15);
    c->rate=(ASTERIX?16384000:14661816)/(4096-pitch); // 3.579545 MHz, 16 kHz, Q16
}
static void writepcm(unsigned r,byte v){
    if(r<4)latch[r]=v;
    if(r==40){
        for(int i=0;i<4;i++)if((reg[40]^v)&(1<<i)){
            if((v>>i)&1){
                chan[i].offset=chan[i].decoded=chan[i].value=0;
                active|=1<<i;
#if BENCH
                voices++;
#endif
            }else active&=~(1<<i);
        }
    }
    reg[r]=v;
    if(r>=8&&r<40)update((r-8)/8);
}
int arcade_zread(unsigned a){
    if(a<(ASTERIX?0xf000:32768))return zrom[a];
    if(a<49152)return zrom[(sbank<<14)+(a&16383)];
    if(a>=0xf000&&a<0xf800)return zr[a&2047];
    if(a==0xf801){
        int status=YM2151ReadStatus(0);
        if(!(status&2)&&z80_get_pc()==(ASTERIX?0x79a:0xb40))z80_ICount=0;
        return status;
    }
    if(ASTERIX){
        if(a<0xfa00||a>=0xfa30)return 0;
        a+=0x200;
    }
    if(a>=0xfc00&&a<0xfc04)return latch[a&3];
    if(a==0xfc29)return active;
    if(a==0xfc2e&&(reg[47]&1)){
        unsigned addr=chan[0].start+(chan[0].offset>>16);
        chan[0].offset+=65536;
        return addr<PCM_LENGTH?read_sample(addr):0;
    }
    if(a>=0xfc00&&a<0xfc30)return reg[a&63];
    return 0;
}
void arcade_zwrite(unsigned a,unsigned v){
    if(a>=0xf000&&a<0xf800)zr[a&2047]=v;
    else if(a==(ASTERIX?0xfe00:0xf800))select_reg=v;
    else if(a==0xf801)fmwrite(v);
    else if(a==(ASTERIX?0xfc00:0xfa00)){z80_set_nmi_line(0);armed=1;
#if ASTERIX
        // End this execution slice in the NOP window. The NMI handler
        // writes A to (HL), which still points at the PCM key-on port.
        nmi_budget=z80_ICount>0?z80_ICount:0;
        z80_ICount=0;
#endif
    }
    else if((a&0xff00)==(ASTERIX?0xfa00:0xfc00)&&(a&255)<48)writepcm(a&63,v);
    else if(a==0xfe00)sbank=v&7;
}
static int samples(void){
    static const int dif[]={0,1,4,9,16,25,36,49,-64,-49,-36,-25,-16,-9,-4,-1};
    int sum=0;
    for(int i=0;i<4;i++)if((active>>i)&1){
        channel *c=&chan[i];
        if((c->offset>>16)>=c->size){
            if(!((reg[42]>>i)&1)){active&=~(1<<i);continue;}
            c->offset=c->decoded=c->value=0;
        }
        if(c->start+(c->offset>>16)>=PCM_LENGTH){active&=~(1<<i);continue;}
        if((reg[42]>>(4+i))&1){
            while(c->decoded<=(c->offset>>15)){
                unsigned j=c->decoded++;
                int d=(read_sample(c->start+(j>>1))>>(j&1?0:4))&15;
                c->value=(c->value*62>>6)+dif[d];
                if(c->value>127)c->value=127;if(c->value< -128)c->value=-128;
            }
            c->offset+=c->rate/2;
        }else{
            c->value=(int8_t)read_sample(c->start+(c->offset>>16));c->offset+=c->rate;
        }
        sum+=c->value*(reg[15+i*8]&127);
    }
    return reg[47]&2?sum:0;
}
