#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "scale.h"
#include "second_screen.h"

static uint16_t pixels[400*240], lower[320*240];
static uint16_t at(int x,int y) { return pixels[x*240+239-y]; }
int main(void)
{
    struct Scaler s = {0};
    int x,y,w,h;
    picture_place(400,240,240,160,PICTURE_4_3,&x,&y,&w,&h);
    assert(x==40 && y==0 && w==320 && h==240);
    picture_place(400,240,240,160,PICTURE_FULL,&x,&y,&w,&h);
    assert(x==0 && w==400 && h==240);
    picture_place(256,192,320,224,PICTURE_EXACT,&x,&y,&w,&h);
    assert(w==256 && h==179);
    picture_place(960,720,320,224,PICTURE_EXACT,&x,&y,&w,&h);
    assert(w==960 && h==672);
    const uint32_t solid[] = {0xffffff,0xffffff,0xffffff,0xffffff};
    for(int mode=0;mode<PICTURE_MODES;mode++)
        for(int filter=0;filter<FILTER_MODES;filter++)
            for(int res=0;res<HANDHELD_RESOLUTIONS;res++)
                for(int scan=0;scan<SCANLINE_MODES;scan++){
                    memset(pixels,0,sizeof pixels);
                    assert(scaler_prepare_display(&s,400,240,2,2,mode,filter,scan,res));
                    assert(!scaler_prepare_display(&s,400,240,2,2,mode,filter,scan,res));
                    scaler_draw(&s,solid,pixels,0,s.width);
                    assert(s.left>=0 && s.top>=0 && s.left+s.width<=400 && s.top+s.height<=240);
                    assert(at(s.left,s.top)==0xffff);
                    assert(at(s.left,s.top+1)==(scan==0?0xffff:scan==1?0xbdf7:0x7bef));
                    if(s.left) assert(!at(s.left-1,s.top));
                }
    const uint32_t pattern[] = {0x0000ff,0xff0000,0x0000ff,0xff0000};
    scaler_prepare_display(&s,400,240,2,2,PICTURE_FULL,FILTER_NEAREST,0,0);
    scaler_draw(&s,pattern,pixels,0,s.width);
    assert(at(199,0)==0xf800 && at(200,0)==0x001f);
    scaler_prepare_display(&s,400,240,2,2,PICTURE_FULL,FILTER_LINEAR,0,0);
    scaler_draw(&s,pattern,pixels,0,s.width);
    assert(at(199,0)!=0xf800 && at(199,0)!=0x001f);
    assert(at(0,0)==0xf800 && at(399,0)==0x001f);
    assert(scanline_alpha(SCANLINES_LIGHT,0)==0 && scanline_alpha(SCANLINES_LIGHT,1)==64);
    assert(scanline_alpha(SCANLINES_STRONG,1)==128);
    struct SecondScreen second={0};
    assert(second_screen_touch(&second,4,226)==TOUCHED_PICTURE);
    assert(second_screen_touch(&second,110,226)==TOUCHED_LIGHT);
    second.show_display=1; second.picture_mode="4:3"; second.filter_name="LINEAR";
    second.scanline_name="LIGHT"; second.resolution_name="320X240";
    second_screen_draw(&second,lower);
    for(int i=0;i<4;i++){
        assert(second_screen_touch(&second,40,40+38*i)==(enum Touched)(TOUCHED_SCALE+i));
        assert(second_screen_touch(&second,20,70+38*i)==TOUCHED_NOTHING);
    }
    assert(second_screen_touch(&second,4,225)==TOUCHED_PICTURE);
    assert(second_screen_touch(&second,216,225)==TOUCHED_QUIT);
    puts("PASS: 108 scaler setting combinations, viewport bounds, scanline colors, nearest/linear, 3DS display controls");
}
