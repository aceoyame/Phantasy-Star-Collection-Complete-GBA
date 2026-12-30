#include <assert.h>
#include <sys/stat.h>
#define main application_main
#include SOURCE_MAIN
#undef main
uint8_t save_memory[SAVE_SIZE];
static void file_fill(const char *path,size_t n,int byte) {
    FILE *fp=fopen(path,"wb");assert(fp);
    for(size_t i=0;i<n;i++) assert(fputc(byte,fp)!=EOF);
    assert(!fclose(fp));
}
static void expect_size(const char *path,size_t n) {
    struct stat st;assert(!stat(path,&st));assert((size_t)st.st_size==n);
}
int main(int argc,char **argv) {
    assert(argc==3);save_files[0].path=argv[1];save_files[1].path=argv[2];
    memset(save_memory,0x17,sizeof save_memory);
    file_fill(argv[1],3,0x17);assert(!read_saves());expect_size(argv[1],3);assert(save_memory[0]==0x17);
    file_fill(argv[1],GBA_SAVE_SIZE+1,0x32);assert(!read_saves());expect_size(argv[1],GBA_SAVE_SIZE+1);
    assert(!remove(argv[1]));assert(read_saves());assert(save_memory[0]==255 && save_memory[GBA_SAVE_SIZE]==255);
    file_fill(argv[1],GBA_SAVE_SIZE,0x32);file_fill(argv[2],2,0x41);
    assert(!read_saves());assert(save_memory[0]==255);expect_size(argv[2],2);
    file_fill(argv[2],SAVE_SIZE-GBA_SAVE_SIZE,0x41);
    assert(read_saves());assert(save_memory[0]==0x32 && save_memory[GBA_SAVE_SIZE]==0x41);
    save_memory[0]=0x65;assert(write_saves());expect_size(argv[1],GBA_SAVE_SIZE);
    assert(read_saves()&&save_memory[0]==0x65);
    assert(!remove(argv[2]));assert(!mkdir(argv[2],0700));assert(!read_saves());
    assert(!remove(argv[2]));
    uint8_t out[2];file_fill(argv[2],3,7);assert(!read_file(argv[2],out,2));
    file_fill(argv[2],1,7);assert(!read_file(argv[2],out,2));
    file_fill(argv[2],2,7);assert(read_file(argv[2],out,2)&&out[0]==7&&out[1]==7);
    window_file=argv[1];
    FILE *settings=fopen(window_file,"w"); assert(settings);
    fputs("picture=1 full=1\n",settings); assert(!fclose(settings));
    read_window();
    assert(picture_mode==PICTURE_4_3 && is_full_screen==1 && filter==FILTER_NEAREST && scanlines==0 && resolution==0);
    settings=fopen(window_file,"w"); assert(settings);
    fputs("picture=2 full=0\nfilter=1 scanlines=2 resolution=3\n",settings); assert(!fclose(settings));
    read_window();
    assert(picture_mode==PICTURE_FULL && !is_full_screen && filter==FILTER_LINEAR && scanlines==SCANLINES_STRONG && resolution==3);
    settings=fopen(window_file,"w"); assert(settings);
    fputs("picture=99 full=0\nfilter=9 scanlines=-1 resolution=42\n",settings); assert(!fclose(settings));
    read_window();
    assert(picture_mode==PICTURE_FULL && filter==FILTER_LINEAR && scanlines==SCANLINES_STRONG && resolution==3);
    assert(!remove(window_file));
    puts("PASS: exact-size file reads; missing/malformed/oversized/unreadable saves; valid atomic round trip; old/new display settings");
}
