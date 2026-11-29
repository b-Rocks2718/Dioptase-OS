/* User-mode glass compositor. The foreground game is the only writer after
   the raw-terminal handshake. Static printed plates stay in read-only memory.
   Moving pieces are composited in private RAM before any changed band is sent
   to the borrowed VGA mapping. No vblank atomicity is assumed. */
#include "../crt/sys.h"
#include "../crt/vga.h"
#include "../crt/stdlib.h"
#include "bats.h"
#include "cabinet.h"

#define PLATE_PIXELS 75520   /* 320 x 236 complete rows in the user pixel mapping. */
#define PLATE_WORDS 37760
#define BANDS 30            /* Eight scanlines per band, four in the last. */
#define BLOCKS 20           /* Sixteen pixels per word-aligned transfer block. */
#define INK 0x210
#define PETROL 0x342
#define AQUA 0xbd8
#define CREAM 0xbef
#define BRASS 0x58a
#define AMBER 0x5bf
#define RED 0x35d
#define PEARL_WHITE 0xeff

extern const unsigned short backglass[PLATE_PIXELS];
extern const unsigned short playfield[PLATE_PIXELS];
void glass_blit(volatile void *dst, const void *src, int blocks, int rows);

extern const unsigned short vault[PLATE_PIXELS];
extern const unsigned short flippers[BAT_WORDS];
static unsigned short *pixels;
static volatile short *vga;
static const unsigned short *plate;
static unsigned changed[BANDS];
static unsigned transient[BANDS];
static int full_upload;
static int score_shown;
static int order_shown;
static int telegraph_shown;
static int meter_shown;
static int balls_shown;

/* Column masks for a seven-pixel instrument lettering set (bit zero is the top). */
static const unsigned char alphabet[36][5] = {
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {7,8,112,8,7},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},
    {98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
    {60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30}
};

/* Clip primitive points so effects can safely cross the edge of the visible glass. */
static void dot(int x, int y, int color){
    if ((unsigned)x < GLASS_W && (unsigned)y < GLASS_H) pixels[y*GLASS_W+x] = color;
}

/* Fill a small, clipped rectangle on the private plate. Damage is registered by its widget. */
static void box(int x, int y, int w, int h, int color){
    if (x < 0){ w += x; x=0; }
    if (y < 0){ h += y; y=0; }
    if (x+w > GLASS_W) w = GLASS_W-x;
    if (y+h > GLASS_H) h = GLASS_H-y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; ++j){
        unsigned short *out = pixels+(y+j)*GLASS_W+x;
        for (int i = 0; i < w; ++i) out[i]=color;
    }
}

/* Integer Bresenham strokes stay connected at steep flipper and needle angles. */
static void line(int x, int y, int bx, int by, int color){
    int dx = bx-x;
    int dy = by-y;
    int sx = dx < 0 ? -1 : 1;
    int sy = dy < 0 ? -1 : 1;
    dx *= sx;
    dy *= -sy;
    int err = dx+dy;
    for (;;){
        dot(x,y,color);
        if (x==bx && y==by) break;
        int twice = 2*err;
        if (twice >= dy){ err+=dy; x+=sx; }
        if (twice <= dx){ err+=dx; y+=sy; }
    }
}

/* Span-filled discs supply screw heads, ball highlights and flipper end caps. */
static void disc(int x, int y, int r, int color){
    int edge = r;
    for (int dy = 0; dy <= r; ++dy){
        while (edge*edge+dy*dy > r*r) --edge;
        box(x-edge,y+dy,2*edge+1,1,color);
        if (dy) box(x-edge,y-dy,2*edge+1,1,color);
    }
}

/* One-pixel sonar echoes expand around a struck coil without obscuring the ball. */
static void ring(int x, int y, int r, int color){
    int a = r;
    int b = 0;
    int err = 1-r;
    while (a >= b){
        dot(x+a,y+b,color); dot(x-a,y+b,color);
        dot(x+a,y-b,color); dot(x-a,y-b,color);
        dot(x+b,y+a,color); dot(x-b,y+a,color);
        dot(x+b,y-a,color); dot(x-b,y-a,color);
        ++b;
        if (err < 0) err += 2*b+1;
        else { --a; err += 2*(b-a)+1; }
    }
}

/* Draw cabinet text in solid integer-scaled pixels, including its few punctuation glyphs. */
static void text_at(int x, int y, const char *s, int color, int scale){
    while (*s){
        int c = *s++;
        int index = -1;
        if (c >= 'A' && c <= 'Z') index = c-'A';
        if (c >= '0' && c <= '9') index = 26+c-'0';
        if (index >= 0){
            for (int col = 0; col < 5; ++col){
                int bits = alphabet[index][col];
                for (int row = 0; row < 7; ++row){
                    if (bits & 1) box(x+col*scale,y+row*scale,scale,scale,color);
                    bits >>= 1;
                }
            }
        } else if (c=='-' || c=='+' || c=='='){
            box(x,y+3*scale,5*scale,scale,color);
            if (c=='+') box(x+2*scale,y+scale,scale,5*scale,color);
            if (c=='=') box(x,y+5*scale,5*scale,scale,color);
        } else if (c=='/') line(x,y+6*scale,x+4*scale,y,color);
        else if (c=='.') box(x+2*scale,y+6*scale,scale,scale,color);
        x += 6*scale;
    }
}

/* Zero-padded numeric reels fit without libc formatting or transient heap allocations. */
static void digits(int x, int y, int n, int count, int color, int scale){
    char str[10];
    str[count]=0;
    for (int i=count-1; i>=0; --i){ str[i]='0'+n%10; n/=10; }
    text_at(x,y,str,color,scale);
}

/* Register the clipped block mask; transient blocks also remember what to erase next frame. */
static void mark(int x, int y, int w, int h, int moving){
    int end_x = x+w;
    int end_y = y+h;
    if (x < 0) x=0;
    if (y < 0) y=0;
    if (end_x > GLASS_W) end_x=GLASS_W;
    if (end_y > GLASS_H) end_y=GLASS_H;
    if (x>=end_x || y>=end_y) return;
    int first = x/16;
    int past = (end_x+15)/16;
    unsigned mask = ((1u<<past)-1u) ^ ((1u<<first)-1u);
    for (int band=y/8; band<=(end_y-1)/8; ++band){
        changed[band] |= mask;
        if (moving) transient[band] |= mask;
    }
}

/* Adjacent dirty blocks share one row transfer. The final band stops at row 235. */
static void copy_bands(volatile unsigned short *dst, const unsigned short *src,
                       unsigned *bands, int erasing){
    for (int y=0; y<BANDS; ++y){
        unsigned bits=bands[y];
        if (!bits) continue;
        bands[y]=0;
        if (!erasing && full_upload && !(y%6)) sound_pump();
        if (erasing) changed[y] |= bits;
        int rows = y == BANDS-1 ? GLASS_H-y*8 : 8;
        int start=0;
        while (bits){
            while (!(bits&1)){ bits>>=1; ++start; }
            int count=0;
            while (bits&1){ bits>>=1; ++count; }
            int at=y*8*GLASS_W+start*16;
            glass_blit(dst+at,src+at,count,rows);
            start+=count;
        }
    }
}

/* Publish a fully composited frame. MMIO is only written by the aligned blitter. */
void present(void){
    copy_bands((volatile unsigned short *)vga,pixels,changed,0);
    full_upload=0;
}

/* Switch plates on a page transition. UI painting follows before the first upload. */
static void reset_plate(const unsigned short *src){
    sound_bridge();
    plate=src;
    /* A cold plate pulls many ELF pages from SD. Service the DAC between
       slices so opening the guide or dropping decks cannot starve a note. */
    for (int y=0; y<GLASS_H; y+=32){
        int rows=GLASS_H-y<32 ? GLASS_H-y : 32;
        glass_blit(pixels+y*GLASS_W,plate+y*GLASS_W,BLOCKS,rows);
        sound_pump();
    }
    sound_bridge();
    full_upload=1;
    for (int i=0; i<BANDS; ++i){ transient[i]=0; changed[i]=(1u<<BLOCKS)-1u; }
}

/* Restore previous moving pieces from the original print before drawing their new poses. */
static void erase_pieces(void){
    copy_bands(pixels,plate,transient,1);
}

/* Restore a stationary instrument window without touching its adjacent engraving. */
static void patch(int x, int y, int w, int h){
    for (int yy=y; yy<y+h; ++yy){
        int at=yy*GLASS_W+x;
        for (int xx=0; xx<w; ++xx) pixels[at+xx]=plate[at+xx];
    }
    mark(x,y,w,h,0);
}

/* Establish the user mappings only after checking all three returned pointers.
   Tile 0 is transparent; tile 1 covers the inaccessible final four pixel rows.
   Entry stores affect the live 80x60 tile layer. No other process prints while
   the game owns the foreground, and the shell restores its tiles on return. */
char *video_open(void){
    vga=get_pixel_fb();
    volatile short *map=get_tilemap();
    volatile short *tiles=get_tile_fb();
    if (vga==(volatile short *)-1) return "get_pixel_fb could not map the playfield";
    if (map==(volatile short *)-1) return "get_tilemap could not map the transparent tile";
    if (tiles==(volatile short *)-1) return "get_tile_fb could not map the text layer";
    pixels=malloc(PLATE_PIXELS*2);
    if (!pixels) return "cannot allocate the 320x236 composition buffer";
    set_pixel_scale(0);
    set_tile_scale(0);
    set_hscroll(0);
    set_vscroll(0);
    for (int i=0; i<TILE_HEIGHT*TILE_HEIGHT; ++i){
        map[i]=(short)0xf000;
        map[TILE_HEIGHT*TILE_HEIGHT+i]=INK;
    }
    for (int i=0; i<FB_NUM_TILES; ++i) tiles[i] = i>=FB_NUM_TILES-TILE_ROW_WIDTH ? 1 : 0;
    for (int i=0; i<NUM_SPRITES; ++i) set_sprite_coords(i,HIDDEN_SPRITE_COORD,HIDDEN_SPRITE_COORD);
    return 0;
}

/* Reset the signed backglass between games. */
void show_home(void){ sound_scene(0); reset_plate(backglass); }

/* Bubbles climb from the diving bell's exhaust and the porthole catches its lamp. */
void home_lights(int time){
    erase_pieces();
    for (int i=0; i<7; ++i){
        int age=(time+i*11)%74;
        int x=178+(i*7)%15+(age/12+i)%3;
        int y=79-age;
        mark(x-2,y-2,5,5,1);
        if (i%3==0) ring(x,y,2,0x786);
        else dot(x,y,AQUA);
    }
    if (time%96 < 12){
        mark(186,76,10,11,1);
        line(187,81,194,81,CREAM);
        line(191,77,191,85,CREAM);
    }
}

/* Each bat pose is a stream of opaque spans. Mirror the right-hand spans
   around its pivot; printing the artwork from flip_dx/flip_dy also keeps
   the contact face in register with the moving collider. */
static void bat(int side, int step){
    int pivot=side ? RIGHT_PIVOT : LEFT_PIVOT;
    const unsigned short *src=flippers+flippers[step];
    mark(side ? pivot-37 : pivot-6,PIVOT_Y-21,44,44,1);
    for (int yy=PIVOT_Y-21; yy<PIVOT_Y+23; ++yy){
        int dx=*src++ - 6;
        int len=*src++;
        if (!len) continue;
        if (side){
            unsigned short *dst=pixels+yy*GLASS_W+pivot-dx;
            for (int i=0; i<len; ++i) *dst--=*src++;
        } else {
            unsigned short *dst=pixels+yy*GLASS_W+pivot+dx;
            for (int i=0; i<len; ++i) *dst++=*src++;
        }
    }
}

/* Give chrome a dark edge against pale inks and a white glint against the deep sea. */
static void chrome(struct Ball *b, int multi){
    int x=b->x/UNIT;
    int y=b->y/UNIT;
    mark(x-11,y-11,23,23,1);
    if (b->state==ROLLING){
        int tx=x-b->vx/(UNIT*2);
        int ty=y-b->vy/(UNIT*2);
        line(tx,ty,x,y,multi ? AMBER : 0x889);
        dot(tx-b->vx/(UNIT*3),ty-b->vy/(UNIT*3),BRASS);
    }
    disc(x+1,y+1,4,INK);
    disc(x,y,4,0x543);
    disc(x,y-1,3,0xbaa);
    box(x-2,y+1,5,1,0x645);
    box(x-1,y+2,3,1,AMBER);
    box(x-2,y-2,3,2,PEARL_WHITE);
    dot(x+2,y-1,CREAM);
}

/* Lamps point at the physical switch currently requested on the dive card. */
static void inserts(struct Game *g){
    int beat=(g->clock/12)&1;
    for (int i=0; i<POPS; ++i){
        const struct Pop *p=g->stage>=PEARL ? &deep_pops[i] : &pops[i];
        int flash=g->pop_light[i];
        if (flash){
            int r=p->radius+2+(15-flash)/2;
            mark(p->x-r-1,p->y-r-1,2*r+3,2*r+3,1);
            ring(p->x,p->y,r,flash>7 ? CREAM : AQUA);
            disc(p->x-1,p->y-2,3,PEARL_WHITE);
        } else if (g->stage==SOUNDINGS && ((g->clock/20)%3==i)){
            mark(p->x-5,p->y-5,11,11,1);
            ring(p->x-1,p->y-1,4,AMBER);
        }
    }
    for (int i=0; i<2; ++i){
        int x=i ? 169 : 15;
        int want = g->stage==VENTS && !(g->vents & (1<<i));
        if (want || g->vent_light[i]){
            mark(x-8,102,17,23,1);
            int color = g->vent_light[i] ? PEARL_WHITE : beat ? AMBER : RED;
            line(x+(i ? -4 : 4),106,x+(i ? 4 : -4),119,color);
            disc(x,113,2,color);
        }
        if (g->sling_light[i]){
            int x1=i ? 164 : 20;
            int x2=i ? 136 : 48;
            mark(i ? 133 : 17,144,35,47,1);
            line(x1,147,x2,186,g->sling_light[i]>6 ? PEARL_WHITE : AMBER);
        }
    }
    if (g->stage==MOON_POOL || g->cap_time){
        mark(76,35,29,29,1);
        ring(POOL_X,POOL_Y,beat ? 12 : 10,beat ? AMBER : CREAM);
        ring(POOL_X,POOL_Y,3+(g->clock/4)%6,AQUA);
    }
    int lane=g->skill_lane==0 ? 48 : g->skill_lane==1 ? 90 : 133;
    mark(lane-3,21,7,10,1);
    disc(lane,26,2,beat ? AQUA : CREAM);
}

/* The winch pays out from the locked scoop, carrying the lit bell through the print. */
static void descend(struct Game *g){
    int t=60-g->cap_time;
    int y=POOL_Y+t*2;
    mark(POOL_X-13,POOL_Y-11,27,y-POOL_Y+26,1);
    line(POOL_X,POOL_Y,POOL_X,y,BRASS);
    box(POOL_X-4,y-9,9,5,AMBER);
    disc(POOL_X,y,8,INK);
    disc(POOL_X,y-1,7,BRASS);
    ring(POOL_X,y-1,6,AMBER);
    disc(POOL_X+1,y-2,3,AQUA);
    dot(POOL_X+2,y-3,PEARL_WHITE);
    box(POOL_X-5,y+6,11,2,BRASS);
}

/* The vault's brass contacts are solid. The dotted tracks and the spark left
   by a broken key are light only. The exposed pearl pulses inside the opened iris. */
static void orrery(struct Game *g){
    int cx=VAULT_X;
    int cy=VAULT_Y;
    mark(cx-39,cy-39,79,79,1);
    for (int i=0; i<KEYS; ++i){
        struct Seal *k=&g->seals[i];
        int x=k->x/UNIT;
        int y=k->y/UNIT;
        if (g->open_seals&(1<<i)){
            if (k->flash) ring(x,y,4+(24-k->flash)/3, k->flash>12 ? CREAM : 0xb88);
            continue;
        }
        for (int t=5; t<=9; t+=2) dot(cx+(x-cx)*t/10,cy+(y-cy)*t/10,AQUA);
        disc(x+1,y+1,6,INK);
        disc(x,y,5,BRASS);
        ring(x,y,4,AMBER);
        box(x-2,y-2,5,5,RED);
        box(x-1,y-3,3,4,PEARL_WHITE);
        dot(x,y+2,AMBER);
    }
    int open=g->open_seals==OPEN_SEALS;
    disc(cx,cy,11,INK);
    ring(cx,cy,11,open ? AQUA : BRASS);
    disc(cx,cy,7,0x646);
    disc(cx-1,cy-2,5,0xa78);
    box(cx-4,cy-5,4,2,CREAM);
    if (!open){
        for (int i=-1; i<=1; ++i) line(cx-7+i*3,cy+6-i*2,cx+4+i*3,cy-6-i*2,BRASS);
    } else ring(cx,cy,12+(g->clock/4)%5,((g->clock/10)&1) ? AQUA : 0xa77);
}

/* Digit masks follow the seven physical bars in clockwise order starting at the top. */
static const unsigned char segments[10]={63,6,91,79,102,109,125,7,127,111};

/* Brass-edged amber seven-segment score reels retain the dark filament of an unlit bar. */
static void score_reels(int value){
    for (int i=6; i>=0; --i){
        int v=segments[value%10];
        value/=10;
        int x=214+i*14;
        int y=60;
        int dim=0x223;
        box(x+2,y,7,2,(v&1) ? AMBER : dim);
        box(x+9,y+1,2,5,(v&2) ? AMBER : dim);
        box(x+9,y+7,2,6,(v&4) ? AMBER : dim);
        box(x+2,y+12,7,2,(v&8) ? AMBER : dim);
        box(x,y+7,2,6,(v&16) ? AMBER : dim);
        box(x,y+1,2,5,(v&32) ? AMBER : dim);
        box(x+2,y+6,7,2,(v&64) ? AMBER : dim);
    }
    mark(211,58,101,17,0);
}

/* Set the brass needle, etched hub and depth readout at a discrete mission depth. */
static void meter(struct Game *g){
    int d=dive_depth(g);
    static const int xs[25]={-14,-15,-16,-17,-17,-16,-15,-13,-11,-9,-6,-3,0,3,6,9,11,13,15,16,17,17,16,15,14};
    static const int ys[25]={10,7,4,1,-2,-5,-8,-10,-13,-15,-16,-17,-17,-17,-16,-15,-13,-10,-8,-5,-2,1,4,7,10};
    int tick=d*24/6800;
    int nx=xs[tick];
    int ny=ys[tick];
    patch(214,89,39,36);
    line(234,109,234+nx,109+ny,BRASS);
    line(233,108,233+nx,108+ny,RED);
    disc(233,108,3,PETROL);
    dot(232,107,CREAM);
    patch(263,101,50,14);
    digits(263,101,d,4,CREAM,2);
}

/* The order window always names a physical shot and keeps the remaining switches visible. */
static void order(struct Game *g){
    const char *top="RING THE BELLS";
    const char *bottom="3 POP HITS";
    if (g->stage==VENTS){ top="SAMPLE VENTS"; bottom=g->vents==1 ? "HIT RIGHT BANK" : g->vents==2 ? "HIT LEFT BANK" : "HIT BOTH BANKS"; }
    if (g->stage==MOON_POOL){ top="SHOOT MOON POOL"; bottom="LOCK IN THE CUP"; }
    if (g->stage==PEARL){
        top=g->open_seals==OPEN_SEALS ? "TAKE THE PEARL" : "BREAK THE SEALS";
        bottom=g->open_seals==OPEN_SEALS ? "SHOOT THE CENTER" : "HIT ORBITING KEYS";
    }
    if (g->stage==SALVAGED){ top="PEARL RECOVERED"; bottom="RETURN TO PORT"; }
    patch(210,148,103,24);
    text_at(212,150,top,CREAM,1);
    text_at(212,163,bottom,AQUA,1);
    if (g->stage==SOUNDINGS){
        box(212,163,5,7,0x220);
        digits(212,163,3-g->pings,1,AMBER,1);
    }
}

/* The telegraph prioritizes plunger feedback and important notices over idle status. */
static void dispatch(struct Game *g, int ready, int id){
    patch(209,180,104,23);
    const char *a="";
    const char *b="";
    if (ready && g->charge){
        text_at(212,182,"SPRING TENSION",AQUA,1);
        for (int i=0; i<12; ++i) box(213+i*8,194,6,5,g->charge>i*5 ? AMBER : PETROL);
        return;
    }
    if (id==TILTED){ a="TILT"; b="COILS OFF"; }
    else if (ready){
        a=g->notice==BALL_SAVED && g->notice_time ? "BALL SAVED" : "HOLD SPACE";
        b=g->notice==BALL_SAVED && g->notice_time ? "SPACE TO SERVE" : "RELEASE TO LAUNCH";
    } else if (id==SKILL){ a="SKILL SHOT"; b="+2400"; }
    else if (id==PING){ a="SONAR CONTACT"; b=g->stage==PEARL ? "+900" : "+300"; }
    else if (id==VENT_HIT){ a="VENT CONTACT"; b="SAMPLE RECEIVED"; }
    else if (id==ORDER_UP){ a="ORDER COMPLETE"; b="DEPTH INCREASED"; }
    else if (id==KEY_STRIKE){ a="VAULT KEY BROKEN"; b="+1800"; }
    else if (id==IRIS_OPEN){ a="THE IRIS OPENS"; b="PEARL EXPOSED"; }
    else if (id==LOCK_BALL){ a="PRESSURE LOCK"; b="FLOODING CHAMBER"; }
    else if (id==MULTIBALL){ a="MULTIBALL"; b="THREE BALLS LIVE"; }
    else if (id==JACKPOT){ a="PEARL ON BOARD"; b="JACKPOT +25000"; }
    else if (id==TILT_WARN){ a="CABINET NUDGE"; b="LET IT SETTLE"; }
    else if (id==BALL_LOST && g->finish){ a="FINAL DRAIN"; b="CLOSING DIVE LOG"; }
    else if (g->watch){ a="WATCH MODE"; b="ENTER TO PLAY"; }
    else if (g->saver){ a="BALL SAVE LIT"; b="N  NUDGE"; }
    else { a="DIVE IN PROGRESS"; b="P  PAUSE"; }
    text_at(212,182,a,AMBER,1);
    text_at(212,194,b,AQUA,1);
}

/* Keep the printed backbox stable during motion. Only changed instrument windows are repainted. */
static void instruments(struct Game *g){
    if (g->score!=score_shown){ score_reels(g->score); score_shown=g->score; }
    int depth=dive_depth(g);
    if (depth!=meter_shown){ meter(g); meter_shown=depth; }
    int ord=g->stage*1000 + g->open_seals*100 + g->pings*10 + g->vents;
    if (ord!=order_shown){ order(g); order_shown=ord; }
    if (g->number!=balls_shown){
        patch(274,47,39,9);
        if (g->watch) text_at(280,48,"WATCH",AMBER,1);
        else {
            text_at(276,48,"BALL",AQUA,1);
            digits(305,48,g->number,1,CREAM,1);
        }
        balls_shown=g->number;
    }
    int ready=0;
    for (int i=0; i<BALLS; ++i) if (g->ball[i].state==READY) ready=1;
    int id = g->tilt ? TILTED : g->notice_time ? g->notice : QUIET;
    int mode=id + 32*(ready + 2*(g->saver>0) + 4*(g->charge ? 1+(g->charge-1)/5 : 0));
    if (mode!=telegraph_shown){ dispatch(g,ready,id); telegraph_shown=mode; }
}

/* Reset gauges along with the print after a sheet has covered the table. */
void show_table(struct Game *g){
    sound_scene(g->stage>=PEARL);
    reset_plate(g->stage>=PEARL ? vault : playfield);
    score_shown=-1;
    order_shown=-1;
    telegraph_shown=-1;
    meter_shown=-1;
    balls_shown=-1;
}

/* Draw insert halos underneath the bats and balls so their silhouettes are always legible. */
void draw_table(struct Game *g){
    if (g->stage>=PEARL && plate!=vault) show_table(g);
    erase_pieces();
    inserts(g);
    if (g->cap_time) descend(g);
    if (g->stage>=PEARL) orrery(g);
    bat(0,g->flip[0]);
    bat(1,g->flip[1]);
    for (int i=0; i<BALLS; ++i){
        struct Ball *b=&g->ball[i];
        if (b->state==READY || b->state==ROLLING) chrome(b,g->stage==PEARL);
    }
    if (g->stage==SALVAGED){
        int y=VAULT_Y-((105-g->finish)/3);
        int r=8+(g->clock/6)%5;
        mark(76,y-15,31,31,1);
        ring(91,y,r,AMBER);
        disc(91,y,6,0x535);
        disc(90,y-1,4,0x967);
        box(88,y-3,3,2,PEARL_WHITE);
    }
    instruments(g);
}

/* Etched cards share one brass clip and cut-corner ivory stock. All page
   changes go through reset_plate, so a previous transient can never erase a card. */
static void sheet(const char *kind, const char *heading){
    reset_plate(backglass);
    box(0,177,GLASS_W,GLASS_H-177,INK);
    box(13,15,297,210,INK);
    box(10,12,297,210,BRASS);
    box(12,14,293,206,CREAM);
    box(17,19,283,196,0x9bd);
    box(18,20,281,194,CREAM);
    box(18,20,281,17,PETROL);
    text_at(24,25,kind,AQUA,1);
    text_at(24,44,heading,INK,2);
    box(24,64,269,1,BRASS);
    for (int x=23; x<=292; x+=269){
        disc(x,19,2,BRASS);
        dot(x-1,18,CREAM);
    }
}

/* Render a boxed operator key on the field card, with its action beside it. */
static void key_row(int y, const char *key, const char *action){
    box(25,y-3,47,14,PETROL);
    text_at(29,y,key,CREAM,1);
    text_at(81,y,action,INK,1);
}

/* Pause preserves the balls, timer, tilt pendulum and plunger until play resumes. */
void show_pause(int sound_on){
    sheet("PELAGIC / CABINET CONTROLS","DIVE ON HOLD");
    key_row(81,"P / ESC","RESUME THIS BALL");
    key_row(104,"H","OPEN THE FIELD GUIDE");
    key_row(127,"S",sound_on ? "SOUND ON / SWITCH OFF" : "SOUND OFF / SWITCH ON");
    key_row(150,"Q","ABANDON DIVE TO TITLE");
    box(24,182,269,1,BRASS);
    text_at(25,194,"THREE BALLS PER DIVE. EARLY DRAINS SAVE.",PETROL,1);
}

/* The second leaf pairs shot names with their actual locations on a pocket field plan. */
void show_guide(int page){
    sheet(page ? "FIELD GUIDE / 2 OF 2" : "FIELD GUIDE / 1 OF 2",
          page ? "DIVE ORDERS" : "AT THE GLASS");
    if (!page){
        key_row(78,"SPACE","HOLD TO CHARGE. RELEASE TO FIRE.");
        key_row(98,"Z / M","LEFT AND RIGHT FLIPPERS.");
        key_row(118,"ARROWS","LEFT / RIGHT ALSO FLIP.");
        key_row(138,"N / UP","NUDGE. THREE QUICK SHOVES TILT.");
        key_row(158,"P / S","PAUSE / TOGGLE SOUND.");
        text_at(25,180,"HOLD A FLIPPER TO CRADLE A SLOW BALL.",PETROL,1);
        text_at(25,195,"ENTER  DIVE ORDERS     ESC  BACK",INK,1);
    } else {
        box(25,73,68,107,PETROL);
        line(30,147,30,88,AQUA); line(30,88,40,78,AQUA);
        line(40,78,77,78,AQUA); line(77,78,88,88,AQUA);
        line(88,88,88,151,AQUA);
        line(30,147,49,165,AQUA); line(88,151,68,165,AQUA);
        line(49,165,56,168,AMBER); line(68,165,62,168,AMBER);
        for (int i=0; i<3; ++i){
            int x=i==0 ? 44 : i==1 ? 73 : 59;
            int y=i==2 ? 111 : 96;
            disc(x,y,4,RED); dot(x-1,y-1,CREAM);
        }
        ring(59,90,4,AMBER);
        line(32,128,37,121,AMBER); line(85,128,81,121,AMBER);
        text_at(102,77,"1  SOUND THE BELLS",INK,1);
        text_at(102,89,"RING ANY THREE POPS.",PETROL,1);
        text_at(102,106,"2  SAMPLE EACH VENT",INK,1);
        text_at(102,118,"HIT BOTH AMBER SIDE BANKS.",PETROL,1);
        text_at(102,135,"3  LOCK THE MOON POOL",INK,1);
        text_at(102,147,"DESCEND TO THE LOWER DECK.",PETROL,1);
        text_at(102,164,"4  OPEN THE PEARL VAULT",INK,1);
        text_at(102,176,"HIT 3 KEYS THEN THE PEARL.",PETROL,1);
        text_at(25,197,"ENTER  BACK TO CABINET",INK,1);
    }
}

/* A fresh machine has genuinely empty score rows. A pearl marks a recovered specimen. */
void show_log(struct Log *log){
    sheet("PELAGIC / PORT AUTHORITY","THE DIVE LOG");
    text_at(28,74,"RANK   CREW       POINTS      DEPTH",PETROL,1);
    for (int i=0; i<PLACES; ++i){
        int y=93+i*17;
        struct Entry *e=&log->ranks[i];
        if (!(i&1)) box(24,y-3,269,14,0xade);
        digits(28,y,i+1,2,INK,1);
        if (e->score){
            text_at(69,y,e->name,INK,1);
            digits(136,y,e->score,7,INK,1);
            digits(208,y,e->depth,4,INK,1);
            text_at(234,y,"M",PETROL,1);
            if (e->pearl){ disc(275,y+3,4,0x535); dot(274,y+1,CREAM); }
        } else text_at(69,y,"---        -------     ----",BRASS,1);
    }
    if (log->damaged) text_at(25,179,"DIVES.LOG HAS NO READABLE SCORE CARD.",RED,1);
    text_at(25,197,"ENTER / ESC  BACK TO CABINET",INK,1);
}

/* A qualifying diver signs the result card before it goes into the persistent log. */
void show_result(struct Game *g, int place, char *name, int failure){
    int won=g->stage==SALVAGED;
    sheet(won ? "SALVAGE RECEIPT / SPECIMEN H-01" : "SALVAGE RECEIPT / END OF SHIFT",
          won ? "PEARL RECOVERED" : "BACK IN PORT");
    text_at(25,77,won ? "ONE BLACK PEARL. ALL HANDS ACCOUNTED FOR." : "THE CREW HAULS YOUR DIVING BELL ABOARD.",PETROL,1);
    text_at(26,99,"POINTS",INK,1); digits(26,112,g->score,7,INK,2);
    text_at(155,99,"DEPTH / METERS",INK,1); digits(155,112,dive_depth(g),4,INK,2);
    box(25,136,267,1,BRASS);
    if (g->watch){
        text_at(26,150,"WATCH DIVE COMPLETE",INK,1);
        text_at(26,170,"ENTER  TAKE THE NEXT SHIFT",PETROL,1);
    } else if (place>=0){
        text_at(26,150,"DIVE LOG PLACE",PETROL,1); digits(115,150,place+1,1,INK,1);
        text_at(26,171,"TYPE INITIALS",INK,1);
        box(112,164,54,22,PETROL);
        text_at(118,168,name,CREAM,2);
        text_at(176,172,"ENTER  SIGN",INK,1);
    } else text_at(26,161,"ENTER  START ANOTHER DIVE",PETROL,1);
    text_at(26,196,failure ? "WRITE /HADAL/DIVES.LOG FAILED. ENTER RETRY." : "ESC  RETURN TO TITLE",failure ? RED : INK,1);
}

/* A standalone cabinet returns to the BIOS-style console on power-down. The
   shell additionally restores its own cursor, colors and input on foreground exit. */
void video_close(void){
    unsigned *words=(unsigned *)pixels;
    for (int i=0; i<PLATE_WORDS; ++i) words[i]=0;
    glass_blit(vga,pixels,BLOCKS,GLASS_H);
    free(pixels);
    load_text_tiles();
    clear_screen();
}
