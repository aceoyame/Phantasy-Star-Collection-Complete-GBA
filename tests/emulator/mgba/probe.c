/* Headless mGBA 0.10.5 bridge. Test host only; never linked into the ROM. */
#include <mgba/flags.h>
#include <mgba/core/core.h>
#include <mgba/debugger/debugger.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/audio.h>
#include <mgba-util/vfs.h>
#include <mgba/core/log.h>
#include <mgba/core/blip_buf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct mCore* core;
static struct mDebugger debugger;
static uint32_t pixels[240*160];
static ssize_t breakpoint=-1;
static int hit;
static int profile;
static uint64_t hist[0x100000/16+0x8000/16];
static FILE* pcm;
static struct mAVStream stream;
static void quiet_log(struct mLogger* l,int c,enum mLogLevel lev,const char* f,va_list a){(void)l;(void)c;(void)lev;(void)f;(void)a;}
static struct mLogger logger={.log=quiet_log};
static void audio_frame(struct mAVStream* s,int16_t l,int16_t r){
 (void)s;if(pcm){int16_t p[2]={l,r};fwrite(p,2,2,pcm);}
}
int mg_load(const char* path,uint32_t entry){
 mLogSetDefaultLogger(&logger);
 if(core){core->deinit(core);core=NULL;}
 core=mCoreCreate(mPLATFORM_GBA);if(!core||!core->init(core))return -1;
 mCoreInitConfig(core,NULL);mCoreConfigSetDefaultIntValue(&core->config,"idleOptimization",-1);
 /* Bare mCore opts are zeroed; frontends normally supply their volume.
  * Set it explicitly or postAudioFrame silently captures all-zero PCM. */
 mCoreConfigSetDefaultIntValue(&core->config,"volume",GBA_AUDIO_VOLUME_MAX);
 mCoreConfigSetDefaultIntValue(&core->config,"mute",0);
 core->opts.volume=GBA_AUDIO_VOLUME_MAX;core->opts.mute=false;
 core->loadConfig(core,&core->config);if(!mCoreLoadFile(core,path))return -2;
 core->setVideoBuffer(core,pixels,240);core->setAudioBufferSize(core,4096);
 memset(&stream,0,sizeof(stream));stream.postAudioFrame=audio_frame;core->setAVStream(core,&stream);
 core->reset(core);GBASkipBIOS(core->board);
 memset(&debugger,0,sizeof(debugger));debugger.type=DEBUGGER_CUSTOM;
 mDebuggerAttach(&debugger,core);breakpoint=-1;hit=0;
 if(entry)core->writeRegister(core,"pc",&entry);return 0;
}
void mg_break(uint32_t a){
 if(breakpoint>=0)debugger.platform->clearBreakpoint(debugger.platform,breakpoint);
 breakpoint=-1;hit=0;debugger.state=DEBUGGER_RUNNING;
 if(a!=0xffffffffu){struct mBreakpoint bp={.address=a&~1u,.segment=-1,.type=BREAKPOINT_HARDWARE};breakpoint=debugger.platform->setBreakpoint(debugger.platform,&bp);}
}
void mg_run(int frames,uint32_t keys){
 core->setKeys(core,keys);if(hit)return;
 uint32_t end=core->frameCounter(core)+frames;
 while(core->frameCounter(core)<end){
  if(profile){
   struct ARMCore*cpu=core->cpu;uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8);uint64_t before=mTimingGlobalTime(core->timing);
   mDebuggerRun(&debugger);uint64_t cost=mTimingGlobalTime(core->timing)-before;
   if(pc>=0x08800000u&&pc<0x08900000u)hist[(pc-0x08800000u)/16u]+=cost;
   else if(pc>=0x03000000u&&pc<0x03008000u)hist[0x100000/16+(pc-0x03000000u)/16]+=cost;
  }else if(breakpoint>=0)mDebuggerRun(&debugger);else core->runLoop(core);
  if(debugger.state==DEBUGGER_PAUSED){hit=1;break;}
  /* Drain the unused resampling buffers; PCM above is the native stream. */
  if(blip_samples_avail(core->getAudioChannel(core,0))>2048){int16_t b[4096];blip_read_samples(core->getAudioChannel(core,0),b,4096,0);blip_read_samples(core->getAudioChannel(core,1),b,4096,0);}
 }
}
int mg_hit(void){return hit;}
void mg_prof(int on){profile=on;if(on)memset(hist,0,sizeof hist);}
void* mg_hist(void){return hist;}
uint32_t mg_frame(void){return core->frameCounter(core);}
uint64_t mg_cycles(void){return mTimingGlobalTime(core->timing);}
uint32_t mg_reg(int i){return ((struct ARMCore*)core->cpu)->gprs[i];}
void mg_set_reg(int i,uint32_t v){char n[8];snprintf(n,8,"r%d",i);core->writeRegister(core,n,&v);}
void mg_cpsr(uint32_t v){core->writeRegister(core,"cpsr",&v);}
uint32_t mg_rd8(uint32_t a){return core->busRead8(core,a);}
uint32_t mg_rd16(uint32_t a){return core->busRead16(core,a);}
uint32_t mg_rd32(uint32_t a){return core->busRead32(core,a);}
void mg_wr8(uint32_t a,uint32_t v){core->busWrite8(core,a,v);}
void mg_wr16(uint32_t a,uint32_t v){core->busWrite16(core,a,v);}
void mg_wr32(uint32_t a,uint32_t v){core->busWrite32(core,a,v);}
void mg_mem_read(uint32_t a,uint8_t* dst,uint32_t n){for(uint32_t i=0;i<n;i++)dst[i]=core->busRead8(core,a+i);}
void mg_mem_write(uint32_t a,const uint8_t* src,uint32_t n){for(uint32_t i=0;i<n;i++)core->busWrite8(core,a+i,src[i]);}
void* mg_pixels(void){return pixels;}
int mg_save(const char* path){size_t n=core->stateSize(core);void* b=malloc(n);int ok=core->saveState(core,b);FILE*f=fopen(path,"wb");if(!f)ok=0;else{ok=ok&&fwrite(b,1,n,f)==n;fclose(f);}free(b);return ok;}
int mg_restore(const char* path){size_t n=core->stateSize(core);void*b=malloc(n);FILE*f=fopen(path,"rb");int ok=f&&fread(b,1,n,f)==n;if(f)fclose(f);if(ok)ok=core->loadState(core,b);free(b);return ok;}
int mg_pcm(const char* path){if(pcm)fclose(pcm);pcm=path&&*path?fopen(path,"wb"):NULL;return pcm!=NULL;}

/* Test-only view of the upstream core's FIFO queue and live DMA pointer. */
uint32_t mg_fifo_state(int index) {
 struct GBA* g=core->board;struct GBAAudioFIFO* f=&g->audio.chA;
 switch(index) {
 case 0:return f->fifoRead;case 1:return f->fifoWrite;
 case 2:return f->internalRemaining;case 3:return f->internalSample;
 case 4:return g->memory.dma[1].nextSource;
 case 5:return g->memory.dma[1].source;
 default:return index>=6 && index<14 ? f->fifo[index-6] : 0;
 }
}

/* ---- CP08 additions: single-step PC/cost histogram over arbitrary ranges ---- */
static uint64_t *ph_rom,*ph_iw,*ph_ew;
void mg_pprof_init(void){
 if(!ph_rom){ph_rom=calloc(0x2000000/4,8);ph_iw=calloc(0x8000/2,8);ph_ew=calloc(0x40000/2,8);}
 memset(ph_rom,0,0x2000000/4*8);memset(ph_iw,0,0x8000/2*8);memset(ph_ew,0,0x40000/2*8);
}
void mg_pprof_steps(uint64_t n){
 struct ARMCore*cpu=core->cpu;
 for(uint64_t i=0;i<n;i++){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?2:4);uint64_t before=mTimingGlobalTime(core->timing);
  core->step(core);uint64_t cost=mTimingGlobalTime(core->timing)-before;
  if(pc>=0x08000000u&&pc<0x0a000000u)ph_rom[(pc-0x08000000u)>>2]+=cost;
  else if(pc>=0x03000000u&&pc<0x03008000u)ph_iw[(pc-0x03000000u)>>1]+=cost;
  else if(pc>=0x02000000u&&pc<0x02040000u)ph_ew[(pc-0x02000000u)>>1]+=cost;
 }
}
uint64_t mg_pprof_get(int which,uint32_t idx){return which==0?ph_rom[idx]:which==1?ph_iw[idx]:ph_ew[idx];}

/* bulk export of non-zero histogram cells: out[2*i]=address, out[2*i+1]=cost; returns count */
int mg_pprof_dump(uint64_t*out,int max){
 int n=0;
 for(uint32_t i=0;i<0x2000000/4&&n<max;i++) if(ph_rom[i]){out[2*n]=0x08000000u+(i<<2);out[2*n+1]=ph_rom[i];n++;}
 for(uint32_t i=0;i<0x8000/2&&n<max;i++) if(ph_iw[i]){out[2*n]=0x03000000u+(i<<1);out[2*n+1]=ph_iw[i];n++;}
 for(uint32_t i=0;i<0x40000/2&&n<max;i++) if(ph_ew[i]){out[2*n]=0x02000000u+(i<<1);out[2*n+1]=ph_ew[i];n++;}
 return n;
}

static uint32_t trace_entry,trace_n,trace_ram,trace_count;
static uint32_t trace_rows[2048][28];
void mg_trace_config(uint32_t entry,uint32_t native,uint32_t ram){trace_entry=entry&~1u;trace_n=native;trace_ram=ram;trace_count=0;}
uint32_t mg_trace_count(void){return trace_count;}
uint32_t mg_trace_value(uint32_t row,uint32_t col){return trace_rows[row][col];}
static void trace_call(void){
 if(trace_count>=2048)return;
 uint32_t*out=trace_rows[trace_count++];
 for(int j=0;j<16;j++)out[j]=core->busRead32(core,trace_n+j*4);
 uint32_t cfg=out[10]&65535u;
 for(int j=0;j<12;j++)out[16+j]=core->busRead16(core,trace_ram+cfg+j*2);
}
/* Profile one call; counts native GBA cycles until its return address. */
uint64_t mg_pprof_until(uint32_t stop,uint64_t cap){
 struct ARMCore*cpu=core->cpu;
 uint64_t i;
 for(i=0;i<cap;i++){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8);
  if(pc==(stop&~1u))break;
  if(pc==trace_entry)trace_call();
  mg_pprof_steps(1);
 }
 return i;
}

int mg_test_patch(uint32_t address,const uint8_t*data,uint32_t bytes){
 struct GBA*g=core->board;
 if(address>=0x08000000u&&address+bytes<=0x0a000000u){memcpy((uint8_t*)g->memory.rom+(address-0x08000000u),data,bytes);return 1;}
 if(address>=0x03000000u&&address+bytes<=0x03008000u){memcpy((uint8_t*)g->memory.iwram+address-0x03000000u,data,bytes);return 1;}
 return 0;
}
/* G06 Z80 attribution: step n ARM instructions; ARM cost spent while the PC is inside the Z80 core / its memory & port
 * helpers (ranges set by mg_zprof_ranges, from the PSC8 ELF) is charged to the Z80 PC held in r5 (gen_asm.py register map). */
static uint64_t zh[65536],z_other,z_in;static uint32_t zr[16][2];static int nzr;
void mg_zprof_reset(void){memset(zh,0,sizeof zh);z_other=z_in=0;}
void mg_zprof_range(uint32_t lo,uint32_t hi){if(nzr<16){zr[nzr][0]=lo;zr[nzr][1]=hi;nzr++;}}
void mg_zprof_steps(uint64_t n){
 struct ARMCore*cpu=core->cpu;
 for(uint64_t i=0;i<n;i++){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8);uint32_t z=cpu->gprs[5]&0xffffu;uint64_t before=mTimingGlobalTime(core->timing);
  core->step(core);uint64_t cost=mTimingGlobalTime(core->timing)-before;int in=0;
  for(int k=0;k<nzr;k++)if(pc>=zr[k][0]&&pc<zr[k][1]){in=1;break;}
  if(in){zh[z]+=cost;z_in+=cost;}else z_other+=cost;
 }
}
uint64_t mg_zprof_get(uint32_t z){return zh[z&0xffffu];}
uint64_t mg_zprof_tot(int w){return w?z_other:z_in;}

/* Test-only CPU display-write attribution. DMA transfers are excluded: the
 * HBlank engine writes internally and the source/destination guards are
 * checked separately. No callback is compiled into the cartridge. */
static void (*watch_store16_orig)(struct ARMCore*,uint32_t,int16_t,int*);
static void (*watch_store32_orig)(struct ARMCore*,uint32_t,int32_t,int*);
static struct ARMCore* watched_cpu;
static uint64_t video_counts[10];
static uint32_t video_rows[128][5],video_row_count;
static void video_write_record(struct ARMCore* cpu,uint32_t a,uint32_t v,unsigned bytes){
 struct GBA*g=core->board;if(g->memory.activeDMA>=0){video_counts[6]++;return;}uint32_t dc=g->memory.io[0],vc=g->video.vcount;
 int visible=vc<160u&&!(dc&0x80u)&&(dc&0xF00u),kind=-1;
 if(visible&&a>=0x06000000u&&a<0x06010000u){
  for(unsigned bg=0;bg<2;bg++)if(dc&(0x100u<<bg)){
   uint32_t cnt=g->memory.io[4+bg],start=0x06000000u+((cnt>>2)&3u)*0x4000u;
   if(a>=start&&a<start+0x6f60u){video_counts[7]++;break;}
  }
 }
 if(visible&&a>=0x06010000u&&a<0x06018000u)video_counts[8]++;
 if(visible&&a>=0x07000000u&&a<0x07000400u)video_counts[9]++;
 if(a>=0x04000010u&&a<0x04000020u){video_counts[4]++;if(visible){video_counts[0]++;kind=0;}}
 if(a>=0x04000008u&&a<0x04000010u&&visible){video_counts[2]++;kind=2;}
 if((a==0x040000b8u||a==0x040000bau)&&visible&&(v&0x80000000u||(bytes==2&&v&0x8000u))){video_counts[3]++;kind=3;}
 if(a>=0x06000000u&&a<0x06010000u){
  for(unsigned b=0;b<4;b++)if(dc&(0x100u<<b)){
   uint32_t cnt=g->memory.io[4+b],start=0x06000000u+((cnt>>8)&31u)*0x800u,size=0x800u;
   unsigned shape=cnt>>14;size<<=shape==3u?2u:(shape?1u:0u);
   if(a>=start&&a<start+size){video_counts[5]++;if(visible){video_counts[1]++;kind=1;}break;}
  }
 }
 if(kind>=0&&video_row_count<128u){uint32_t*row=video_rows[video_row_count++];row[0]=kind;row[1]=cpu->gprs[15]-(cpu->cpsr.t?4u:8u);row[2]=a;row[3]=v;row[4]=vc;}
}
static void watch_store16(struct ARMCore*c,uint32_t a,int16_t v,int*n){video_write_record(c,a,(uint16_t)v,2);watch_store16_orig(c,a,v,n);}
static void watch_store32(struct ARMCore*c,uint32_t a,int32_t v,int*n){video_write_record(c,a,(uint32_t)v,4);watch_store32_orig(c,a,v,n);}
void mg_video_watch(int on){
 struct ARMCore*c=core->cpu;
 memset(video_counts,0,sizeof(video_counts));video_row_count=0;
 if(on&&c->memory.store16!=watch_store16){watched_cpu=c;watch_store16_orig=c->memory.store16;watch_store32_orig=c->memory.store32;c->memory.store16=watch_store16;c->memory.store32=watch_store32;}
 else if(!on&&watched_cpu==c&&c->memory.store16==watch_store16){c->memory.store16=watch_store16_orig;c->memory.store32=watch_store32_orig;watched_cpu=NULL;}
}
uint64_t mg_video_count(unsigned i){return i<10?video_counts[i]:0;}
uint32_t mg_video_rows(void){return video_row_count;}
uint32_t mg_video_row(unsigned i,unsigned j){return i<video_row_count&&j<5?video_rows[i][j]:0;}
/* Stop before opcode fetch or at a guest slice exit for a native-prefix oracle. */
uint32_t mg_until_dispatch(uint32_t guest_pc,uint32_t cap){
 struct ARMCore*cpu=core->cpu;
 for(uint32_t i=0;i<cap;i++){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8);
  if(pc==0x0300009cu)return 2;
  if(pc==0x030001c8u&&(cpu->gprs[5]&65535u)==guest_pc)return 1;
  core->step(core);
 }
 return 0;
}
void mg_steps_exact(uint32_t n){while(n--)core->step(core);}
uint32_t mg_cpu_flags(void){return ((struct ARMCore*)core->cpu)->cpsr.packed;}
uint32_t mg_until_zhandler(uint32_t handler,uint32_t guest_pc,uint32_t cap){
 struct ARMCore*cpu=core->cpu;
 for(uint32_t i=0;i<cap;i++){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8);
  if(pc==0x0300009cu)return 2;
  if(pc==handler&&(cpu->gprs[5]&65535u)==guest_pc)return 1;
  core->step(core);
 }
 return 0;
}
uint32_t mg_until_fill_boundary(uint32_t cap){
 struct ARMCore*cpu=core->cpu;
 for(uint32_t i=0;i<cap;i++){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8),z=cpu->gprs[5]&65535u;
  if(pc==0x0300009cu)return 2;
  if(pc==0x030001c8u&&(z==0x512fu||z==0x516cu))return 1;
  core->step(core);
 }
 return 0;
}
/* Live source-bank attribution for candidate native conversion sites. */
static uint32_t zm_key[131072],zm_guest[131072];
static uint64_t zm_cost[131072];
void mg_zmap_reset(void){memset(zm_key,0,sizeof zm_key);memset(zm_cost,0,sizeof zm_cost);}
void mg_zmap_steps(uint32_t count){
 struct ARMCore*cpu=core->cpu;
 while(count--){
  uint32_t pc=cpu->gprs[15]-(cpu->cpsr.t?4:8),z=cpu->gprs[5]&65535u,physical=0;
  if(pc>=0x03000000u&&pc<0x030040d0u)physical=core->busRead32(core,0x030040d0u+(z>>10)*4)+z;
  uint64_t before=mTimingGlobalTime(core->timing);core->step(core);uint64_t cost=mTimingGlobalTime(core->timing)-before;
  if(physical){uint32_t i=(physical*2654435761u)>>15;while(zm_key[i]&&zm_key[i]!=physical)i=(i+1)&131071u;zm_key[i]=physical;zm_guest[i]=z;zm_cost[i]+=cost;}
 }
}
uint32_t mg_zmap_dump(uint64_t*out){uint32_t n=0;for(uint32_t i=0;i<131072u;i++)if(zm_key[i]){out[n*3]=zm_key[i];out[n*3+1]=zm_cost[i];out[n*3+2]=zm_guest[i];++n;}return n;}
static uint32_t ft[64][5],fn;
uint32_t mg_fault_trace(uint32_t cap){struct ARMCore*c=core->cpu;fn=0;while(cap--){uint32_t pc=c->gprs[15]-(c->cpsr.t?4:8);uint32_t*r=ft[fn++&63];r[0]=pc;r[1]=c->gprs[14];r[2]=c->gprs[3];r[3]=c->gprs[12];r[4]=c->cpsr.t;if(pc<0x100u)return fn;core->step(core);}return 0;}
uint32_t mg_fault_get(uint32_t i,uint32_t j){return ft[(fn-64+i)&63][j];}
uint32_t mg_until_prefix_exit(uint32_t cap){
 struct ARMCore*c=core->cpu;while(cap--){uint32_t pc=c->gprs[15]-(c->cpsr.t?4:8),z=c->gprs[5]&65535u;
 if(pc==0x0300009cu)return 2;
 if(pc==0x030001c8u&&(z==0x6e19u||z==0x6e28u||z==0x6e3bu||z==0x6e58u||(z<0x6e11u||z>0x6e59u)))return 1;
 core->step(core);}return 0;
}
uint32_t mg_until_prefix_chain_exit(uint32_t cap){
 struct ARMCore*c=core->cpu;while(cap--){uint32_t pc=c->gprs[15]-(c->cpsr.t?4:8),z=c->gprs[5]&65535u;
 if(pc==0x0300009cu)return 2;
 if((pc==0x03001d7cu&&(z==0x6e3cu||z==0x6e59u))||(pc==0x0807dd20u&&z==0x6e1bu)||(pc==0x0807dd28u&&z==0x6e2au))return 3;
 if(pc==0x030001c8u&&(z==0x6e19u||z==0x6e28u||z==0x6e3bu||z==0x6e58u)){core->step(core);continue;}
 if(pc==0x030001c8u&&(z<0x6e11u||z>0x6e59u))return 1;
 core->step(core);}return 0;
}
uint32_t mg_until_suffix_exit(uint32_t cap){struct ARMCore*c=core->cpu;while(cap--){uint32_t pc=c->gprs[15]-(c->cpsr.t?4:8),z=c->gprs[5]&65535u;if(pc==0x0300009cu)return 2;if((pc==0x03001d7cu||pc==0x030049f8u)&&z==0x6e34u)return 3;core->step(core);}return 0;}
static uint64_t policy_calls[17],policy_samples[17];
void mg_policy_reset(void){memset(policy_calls,0,sizeof policy_calls);memset(policy_samples,0,sizeof policy_samples);}
uint64_t mg_policy_get(uint32_t kind,uint32_t i){return i<17?(kind?policy_samples[i]:policy_calls[i]):0;}
void mg_policy_frames(uint32_t frames,uint32_t keys){
 core->setKeys(core,keys);uint32_t end=core->frameCounter(core)+frames;struct ARMCore*c=core->cpu;
 while(core->frameCounter(core)<end){uint32_t pc=c->gprs[15]-(c->cpsr.t?2:4);
  if(pc==0x0807d640u){unsigned r=c->gprs[14],n=c->gprs[1];if(r<17){policy_calls[r]++;policy_samples[r]+=n;}}
  core->step(core);
  if(blip_samples_avail(core->getAudioChannel(core,0))>2048){int16_t b[4096];blip_read_samples(core->getAudioChannel(core,0),b,4096,0);blip_read_samples(core->getAudioChannel(core,1),b,4096,0);}
 }
}
uint32_t mg_io_raw(uint32_t off) {return ((struct GBA*)core->board)->memory.io[off/2];}
static uint64_t fm_actual[3];
void mg_fm_actual_reset(void){memset(fm_actual,0,sizeof fm_actual);}
uint64_t mg_fm_actual_get(uint32_t i){return i<3?fm_actual[i]:0;}
void mg_fm_actual_frames(uint32_t frames,uint32_t keys){
 core->setKeys(core,keys);uint32_t end=core->frameCounter(core)+frames;struct ARMCore*c=core->cpu;
 while(core->frameCounter(core)<end){uint32_t pc=c->gprs[15]-(c->cpsr.t?2:4);
  if(pc==0x0807d600u)fm_actual[0]++;
  if(pc==0x030048d8u)fm_actual[1]++;
  if(pc==0x030043d0u||pc==0x03004414u||pc==0x03004458u)fm_actual[2]++;
  core->step(core);
  if(blip_samples_avail(core->getAudioChannel(core,0))>2048){int16_t b[4096];blip_read_samples(core->getAudioChannel(core,0),b,4096,0);blip_read_samples(core->getAudioChannel(core,1),b,4096,0);}
 }
}
/* PSIII-only host observer. No cartridge instrumentation or faster memory.
 * Mark output bytes when the real gs_out8 STRB executes, then watch actual
 * DMA1 nextSource movement after every CPU step. Each DMA read consumes its
 * freshness flag. Initial bytes are seeded; long scans exclude startup. */
static void (*pcm_store8_orig)(struct ARMCore*,uint32_t,int8_t,int*);
static struct ARMCore* pcm_watched_cpu;
static uint8_t pcm_fresh[704];
static uint64_t pcm_audit[8];
static uint32_t pcm_events[128][5],pcm_event_n;
static void pcm_store8(struct ARMCore*c,uint32_t a,int8_t v,int*n){
 pcm_store8_orig(c,a,v,n);
 if(a>=0x03000840u&&a<0x03000b00u){pcm_fresh[a-0x03000840u]=1;pcm_audit[0]++;}
}
void mg_pcm_watch(int on){
 struct ARMCore*c=core->cpu;
 if(on){memset(pcm_fresh,1,sizeof pcm_fresh);memset(pcm_audit,0,sizeof pcm_audit);pcm_event_n=0;
  if(c->memory.store8!=pcm_store8){pcm_store8_orig=c->memory.store8;c->memory.store8=pcm_store8;pcm_watched_cpu=c;}}
 else if(pcm_watched_cpu==c&&c->memory.store8==pcm_store8){c->memory.store8=pcm_store8_orig;pcm_watched_cpu=NULL;}
}
uint64_t mg_pcm_audit(unsigned i){return i<8?pcm_audit[i]:0;}
uint32_t mg_pcm_event(unsigned i,unsigned j){return i<pcm_event_n&&j<5?pcm_events[i][j]:0;}
void mg_pcm_watch_frames(uint32_t frames,uint32_t keys){
 core->setKeys(core,keys);uint32_t end=core->frameCounter(core)+frames;struct GBA*g=core->board;struct ARMCore*c=core->cpu;
 while(core->frameCounter(core)<end){
  uint32_t old=g->memory.dma[1].nextSource;uint16_t ctl=g->memory.dma[1].reg;
  uint32_t pc=c->gprs[15]-(c->cpsr.t?2:4);
  if(pc==0x08156880u)pcm_audit[5]++;
  core->step(core);
  uint32_t next=g->memory.dma[1].nextSource;
  if((ctl&0x8000u)&&(g->memory.dma[1].reg&0x8000u)&&next>old&&next-old<=16u&&(next-old)%4u==0&&old>=0x03000840u&&old<0x03001000u){
   pcm_audit[1]++;unsigned stale=0,out=0;
   for(uint32_t a=old;a<next;a++)if(a<0x03000b00u){unsigned i=a-0x03000840u;if(!pcm_fresh[i])stale++;pcm_fresh[i]=0;}else out++;
   pcm_audit[2]+=stale;pcm_audit[3]+=out;
   if((stale||out)&&pcm_event_n<128){uint32_t*r=pcm_events[pcm_event_n++];r[0]=core->frameCounter(core);r[1]=old;r[2]=next;r[3]=stale;r[4]=out;}
  }
  if(next<old)pcm_audit[4]++;
  if(blip_samples_avail(core->getAudioChannel(core,0))>2048){int16_t b[4096];blip_read_samples(core->getAudioChannel(core,0),b,4096,0);blip_read_samples(core->getAudioChannel(core,1),b,4096,0);}
 }
 pcm_audit[6]=pcm_event_n;
}

/* R4 host-only PS1 FIFO audit. A real DMA1 fetch must advance the source
 * AND FIFO write index; source reload/restart alone is not a fetch. */
static uint64_t ps1_counts[8];
static uint32_t ps1_events[128][16],ps1_event_n;
void mg_ps1_reset(void){memset(ps1_counts,0,sizeof ps1_counts);ps1_event_n=0;}
uint64_t mg_ps1_count(unsigned i){return i<8?ps1_counts[i]:0;}
uint32_t mg_ps1_event(unsigned i,unsigned j){return i<ps1_event_n&&j<16?ps1_events[i][j]:0;}
uint32_t mg_cpsr_value(void){return ((struct ARMCore*)core->cpu)->cpsr.packed;}
static void ps1_step(void){
 struct GBA*g=core->board;struct ARMCore*c=core->cpu;
 uint32_t pc=c->gprs[15]-(c->cpsr.t?2:4),old=g->memory.dma[1].nextSource;
 uint32_t fw=g->audio.chA.fifoWrite,cpsr=c->cpsr.packed;
 if(pc==0x0807d300u)ps1_counts[0]++;
 if(pc==0x086cf990u)ps1_counts[1]++;
 core->step(core);
 uint32_t next=g->memory.dma[1].nextSource,nw=g->audio.chA.fifoWrite;
 if(old>=0x02021000u&&old<0x02023a00u&&next>old&&next-old<=16u&&nw!=fw){
  unsigned words=(next-old)/4u,advanced=(nw-fw)&7u;
  if(words!=advanced){ps1_counts[4]++;return;}
  ps1_counts[2]++;
  for(unsigned k=0;k<words;k++){
   uint32_t a=old+k*4u,off=(a-0x02021000u)%672u;
   if(off>=336u){
    ps1_counts[3]+=4;
    if(ps1_event_n<128){uint32_t*r=ps1_events[ps1_event_n++];
     r[0]=core->frameCounter(core);r[1]=pc;r[2]=a;r[3]=off;r[4]=cpsr;r[5]=c->cpsr.packed;
     r[6]=g->audio.chA.fifo[(fw+k)&7u];r[7]=core->busRead32(core,a);
     r[8]=g->memory.io[0x200/2];r[9]=g->memory.io[0x202/2];r[10]=g->memory.io[0x208/2];
     r[11]=fw;r[12]=nw;r[13]=old;
     uint32_t slot=(a-0x02021000u)/672u;
     r[14]=core->busRead32(core,0x02021000u+((slot+1u)&15u)*672u+off-304u);
     r[15]=r[6]^r[14];
    }
   }
  }
 }
}
void mg_ps1_frames(uint32_t frames,uint32_t keys){
 core->setKeys(core,keys);uint32_t end=core->frameCounter(core)+frames;
 while(core->frameCounter(core)<end){ps1_step();
  if(blip_samples_avail(core->getAudioChannel(core,0))>2048){int16_t b[4096];blip_read_samples(core->getAudioChannel(core,0),b,4096,0);blip_read_samples(core->getAudioChannel(core,1),b,4096,0);}
 }
}
uint64_t mg_native_until(uint32_t stop,uint64_t cap){
 struct ARMCore*c=core->cpu;
 for(uint64_t n=0;n<cap;n++){
  uint32_t pc=c->gprs[15]-(c->cpsr.t?2:4);
  if(pc==(stop&~1u))return n;
  ps1_step();
 }
 return cap;
}
uint32_t mg_ps1_align_timer(uint32_t remaining,uint32_t cap){
 struct ARMCore*c=core->cpu;
 while(cap--){
  uint32_t t=core->busRead16(core,0x04000104);
  if(t==65536u-remaining&&(c->cpsr.packed&0x1fu)==0x1fu)return 1;
  ps1_step();
 }
 return 0;
}
void mg_ps1_steps(uint32_t count){while(count--)ps1_step();}

/* Additional host-only audit; cartridge bytes are unchanged. */

static uint64_t transport_counts[12];
static uint32_t transport_events[128][12],transport_n;
static FILE* transport_file;
static FILE* fm_events;
static uint32_t fm_frame_start;
void mg_fm_events_begin(const char* path){if(fm_events)fclose(fm_events);fm_events=fopen(path,"wb");fm_frame_start=core->busRead32(core,0x02018b30u);}
void mg_fm_events_end(void){if(fm_events)fclose(fm_events);fm_events=NULL;}
void mg_transport_begin(const char* path){
 memset(transport_counts,0,sizeof transport_counts);transport_n=0;
 if(transport_file)fclose(transport_file);transport_file=fopen(path,"wb");
}
void mg_transport_end(void){if(transport_file)fclose(transport_file);transport_file=NULL;}
uint64_t mg_transport_count(unsigned i){return i<12?transport_counts[i]:0;}
uint32_t mg_transport_event(unsigned i,unsigned j){return i<transport_n&&j<12?transport_events[i][j]:0;}
void mg_transport_frames(uint32_t frames,uint32_t keys){
 struct GBA*g=core->board;struct ARMCore*c=core->cpu;core->setKeys(core,keys);uint32_t end=core->frameCounter(core)+frames;
 while(core->frameCounter(core)<end){
  uint32_t old[2]={g->memory.dma[1].nextSource,g->memory.dma[2].nextSource};
  uint32_t fw[2]={g->audio.chA.fifoWrite,g->audio.chB.fifoWrite};
  uint32_t pc=c->gprs[15]-(c->cpsr.t?2:4);
  if(pc==0x086d0320u&&fm_events){
   uint32_t rec[4]={(core->busRead32(core,0x02018b30u)-fm_frame_start)*304u+core->busRead32(core,0x02018b24u),core->busRead8(core,c->gprs[0]+0x40u),c->gprs[1]&255u,core->frameCounter(core)};
   fwrite(rec,4,4,fm_events);
  }
  core->step(core);
  for(unsigned ch=0;ch<2;ch++){
   struct GBAAudioFIFO*f=ch?&g->audio.chB:&g->audio.chA;
   uint32_t next=g->memory.dma[ch+1].nextSource,nw=f->fifoWrite;
   if(old[ch]>=0x02021000u&&old[ch]<0x02023a00u&&next>old[ch]&&next-old[ch]<=16u&&nw!=fw[ch]){
    unsigned words=(next-old[ch])/4u;transport_counts[ch]++;
    if(words!=((nw-fw[ch])&7u)){transport_counts[10]++;continue;}
    uint32_t record[8]={ch,core->frameCounter(core),old[ch],next,0,0,0,0};
    for(unsigned k=0;k<words;k++){
     uint32_t addr=old[ch]+4u*k,off=(addr-0x02021000u)%672u,slot=(addr-0x02021000u)/672u;
     uint32_t actual=f->fifo[(fw[ch]+k)&7u];record[4+k]=actual;
     if(off>=304u+336u*ch){
      uint32_t expected_addr=0x02021000u+((slot+1u)&15u)*672u+off-304u;
      uint32_t expected=core->busRead32(core,expected_addr);
      transport_counts[2+ch]++;
      if(actual!=expected){
       transport_counts[4+ch]++;
       if(transport_n<128){uint32_t*r=transport_events[transport_n++];
        r[0]=ch;r[1]=core->frameCounter(core);r[2]=pc;r[3]=addr;r[4]=off;r[5]=actual;r[6]=expected;r[7]=slot;
        r[8]=core->busRead32(core,0x0203f020);r[9]=core->busRead32(core,0x0203f024);r[10]=core->busRead32(core,0x0203f028);r[11]=core->busRead32(core,0x0203f02c);
       }
      }
     }
    }
    if(transport_file)fwrite(record,4,8,transport_file);
   }
  }
  if(blip_samples_avail(core->getAudioChannel(core,0))>2048){int16_t b[4096];blip_read_samples(core->getAudioChannel(core,0),b,4096,0);blip_read_samples(core->getAudioChannel(core,1),b,4096,0);}
 }
}
