#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "osd_cpu.h"
#include "retro_inline.h"
#define CLEAR_LINE 0
#define ASSERT_LINE 1
typedef struct {void(*reset)(int);int(*interrupt_entry)(int);void(*interrupt_reti)(int);int irq_param;} Z80_DaisyChain;
#define Z80_MAXDAISY 4
#define Z80_INT_REQ 1
#define Z80_INT_IEO 2
#define REG_PREVIOUSPC -1
#define REG_SP_CONTENTS -2
#define change_pc16(x) ((void)0)
#define change_pc(x) ((void)0)
#define logerror(...) ((void)0)
#define cpu_readport(x) 255
#define cpu_writeport(x,y) ((void)0)
typedef void (*mem_write_handler)(int,int);
#ifdef SOUND_CPU
#define cpu_readmem16 arcade_zread
#define cpu_writemem16 arcade_zwrite
#else
#define cpu_readmem16 arcade_kread
#define cpu_writemem16 arcade_kwrite
#endif
#define cpu_readop(a) cpu_readmem16(a)
#define cpu_readop_arg(a) cpu_readmem16(a)
int cpu_readmem16(unsigned a);
void cpu_writemem16(unsigned a,unsigned v);
