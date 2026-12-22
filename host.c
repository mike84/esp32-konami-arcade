#include "esp_board.h"
#include "esp_touch.h"
#include "display.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "arcade_hw.h"
#include "esp_vfs_fat.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "arcade.h"
#include "font8x8.h"
extern void cabinetStart(void);
extern uint16_t cabinetKeys(void);
static uint16_t *strips[2],*screen,*pending;
static i2s_chan_handle_t dac;
static void sound(void *arg){
    int16_t out[512];
    for(;;){
        mix(out);
        size_t done;
        arcadeScale(out,sizeof out);        ESP_ERROR_CHECK(i2s_channel_write(dac,out,sizeof out,&done,portMAX_DELAY));
    }
}
static int audio_open(int rate){
    i2s_chan_config_t cfg=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&cfg,&dac,NULL));
    i2s_std_config_t fmt={
      .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(rate),
      .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
      .gpio_cfg={.mclk=ARCADE_MCLK,.bclk=ARCADE_BCLK,.ws=ARCADE_WS,.dout=ARCADE_DOUT,.din=I2S_GPIO_UNUSED}
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(dac,&fmt));
    ESP_ERROR_CHECK(i2s_channel_enable(dac));
    boardAudioCodecInit();
    return xTaskCreatePinnedToCore(sound,"audio",8192,NULL,9,NULL,0)==pdPASS;
}
static TaskHandle_t lcd;
static SemaphoreHandle_t ready;
static void panel(void *arg){
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        displaySetWindow(8,H);
        bool overlay=touchOverlayVisible();
        for(int y=0;y<H;y+=8){
            if(y>=16)displayWaitOne();
            uint16_t *dst=strips[(y/8)&1];
            for(int j=0;j<8;j++){
                memcpy(dst+j*320+16,pending+(y+j)*W,W*2);
                if(overlay)touchDrawOverlay(dst+j*320,y+j+8);
            }
            displaySendPixels(dst,2560,y==H-8);
        }
        displayWaitAll();xSemaphoreGive(ready);
    }
}
#if BENCH
static void shot(int n){
    const char *dig="0123456789abcdef";
    for(int y=0;y<H/2;y++){
        char line[W+1];
        for(int x=0;x<W/2;x++){
            int c=__builtin_bswap16(pending[y*2*W+x*2]);
            int v=((c>>8)&224)|((c>>6)&28)|((c>>3)&3);
            line[x*2]=dig[v>>4];line[x*2+1]=dig[v&15];
        }
        line[W]=0;printf("SHOT%d %d %s\n",n,y,line);
    }
}
#endif
static byte *load(FILE*f,size_t n,int internal){
    byte *p=heap_caps_calloc(1,n,internal?MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT:MALLOC_CAP_SPIRAM);
    if(!p&&internal)p=heap_caps_calloc(1,n,MALLOC_CAP_SPIRAM);
    if(!p||(f&&fread(p,1,n,f)!=n)){
        printf("Arcade load failed %u free %u\n",n,(unsigned)esp_get_free_heap_size());vTaskDelay(1000);esp_restart();
    }
    return p;
}
static void instructions(void){
    const char *line[]={
        "",ASTERIX?"ASTERIX":TURTLES?"TMNT":"THE SIMPSONS","",
        "L   INSERT COIN","START   PLAY","","A ATTACK    B JUMP",
        "R   BOTH BUTTONS","",ASTERIX?"CHOOSE HERO":"HOLD WITH COIN",ASTERIX?"LEFT OR RIGHT":"1 LEFT      2 UP",
        ASTERIX?"A TO CONFIRM":"3 RIGHT     4 DOWN","","LOADING...",""
    };
    displaySetWindow(0,240);
    for(int y=0;y<240;y+=8){
        if(y>=16)displayWaitOne();
        uint16_t *p=strips[(y/8)&1];
        const char *s=line[y/16];
        int x0=160-8*strlen(s);
        memset(p,0,5120);
        for(int j=0;j<8;j++)for(int i=0;s[i];i++){
            byte bits=font8x8_basic[(int)s[i]][((y+j)&15)/2];
            for(int b=0;b<8;b++)if(bits&(1<<b)){
                int off=j*320+x0+i*16+2*b;
                p[off]=p[off+1]=y<32||y>=208?0xe0ff:y/16==9?0xff07:0xffff;
            }
        }
        displaySendPixels(p,2560,y==232);
    }
    displayWaitAll();
    memset(strips[0],0,5120);memset(strips[1],0,5120);
}
static void game(void *arg){
    instructions();
    FILE*f=fopen(ASTERIX?"/sd/roms/dos/ASTERIX.KON":TURTLES?"/sd/roms/dos/TMNT.KON":"/sd/roms/dos/SIMPSONS.KON","rb");
    if(!f){printf("Missing arcade ROM pack\n");vTaskDelay(1000);esp_restart();}
    screen=(uint16_t*)load(NULL,W*H*2,1);
    ram=load(NULL,ASTERIX?32768:16384,1);video=load(NULL,ASTERIX?17*4096:16384,!ASTERIX);
    sprites=load(NULL,8192,1);palette=load(NULL,4096,1);
    pending=(uint16_t*)load(NULL,W*H*2,0);
    rom=load(f,TURTLES?0x60000:0x80000,0);
    zrom=load(f,ASTERIX?65536:TURTLES?32768:131072,0);
    tiles=load(f,1048576,0);objects=load(f,TURTLES?2097152:4194304,0);
 #if ASTERIX
    pcm=load(NULL,524288,0);pcm_init(f);
 #else
    pcm=load(f,TURTLES?786432:1310720,0);
    fclose(f);
 #endif
    initcpu();soundinit();
    if(!audio_open(RATE))abort();
    int64_t next=esp_timer_get_time();
    unsigned n=0;
    int early_coin=0;
    const unsigned coin_ready=TURTLES?1050:840;
#if BENCH
    int64_t last=next,ct=0,rt=0;
    int prev=0,drawn=0;
    printf("AR memory %p %p %p %p free %u\n",screen,ram,video,zrom,heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
#endif
    for(;;){
        int k=cabinetKeys();
#if BENCH
        if(n>=690&&n<705)k|=512|32;
        if(n>=1120&&n<1132)k|=512;
        if(n>=200&&n%60<10)k|=64;
        if(ASTERIX&&n>=1030&&n<1045)k|=32;
        if(n>=1200)k|=32|(n%16<8?256:0)|(n%130<12?128:0);
        int64_t t=esp_timer_get_time();
#endif
        // Remember a credit entered during the boards' power-on tests.
        if(n<coin_ready){
            if((k&512)&&!early_coin)early_coin=k&(512|16|8|32|2);
            k&=~512;
        }else if(early_coin&&n<coin_ready+8)k|=early_coin;
        unsigned pc=stepframe(k);
        if(n<(TURTLES?535:480)){
            // Keep instructions visible until the original RAM test ends.
            // Allow the sound CPU to finish its independent startup first.
            if(!TURTLES&&n<210){
                next+=16667;
                int64_t wait=next-esp_timer_get_time();
                if(wait>1000)vTaskDelay(wait/1000);
            }else next=esp_timer_get_time();
            n++;
            continue;
        }
        (void)pc;
#if BENCH
        ct+=esp_timer_get_time()-t;
        int capture=n==800||n==1750||n==2220||(ASTERIX&&(n==1170||n==2740));
#else
        int capture=0;
#endif
        // Keep simulation at 60 Hz even when the display or a busy
        // sprite layer takes longer than one frame.
        static unsigned drawn_at;
        if(capture||((n-drawn_at>=2)&&(esp_timer_get_time()<next+(ASTERIX?9000:13000)||n-drawn_at>=5))){
            drawn_at=n;
#if BENCH
            t=esp_timer_get_time();
#endif
            render(screen);
            xSemaphoreTake(ready,portMAX_DELAY);
            memcpy(pending,screen,W*H*2);
            xTaskNotifyGive(lcd);
#if BENCH
            rt+=esp_timer_get_time()-t;drawn++;
            if(capture)shot(n);
#endif
        }
        n++;
        int64_t now=esp_timer_get_time();
#if BENCH
        if(now-last>=1000000){
            printf("AR %u +%u/%d pc%x z%x ctl%x cpu%d gfx%d audio%u peak%u fm%u fx%u free%u\n",
                n,n-prev,drawn,pc,zpc,control,(int)(ct/(n-prev)),(int)(rt/(drawn?drawn:1)),audiocount,peak,fm,voices,(unsigned)esp_get_free_heap_size());
            prev=n;last=now;ct=rt=drawn=audiocount=peak=0;
        }
#endif
        next+=16667;
        if(next>now+1000)vTaskDelay((next-now)/1000);
        if(next<now-(ASTERIX?75000:34000))next=now;
    }
}
void app_main(void){
    boardInit();cabinetStart();
    displayInit();boardBacklightOn();
    for(int i=0;i<2;i++){
        strips[i]=heap_caps_malloc(320*8*2,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
        if(!strips[i])abort();
        memset(strips[i],0,5120);
    }
    sdmmc_host_t host=SDMMC_HOST_DEFAULT();
    host.flags=SDMMC_HOST_FLAG_1BIT;
    sdmmc_slot_config_t s=SDMMC_SLOT_CONFIG_DEFAULT();
    s.width=1;s.clk=ARCADE_CLK;s.cmd=ARCADE_CMD;s.d0=ARCADE_D0;
    s.flags|=SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    esp_vfs_fat_sdmmc_mount_config_t cfg={.max_files=12};
    sdmmc_card_t *card;
    if(esp_vfs_fat_sdmmc_mount("/sd",&host,&s,&cfg,&card)!=ESP_OK)esp_restart();
    ready=xSemaphoreCreateBinary();
    if(!ready||xTaskCreatePinnedToCore(panel,"lcd",4096,NULL,ASTERIX?10:7,&lcd,0)!=pdPASS)abort();
    xSemaphoreGive(ready);
    if(xTaskCreatePinnedToCore(game,"arcade",16384,NULL,5,NULL,1)!=pdPASS)abort();
}
