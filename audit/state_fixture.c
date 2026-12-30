#include <stdio.h>
#include <assert.h>
#include SOURCE_MAIN
static int stopped;
static int paused;
static int chosen;
static unsigned value;
static void start_game(int number){chosen=number; value=0;}
static int run_game(unsigned buttons,uint32_t *picture,int16_t *sound) {
    (void)buttons; (void)sound; picture[0]=0x1234; return 1;
}
static int visit_game(Visit *visit){visit(&value,sizeof value);return 1;}
const struct Game games[] = {
    {.title="Synthetic A",.number=0,.width=4,.height=4,.start=start_game,.run_frame=run_game,.visit_state=visit_game},
    {.title="Synthetic B",.number=1,.width=2,.height=2,.start=start_game,.run_frame=run_game,.visit_state=visit_game},
    {0}
};
void coroutine_stop(void){++stopped;}
void launcher_start(void){}
const struct Game *launcher_run_frame(unsigned buttons,uint32_t *picture){(void)buttons;(void)picture;return 0;}
void pause_draw(uint32_t *picture,int w,int h,int choice){(void)picture;(void)w;(void)h;(void)choice;paused++;}
int main(void) {
    static uint8_t state[SAVE_SIZE+128];
    uint32_t picture[16]={0}; int16_t sound[8]={0};
    running=&games[0]; value=42;
    if(!collection_store_state(state))return 2;
    running=&games[1]; last_frame=(struct Frame){2,2,1};
    last_picture[0]=0xDEAD; pause_window.before=0;
    struct StateHead *header=(void*)state;
    header->version++;
    assert(!collection_restore_state(state) && running==&games[1] && !stopped);
    header->version--;
    assert(collection_restore_state(state));
    struct Frame f=collection_run_frame(K_SELECT,picture,sound);
    assert(value==42 && chosen==0 && stopped==1 && !paused && f.width==4 && f.height==4 && picture[0]==0x1234);
    collection_run_frame(K_SELECT,picture,sound);
    assert(!paused);
    collection_run_frame(0,picture,sound);
    collection_run_frame(K_SELECT,picture,sound);
    assert(paused==1);
    printf("PASS: Restored value=%u game=%d stop calls=%d paused=%d frame=%dx%d pixel=%x\n",value,chosen,stopped,paused,f.width,f.height,picture[0]);
    return 0;
}
