/* Synthetic SDL window test. Run with SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy. */
#include <assert.h>
#include "../source/portable/front/window_sdl.c"
int main(void)
{
    assert(window_open());
    const uint32_t image[] = {0xffffff,0xffffff,0xffffff,0xffffff};
    window_set_resolution(1);
    window_set_picture(PICTURE_FULL);
    window_set_filter(FILTER_LINEAR);
    window_set_scanlines(SCANLINES_STRONG);
    show_picture(image,2,2);
    assert(texture && texture_width==2);
    SDL_ScaleMode mode;
    assert(!SDL_GetTextureScaleMode(texture,&mode) && mode==SDL_ScaleModeLinear);
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    assert(w==640 && h==480);
    uint32_t sample[2];
    SDL_Rect area={0,0,1,2};
    assert(!SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_RGB888,sample,4));
    assert((sample[0]&0xffffff)==0xffffff);
    assert((sample[1]&0xffffff)>=0x7e7e7e && (sample[1]&0xffffff)<=0x808080);
    window_set_filter(FILTER_NEAREST);
    assert(!SDL_GetTextureScaleMode(texture,&mode) && mode==SDL_ScaleModeNearest);
    window_set_scanlines(SCANLINES_OFF);
    show_picture(image,2,2);
    assert(!SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_RGB888,sample,4));
    assert((sample[1]&0xffffff)==0xffffff);
    SDL_Event e={0};
    e.type=SDL_KEYDOWN; e.key.keysym.sym=SDLK_F3; SDL_PushEvent(&e);
    e.key.keysym.sym=SDLK_F4; SDL_PushEvent(&e);
    e.key.keysym.sym=SDLK_F5; SDL_PushEvent(&e);
    struct WindowInput input=window_input();
    assert(input.next_filter && input.next_scanlines && input.next_resolution);
    window_close();
    puts("PASS: SDL real renderer scanlines, filter switching, resolution and hotkeys");
}
