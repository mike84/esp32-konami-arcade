"""Stage the cabinet's Konami arcade emulators using MAME2000 CPU and sound cores."""
from pathlib import Path
import sys,re,subprocess
game=args.game
assert game in ['tmnt','simpsons','asterix']
root=sources['mame-src']/'src'
assert subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip()=='181b42e5da0d2f0c7a2e59244f23633ed594de2e'
base=Path(__file__).parent
def put(path,s):
    p=app/path
    p.parent.mkdir(exist_ok=True,parents=True)
    if isinstance(s,str):s=s.encode()
    if not p.exists() or p.read_bytes()!=s:p.write_bytes(s)
put('CMakeLists.txt','''cmake_minimum_required(VERSION 3.16)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project('''+game+')\n')
put('components/konami/linker.lf','''[scheme:k_ext]
entries:
    bss -> extern_ram
    common -> extern_ram
[mapping:k]
archive: libkonami.a
entries:
    * (k_ext)
''')
def core(name,s):put('components/konami/'+name,s)
def read(name):return (name if isinstance(name,Path) else root/name).read_text(encoding='latin1')
core('osd_cpu.h',read('osd_cpu.h'))
core('retro_inline.h','#define INLINE inline\n')
for h in ['state','osinline','memory','driver']:core(h+'.h','#include "cpuintrf.h"\n')
for cpu in ['z80','m68000' if game!='simpsons' else 'konami']:
    for f in (root/'cpu'/cpu).glob('*'):
        if f.suffix not in ('.h','.c') or f.stem in ['m68kmame','m68000','z80dasm','z80daa']:continue
        s=read(f)
        if f.name=='konamops.c':s=s.replace('t=(t&0x80)|(t>>=1);','t=(t&0x80)|(t>>1);')
        if f.name=='m68kops.c':s=s.replace('(!instr & 0x20)','(!(instr & 0x20))').replace('ostruct->cycles[k] + ((((j','ostruct->cycles[0] + ((((j')
        if f.name=='m68kconf.h':
            s=re.sub(r'(M68K_(?:COMPILE_FOR_MAME|EMULATE_010|EMULATE_EC020|EMULATE_020)\s+)OPT_ON',r'\1OPT_OFF',s)
        if f.name=='z80.c':
            s='#define SOUND_CPU\n'+s[:s.index('void z80_state_save')]
        if f.name=='konami.c':
            s=s[:s.index('static void state_save')]+s[s.index('#include "konamtbl.c"'):]
        core(f.name,s)
for name in ['ym2151.c','ym2151.h']:
    core(name,read('sound/'+name).replace('#define USE_MAME_TIMERS',''))
core('config.h','#define ASTERIX '+str(int(game=='asterix'))+'\n'+('#define TURTLES 1\n' if game=='tmnt' else '#define TURTLES 0\n')+('#define BENCH 1\n' if '--test' in sys.argv else '#define BENCH 0\n'))
if game in ('simpsons','asterix'):
    from zipfile import ZipFile
    with ZipFile(args.rom_dir/('asterixaad.zip' if game=='asterix' else 'simpsons4pa.zip')) as z:
        nv,=[z.read(e) for e in z.infolist() if e.CRC==(0xbcca86a7 if game=='asterix' else 0xec3f0449)]
        assert len(nv)==128
        core('eeprom.inc',','.join(map(str,nv)))
for f in base.glob('*.[ch]'):
    if f.name=='host.c':put('main/host.c',f.read_bytes())
    else:core(f.name,f.read_bytes())
inc='m68kcpu.c m68kops.c m68kopac.c m68kopdm.c m68kopnz.c' if game!='simpsons' else 'konami.c'
extra=' '.join(f.name for f in base.glob('*.c') if f.name!='host.c')
core('CMakeLists.txt','''idf_component_register(SRCS '''+inc+' '+extra+''' z80.c ym2151.c INCLUDE_DIRS . REQUIRES esp_timer esp_psram LDFRAGMENTS linker.lf)
target_compile_options(@{COMPONENT_LIB} PRIVATE -fsigned-char -fwrapv -fno-strict-aliasing -Wno-error -Wno-format -Wno-unused-const-variable -Wno-unused-function -Wno-misleading-indentation)
set_source_files_properties(ym2151.c video.c board.c audio.c PROPERTIES COMPILE_OPTIONS "-O3")
'''.replace('@{',chr(36)+'{'))
