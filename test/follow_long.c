/* deck_follow() on a long ("windowed") copy: only the part around the playhead
 * is decoded, so a jump of the host lands a moment later (a late join). The
 * state that arrives 40 times a second meanwhile must not start that jump again
 * and again. Runs in real time: the decoder is a thread. */
#define main decks4all_main
#include "../src/main.c"
#undef main

static int failures;
#define CHECK(ok,...) do { int pass_=!!(ok); fprintf(stderr,"%s ",pass_?"  ok  ":"  FAIL"); \
    fprintf(stderr,__VA_ARGS__); fputc('\n',stderr); if (!pass_) failures++; } while (0)
enum { RATE=48000, STEP=480 };
static Deck host; static double pos; static Deck *copy;
static int silent;

/* s seconds; returns how long the copy was away from the host's place */
static double run(double s) {
    static double start; static long steps; static double next, clock_;
    double away=0; if (!start) start=now_seconds();
    for (double end=clock_+s;clock_<end;) {
        double wait=start+steps*(double)STEP/RATE-now_seconds();
        if (wait>0) SDL_Delay((Uint32)(wait*1000)+1);
        if (wait<-.05) start-=wait;                       /* a slow machine: the simulated clock waits for it */
        if (clock_>=next) { next=clock_+.025; host.cur_speed=host.playing; deck_follow(copy,&host,pos,0); }
        float out[STEP*2]; engine_render(out,STEP); steps++;
        clock_+=(double)STEP/RATE; if (host.playing) pos+=(double)STEP/RATE;
        if (host.loop_on && pos*1000>=host.loop_end) pos-=(host.loop_end-host.loop_start)/1000;
        if (host.playing && !track_has(copy->track,(int64_t)copy->pos)) silent++;
        double e=copy->pos/RATE-pos;
        if (host.loop_on) { double len=(host.loop_end-host.loop_start)/1000; if (fabs(e)<2*len) e-=len*round(e/len); }
        if (fabs(e)>.03) away=s-(end-clock_);
    }
    return away;
}
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    SDL_Init(0); setenv("OD2_DATA","data",1); setenv("OD2_TEST","1",1); setenv("OD2_TEST_SEEK_DELAY_MS","700",1); g_desktop=1;
    engine_open(RATE,STEP,1); load_settings();
    g_set.single=2; g_set.sharing=3; g_set.wifi_topology=0; g_set.role=1;
    g_set.acache_window_s=120; g_set.acache_pre_s=2; g_set.acache_lowres=0; g_set.acache_off=0;
    copy=&g_eng.deck[1]; g_eng.pfl[1]=1;
    Track *tr=track_load(argv[1],RATE,".",1);
    for (int i=0;i<1000 && (atomic_load(&tr->decode_state)==0 || !track_has(tr,RATE*5));i++) SDL_Delay(10);
    CHECK(tr->windowed,"the copy is decoded around the playhead only");
    deck_load(copy,tr); host.track=&(Track){.rate=1000}; host.keylock=1;
    pos=2; host.playing=1; double a=run(1.5); CHECK(a<.3,"PLAY: in its place after %.2f s",a);
    int n=atomic_load(&copy->jumps);   /* late joins and jumps on time: either way of landing counts */
    pos=600; a=run(5); CHECK(a<2.5,"a jump to a place that is not decoded: there after %.2f s",a);
    CHECK(atomic_load(&copy->jumps)==n+1,"it landed once (%d)",atomic_load(&copy->jumps)-n);
    pos=300; run(.2); pos=900; a=run(5); CHECK(a<2.5,"two jumps in a row: at the second after %.2f s",a);
    host.loop_start=400000; host.loop_end=404000; host.loop_on=1; pos=401; a=run(5); CHECK(a<2.5,"into a loop far away: there after %.2f s",a);
    host.loop_on=0; run(.5);
    pos=700; run(.2); host.playing=0; a=run(3); CHECK(!copy->playing && fabs(copy->pos/RATE-pos)<.02,"PAUSE while it is on its way: it waits at the host's place (%.2f of %.2f s)",copy->pos/RATE,pos);
    host.playing=1; a=run(2); CHECK(a<.3,"and plays on from there after %.2f s",a);
    CHECK(silent==0,"%d blocks at a place that is not decoded",silent);
    engine_close();
    fprintf(stderr,"follow_long: %s\n",failures?"FAILED":"ok");
    return failures!=0;
}
