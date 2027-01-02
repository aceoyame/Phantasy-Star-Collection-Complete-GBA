#!/usr/bin/env python3
"""Compile the actual scene copy calls against synthetic buffers, no game data."""
import pathlib, re, subprocess, tempfile, hashlib, sys
def run(src, expect):
    raw=src.read_bytes()
    s=raw.decode()
    defines='\n'.join(re.search(r'^#define '+name+r'\b.*$',s,re.M).group(0) for name in ('TILES','OTHER_MAPS','KEPT_TILES','KEPT_MAPS'))
    named='KEPT_TILES_TAIL' in s
    if named:
        defines+='\n'+re.search(r'^#define KEPT_TILES_TAIL\b.*$',s,re.M).group(0)
        defines+='\n'+re.search(r'enum \{ WORDS_PER_TILE.*?\};',s,re.S).group(0).replace('WORDS_PER_TILE = 16, HIGH_TILE = 0x280, OTHER_MAPS_WORDS = 3072,','')
        defines+='\n'+re.search(r'typedef char scene_backup_fits\[.*?;',s,re.S).group(0)
    copy=re.search(r'static void copy16\(.*?\n}',s,re.S).group(0)
    def calls(fn):
        body=re.search(r'\b'+fn+r'\(void\)\s*\{(.*?)\n}',s,re.S).group(1)
        return '\n'.join(re.findall(r'(?m)^\s*copy16\(.*?\);',body))
    source=r'''
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef uint16_t u16;
enum { ART_LOW_TILES=0x126, WORDS_PER_TILE=16, OTHER_MAPS_WORDS=3072 };
''' + defines + '\n' + copy + '\nstatic void save(void){\n'+ calls('sc_open')+'\n}\nstatic void restore(void){\n'+calls('put_back')+'\n}\n'+r'''
static uint32_t prng=0x12345678;
static unsigned randword(void) { prng ^= prng<<13; prng ^= prng>>17; prng ^= prng<<5; return prng; }
static void fill(void *ptr,size_t len) { unsigned char *p=ptr; for(size_t i=0;i<len;i++) p[i]=randword(); }
static void map_region(uintptr_t start,size_t n) {
    if(mmap((void*)start,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==MAP_FAILED){perror("mmap");exit(2);}
}
int main(void){
    map_region(0x02030000,0x10000); map_region(0x06008000,0x8000);
    unsigned char *ram=(unsigned char *)0x02036000;
    volatile uint32_t *flag=(volatile uint32_t *)0x02038000;
    unsigned char tiles[ART_LOW_TILES*32], maps[OTHER_MAPS_WORDS*2];
    unsigned char before[0x4200], expected[0x4200];
    unsigned fail_flag=0, fail_tile=0,fail_map=0,fail_guard=0;
    for(unsigned i=0;i<10000;i++){
        fill(ram,sizeof before); fill(tiles,sizeof tiles); fill(maps,sizeof maps);
        memcpy((void*)TILES(1),tiles,sizeof tiles); memcpy((void*)OTHER_MAPS,maps,sizeof maps);
        uint32_t original=*flag;
        memcpy(before,ram,sizeof before);
        memcpy(expected,before,sizeof expected);
        memcpy(expected,tiles,0x2000);
        memcpy(expected+0x2004,tiles+0x2000,sizeof tiles-0x2000);
        memcpy(expected+0x2500,maps,sizeof maps);
        save();
        fail_flag+=(*flag!=original);
        fail_guard+=(memcmp(ram,expected,sizeof before)!=0);
        // The scene can run for many frames and the IRQ-owned word may legitimately change.
        *flag=randword(); uint32_t current=*flag;
        memset((void*)TILES(1),0xbb,sizeof tiles); memset((void*)OTHER_MAPS,0xcc,sizeof maps);
        restore();
        fail_flag+=(*flag!=current);
        fail_tile+=(memcmp((void*)TILES(1),tiles,sizeof tiles)!=0);
        fail_map+=(memcmp((void*)OTHER_MAPS,maps,sizeof maps)!=0);
    }
    printf("cycles=10000 flag_mismatches=%u tile_mismatches=%u map_mismatches=%u backup_layout_mismatches=%u\n",fail_flag,fail_tile,fail_map,fail_guard);
    return !!(fail_flag||fail_tile||fail_map||fail_guard);
}
'''
    with tempfile.TemporaryDirectory() as d:
        c=pathlib.Path(d)/'test.c'; exe=pathlib.Path(d)/'test'
        c.write_text(source)
        subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror',str(c),'-o',str(exe)],check=True)
        p=subprocess.run([str(exe)],capture_output=True,text=True)
        print(src.name,hashlib.sha256(raw).hexdigest(),p.stdout.strip(), 'exit',p.returncode, flush=True)
        if p.stderr: print(p.stderr)
        assert p.returncode == expect
if __name__=='__main__':
    if len(sys.argv) == 3:
        run(pathlib.Path(sys.argv[1]), 1)  # optional negative control
        run(pathlib.Path(sys.argv[2]), 0)
    else:
        run(pathlib.Path(__file__).resolve().parents[1] / 'source/ingame/scene_screen.c', 0)
