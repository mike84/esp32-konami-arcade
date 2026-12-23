// K056832 tile pages and buffered K053245 objects for the AAD board.
static inline unsigned tr(int i){return be(tile_regs+2*i);}
static void plane(int n,int base,int limit){
    int row=(tr(8+n)>>3)&3,col=(tr(12+n)>>3)&3;
    int rows=(tr(8+n)&3)+1,cols=(tr(12+n)&3)+1;
    int mode=(tr(5)>>(2*n))&3;
    unsigned scrollpage=((tr(24)>>1)&12)|(tr(24)&3);
    int bank[4];
    for(int i=0;i<4;i++)bank[i]=(((tr(28)>>(4*i))&15)|((control&32)>>1))<<10;
    for(int y=0;y<H;){
        int sy=(y+16+tr(16+n))%(rows*256);
        int count=8-(sy&7),dx=tr(20+n);
        if(!(mode&1)){
            int line=mode==2?(sy&248):(sy&255);
            dx=be(video+scrollpage*4096+n*1024+2*line);
            if(!mode)count=1;
        }
        if(count>H-y)count=H-y;
        int sx=(dx+23-n*2)%(cols*512);
        int pg=((row+(sy>>8))&3)*4;
        for(int x=-(sx&7),ax=sx&~7;x<W;x+=8,ax+=8){
            if(ax>=cols*512)ax=0;
            int page=pg+((col+(ax>>9))&3);
            int code=be(video+4096*page+(sy&248)*16+((ax&511)>>3)*2);
            int id=(code&1023)|bank[(code>>10)&3];
            if((blank[id>>5]>>(id&31))&1)continue;
            const byte *p=tiles+id*32+4*(sy&7);
            const uint16_t *pal=colours+16*((base+(code>>13))&127);
            for(int j=0;j<count;j++,p+=4){
                uint32_t bits=*(const uint32_t*)p;
                if(!bits)continue;
                uint16_t *dst=screen+(y+j)*W;
                byte *mask=coverage+(y+j)*W;
                if(x>=0&&x<=W-8){
                    #define DOT(i,b) do{unsigned v=(bits>>(b))&15;if(v){dst[x+i]=pal[v];if(limit>=0)mask[x+i]=limit;}}while(0)
                    if(code&4096){
                        DOT(0,16);DOT(1,20);DOT(2,24);DOT(3,28);
                        DOT(4,0);DOT(5,4);DOT(6,8);DOT(7,12);
                    }else{
                        DOT(0,12);DOT(1,8);DOT(2,4);DOT(3,0);
                        DOT(4,28);DOT(5,24);DOT(6,20);DOT(7,16);
                    }
                    #undef DOT
                    continue;
                }
                for(int k=x<0?-x:0;k<8&&k+x<W;k++){
                    int u=k^((code&4096)?7:0);
                    int pen=(p[(u>>1)^1]>>(u&1?0:4))&15;
                    if(pen){dst[x+k]=pal[pen];if(limit>=0)mask[x+k]=limit;}
                }
            }
        }
        y+=count;
    }
}
static void draw_objects(void){
    for(int i=127;i>=0;i--){
        if(order[i]<0)continue;
        const byte *p=sprites+4096+order[i];
        int c=be(p+12);
        object_priority=(c&224)>>2;
        int raw=be(p+2);
        int id=(raw&0xfe1)|((raw&16)>>2)|((raw&8)<<1)|((raw&4)>>1)|((raw&2)<<2);
        id|=((spritebank>>(3*((raw>>12)&3)))&7)<<12;
        int w=1<<(p[0]&3),h=1<<((p[0]>>2)&3);
        int zy=be(p+8),zx=(p[0]&64)?zy:be(p+10);
        if(zx>8192||zy>8192)continue;
        zx=zx?(4194304+zx/2)/zx:8388608;zy=zy?(4194304+zy/2)/zy:8388608;
        int ox=(be(p+6)+be(regs)-6)&1023;
        int oy=(-((int)be(p+4)+(int)be(regs+2)+6))&1023;
        if(ox>=768)ox-=1024;
        if(oy>=640)oy-=1024;
        ox-=zx*w>>13;oy-=zy*h>>13;
        for(int j=0;j<h;j++)for(int k=0;k<w;k++){
            int x=(k*zx+2048)>>12,y=(j*zy+2048)>>12;
            int fx=(c&256)?2*k>=w:!!(p[0]&16),fy=!!(p[0]&32);
            if(c&512)fy^=2*j<h;
            int index=(id&~63)|((id+(fx?w-1-k:k)+8*(fy?h-1-j:j))&63);
            cell(ox+x,oy+y,((zx*(k+1)+2048)>>12)-x,((zy*(j+1)+2048)>>12)-y,
                 fx,fy,index,((prio[9]&12)<<3)+(c&31),c&128);
        }
    }
}
void render(uint16_t *dst){
    if(!screen)init_tiles();
    screen=dst;
    for(int i=0;i<2048;i++){
        int v=be(palette+i*2);
        colours[i]=__builtin_bswap16(((v&31)<<11)|((v&992)<<1)|((v>>10)&31));
    }
    memset(order,-1,sizeof order);
    for(int i=2032;i>=0;i-=16)if(sprites[4096+i]&128)order[sprites[4097+i]&127]=i;
    int base[]={(prio[9]&3)*32,(prio[9]&48)*2,(prio[10]&7)*16,(prio[10]&56)*2};
    int layers[]={0,1,3},priority[]={prio[0],prio[2],0,prio[4]};
    for(int i=0;i<3;i++)for(int j=i+1;j<3;j++)if(priority[layers[i]]<priority[layers[j]]){
        int t=layers[i];layers[i]=layers[j];layers[j]=t;
    }
    for(int i=0;i<W*H;i++)dst[i]=colours[0];
    // The object's colour bits govern tile occlusion only. Sprite order
    // comes from the independent seven-bit Z code across all tile layers.
    int maxpri=0;
    for(int i=0;i<128;i++)if(order[i]>=0){
        int p=(sprites[4096+order[i]+13]&224)>>2;
        if(p>maxpri)maxpri=p;
    }
    memset(coverage,NO_TILE,sizeof coverage);
    for(int i=0;i<3;i++){
        int n=layers[i];
        // Skip priority writes on layers behind every active sprite.
        plane(n,base[n],priority[n]<maxpri?priority[n]:-1);
    }
    draw_objects();
    plane(2,base[2],-1);
}
