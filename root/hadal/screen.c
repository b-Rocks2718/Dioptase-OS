/* User-mode glass compositor. The foreground game is the only writer after
   the raw-terminal handshake. Packed plates stay in read-only memory.
   Moving pieces are composited in private RAM before any changed band is sent
   to the borrowed VGA mapping. No vblank atomicity is assumed. */
#include "../crt/sys.h"
#include "../crt/vga.h"
#include "../crt/stdlib.h"
#include "bats.h"
#include "plates.h"
#include "cabinet.h"

#define PLATE_PIXELS 75520   /* 320 x 236 complete rows in the user pixel mapping. */
#define PLATE_WORDS 37760
#define COPY_SPAN 0x8000   /* High bit of a press packet selects a backward pixel copy. */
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
#define MINT 0xbf7
#define ICE_BLUE 0xfd9

extern const unsigned short backglass[BACKGLASS_WORDS];
extern const unsigned short playfield[PLAYFIELD_WORDS];
void glass_blit(volatile void *dst, const void *src, int blocks, int rows);

extern const unsigned short vault[VAULT_WORDS];
extern const unsigned short meridian[MERIDIAN_WORDS];
extern const unsigned short garden[GARDEN_WORDS];
#define CARD_W 124
#define CARD_H 52
extern const unsigned short postcards[DECKS][CARD_H][CARD_W];
extern const unsigned short flippers[BAT_WORDS];
static unsigned short *pixels;
static volatile short *vga;
static unsigned short *plate;
static const unsigned short *mounted_rom;
static unsigned changed[BANDS];
static unsigned transient[BANDS];
static int full_upload;
static int score_shown;
static int order_shown;
static int telegraph_shown;
static int meter_shown;
static int balls_shown;
static int cargo_shown;
static int route_shown=-1;

static void show_route(struct Game *g);

/* Column masks for a seven-pixel instrument lettering set (bit zero is the top). */
static const unsigned char alphabet[41][5] = {
#include "alphabet.inc"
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
        if (c=='-') index=36;
        if (c=='+') index=37;
        if (c=='=') index=38;
        if (c=='/') index=39;
        if (c=='.') index=40;
        if (index >= 0){
            for (int col = 0; col < 5; ++col){
                int bits = alphabet[index][col];
                for (int row = 0; row < 7; ++row){
                    if (bits & 1) box(x+col*scale,y+row*scale,scale,scale,color);
                    bits >>= 1;
                }
            }
        }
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

/* Each trusted ROM packet ends inside the current eight-row band. A high bit
   selects a backward copy from already expanded pixels, which may overlap
   the destination. The press checks every decoded pixel before emitting a ROM. */
static const unsigned short *expand_band(const unsigned short *src, unsigned short *out, int count){
    unsigned short *end=out+count;
    while (out<end){
        int header=*src++;
        int n=header & (COPY_SPAN-1);
        if (header & COPY_SPAN){
            /* Widen before scaling a pixel distance into a byte displacement. */
            unsigned distance=*src++;
            const unsigned short *from=out-distance;
            while (n--) *out++=*from++;
        } else {
            while (n--) *out++=*src++;
        }
    }
    return src;
}

/* Unpack a cold plate into the backing store. Service audio between bands,
   then compose widgets into a separate buffer before publishing any pixels. */
static void reset_plate(const unsigned short *src){
    sound_bridge();
    int cold=src!=mounted_rom;
    mounted_rom=src;
    for (int y=0; y<GLASS_H; y+=8){
        int rows=GLASS_H-y<8 ? GLASS_H-y : 8;
        int at=y*GLASS_W;
        if (cold) src=expand_band(src,plate+at,rows*GLASS_W);
        glass_blit(pixels+at,plate+at,BLOCKS,rows);
        if (!(y%32)) sound_pump();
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
    pixels=malloc(2*PLATE_PIXELS*sizeof(unsigned short));
    if (!pixels) return "cannot allocate two 320x236 glass buffers";
    plate=pixels+PLATE_PIXELS;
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
void show_home(void){ sound_scene(SHELF); reset_plate(backglass); }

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

/* Silhouettes distinguish the current order, a credited target and an optional payout. */
enum TargetLamp { AIM_LAMP, HIT_LAMP, BONUS_LAMP };

/* The same native-pixel arrow, check and hollow diamond appear on the glass and its legend. */
static void lamp_symbol(int x, int y, enum TargetLamp lamp){
    if (lamp==AIM_LAMP){
        for (int row=0; row<=5; ++row){
            box(x-row,y-4+row,2*row+1,1,INK);
            if (row) box(x-row+1,y-4+row,2*row-1,1,AMBER);
        }
        box(x-5,y+2,11,1,INK);
        box(x-2,y+2,5,3,INK);
        box(x-1,y+1,3,3,AMBER);
    } else if (lamp==HIT_LAMP){
        box(x-4,y-4,9,9,INK);
        box(x-5,y-3,11,7,INK);
        line(x-4,y-1,x-1,y+2,MINT);
        line(x-4,y,x-1,y+3,MINT);
        line(x-1,y+2,x+4,y-3,MINT);
        line(x-1,y+3,x+4,y-2,MINT);
    } else {
        for (int row=-4; row<=4; ++row){
            int half=row<0 ? 4+row : 4-row;
            box(x-half-1,y+row,2*half+3,1,INK);
            dot(x-half,y+row,ICE_BLUE);
            dot(x+half,y+row,ICE_BLUE);
        }
    }
}

/* Include the whole symbol in the next frame's restore when a shot changes or a ball crosses it. */
static void field_lamp(int x, int y, enum TargetLamp lamp){
    mark(x-6,y-4,13,9,1);
    lamp_symbol(x,y,lamp);
}

/* Repeatable rubbers flash on impact. Only scored switches latch their check on the playfield. */
static void inserts(struct Game *g){
    int beat=(g->clock/12)&1;
    for (int i=0; i<POPS; ++i){
        const struct Pop *p=&layouts[g->deck].pops[i];
        int flash=g->pop_light[i];
        int hit=g->bells & (1<<i);
        int survey=g->deck==SHELF && (g->stage==SOUNDINGS || hit);
        if (flash){
            int r=p->radius+2+(15-flash)/2;
            mark(p->x-r-1,p->y-r-1,2*r+3,2*r+3,1);
            ring(p->x,p->y,r,flash>7 ? CREAM : AQUA);
            disc(p->x-1,p->y-2,3,PEARL_WHITE);
        }
        if (survey){
            int x=p->x-1;
            int y=p->y-2;
            int r=p->radius-2;
            mark(x-r,y-r,2*r+1,2*r+1,1);
            disc(x,y,r,hit ? PETROL : 0x247);
            ring(x,y,r,hit ? MINT : AMBER);
            lamp_symbol(x,y,hit ? HIT_LAMP : AIM_LAMP);
        }
    }
    int spare=g->stage==PEARL && !g->relief_used &&
              (g->ball[0].state==EMPTY || g->ball[1].state==EMPTY || g->ball[2].state==EMPTY);
    for (int i=0; i<2; ++i){
        int x=i ? 169 : 15;
        int hit=g->vents & (1<<i);
        int lit=g->stage==VENTS || spare || hit;
        if (lit || g->vent_light[i]){
            mark(x-8,102,17,23,1);
            int color=g->vent_light[i] ? PEARL_WHITE : hit ? MINT : spare ? ICE_BLUE : AMBER;
            line(x+(i ? -4 : 4),106,x+(i ? 4 : -4),119,color);
            disc(x,113,2,color);
        }
        if (lit) field_lamp(x,125,hit ? HIT_LAMP : spare ? BONUS_LAMP : AIM_LAMP);
        if (g->sling_light[i]){
            int x1=i ? 164 : 20;
            int x2=i ? 136 : 48;
            mark(i ? 133 : 17,144,35,47,1);
            line(x1,147,x2,186,g->sling_light[i]>6 ? PEARL_WHITE : AMBER);
        }
    }
    if (g->stage==MOON_POOL){
        mark(76,35,29,29,1);
        ring(POOL_X,POOL_Y,beat ? 12 : 10,g->cap_time ? MINT : AMBER);
        ring(POOL_X,POOL_Y,3+(g->clock/4)%6,AQUA);
        field_lamp(POOL_X,POOL_Y+8,g->cap_time ? HIT_LAMP : AIM_LAMP);
    }
    int skill=0;
    for (int i=0; i<BALLS; ++i) if (g->ball[i].state!=EMPTY && g->ball[i].skill) skill=1;
    for (int lane=0; lane<3; ++lane){
        int x=lane==0 ? 48 : lane==1 ? 90 : 133;
        if (skill && lane==g->skill_lane) field_lamp(x,26,BONUS_LAMP);
        else if (g->skill_hits & (1<<lane)) field_lamp(x,26,HIT_LAMP);
    }
}

/* Standing dogs rise from the black slots printed on the wreck. Each fallen
   dog leaves an open path. The salvage bell flashes through the open hatch. */
static void hatch_lamps(struct Game *g){
    int lit=sweep_dog(g);
    const struct Layout *layout=&layouts[WRECK];
    for (int i=0; i<layout->rail_count; ++i){
        const struct Rail *r=&layout->rails[i];
        int dog=r->material-DOG_PORT;
        if (dog<0) continue;
        int x=(r->ax+r->bx)/2;
        int y=(r->ay+r->by)/2;
        int down=g->dogs & (1<<dog);
        field_lamp(x,y+10,down ? HIT_LAMP : AIM_LAMP);
        if (down) continue;
        mark(r->ax-3,71,r->bx-r->ax+7,17,1);
        for (int j=-2; j<=2; ++j)
            line(r->ax,r->ay+j,r->bx,r->by+j,j==-2 ? CREAM : dog==lit ? AMBER : RED);
        disc(x,y,2,INK);
        dot(x,y,dog==lit ? PEARL_WHITE : BRASS);
    }
    if (g->stage==CARGO_HOLD){
        mark(HOLD_X-18,HOLD_Y-18,37,37,1);
        ring(HOLD_X,HOLD_Y,13+(g->clock/7)%4,g->cap_time ? MINT : AMBER);
        field_lamp(HOLD_X,HOLD_Y+10,g->cap_time ? HIT_LAMP : AIM_LAMP);
    }
}

/* Beads travel from the root to the crown inside the physical current. A
   collected flower stays open; an active pump lights the entire watercourse. */
static void current_lamps(struct Game *g){
    for (int side=0; side<2; ++side){
        int root=current_x(side,ROOT_Y);
        int crown=current_x(side,CROWN_Y);
        int done=g->flowers & (1<<side);
        int active=g->flow_time && g->flow_side==side;
        mark(crown-12,CROWN_Y-12,25,25,1);
        for (int i=0; i<4; ++i){
            int off=done ? 6 : active ? 5 : 3;
            int x=crown+(i==0 ? -off : i==1 ? off : 0);
            int y=CROWN_Y+(i==2 ? -off : i==3 ? off : 0);
            disc(x,y,done || active ? 4 : 3,INK);
            disc(x,y,done || active ? 3 : 2,done ? MINT : active ? AQUA : 0x897);
        }
        disc(crown,CROWN_Y,2,done ? AMBER : CREAM);
        if (done){
            field_lamp(root,ROOT_Y-2,HIT_LAMP);
            field_lamp(crown,CROWN_Y+12,HIT_LAMP);
            continue;
        }
        for (int j=0; j<4; ++j){
            int y=ROOT_Y-(g->clock/(active ? 1 : 3)+j*18)%(ROOT_Y-CROWN_Y);
            int x=current_x(side,y);
            mark(x-3,y-1,7,5,1);
            line(x-2,y+2,x,y,active ? CREAM : AQUA);
            line(x,y,x+2,y+2,active ? CREAM : AQUA);
        }
        mark(root-10,ROOT_Y-3,21,8,1);
        line(root-9,ROOT_Y+3,root,ROOT_Y,AMBER);
        line(root,ROOT_Y,root+9,ROOT_Y+3,AMBER);
        if (active) field_lamp(crown,CROWN_Y+12,AIM_LAMP);
        else field_lamp(root,ROOT_Y-2,AIM_LAMP);
    }
}

/* Winding in a specimen and paying out the diving bell share a hoist.
   The cable originates at the switch that actually secured the ball. */
static void winch(struct Game *g){
    struct Ball *b=&g->ball[0];
    int x=b->x/UNIT;
    int start=b->y/UNIT;
    int t=WINCH_TICKS-g->cap_time;
    int y=g->deck==SHELF ? start+t*2 : start-t/2;
    int top=y<start ? y : start;
    int span=y<start ? start-y : y-start;
    mark(x-13,top-11,27,span+26,1);
    line(x,start,x,y,BRASS);
    box(x-4,y-9,9,5,AMBER);
    disc(x,y,8,INK);
    disc(x,y-1,7,g->deck==GARDEN ? AQUA : BRASS);
    ring(x,y-1,6,AMBER);
    disc(x+1,y-2,3,g->deck==WRECK ? AMBER : AQUA);
    dot(x+2,y-3,PEARL_WHITE);
    box(x-5,y+6,11,2,BRASS);
}

/* Plot the ballistic sight with the same gravity and flight time as the coil.
   A wire crossing this dotted trajectory still interrupts a real shot. */
static void sight(struct Game *g, struct Ball *b){
    int x=b->x;
    int y=b->y;
    int vx=(sight_x(g,b->sight)*UNIT-x)/SIGHT_FLIGHT;
    int vy=(sight_y(g)*UNIT-y)/SIGHT_FLIGHT-GRAVITY*(SIGHT_FLIGHT-1)/2;
    for (int t=1; t<=SIGHT_FLIGHT; ++t){
        int last_x=x/UNIT;
        int last_y=y/UNIT;
        x+=vx;
        y+=vy;
        vy+=GRAVITY;
        if (t%2) continue;
        int px=x/UNIT;
        int py=y/UNIT;
        int left=px<last_x ? px : last_x;
        int right=px>last_x ? px : last_x;
        mark(left,py,right-left+2,last_y-py+2,1);
        line(last_x+1,last_y+1,px+1,py+1,INK);
        line(last_x,last_y,px,py,CREAM);
    }
    int tx=sight_x(g,b->sight);
    int ty=sight_y(g);
    mark(tx-7,ty-7,15,15,1);
    ring(tx,ty,6,INK);
    ring(tx,ty,5,AMBER);
    line(tx-7,ty,tx-4,ty,CREAM);
    line(tx+4,ty,tx+7,ty,CREAM);
}

/* A standing key carries its arrow on its brass head. Breaking it leaves only a
   check on the moving arm. The pearl gets its own arrow when the last key falls. */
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
            lamp_symbol(x,y,HIT_LAMP);
            continue;
        }
        for (int t=5; t<=9; t+=2) dot(cx+(x-cx)*t/10,cy+(y-cy)*t/10,AQUA);
        disc(x+1,y+1,7,INK);
        disc(x,y,6,BRASS);
        ring(x,y,6,AMBER);
        lamp_symbol(x,y,AIM_LAMP);
    }
    int open=g->open_seals==OPEN_SEALS;
    disc(cx,cy,11,INK);
    ring(cx,cy,11,open ? AQUA : BRASS);
    disc(cx,cy,7,0x646);
    disc(cx-1,cy-2,5,0xa78);
    box(cx-4,cy-5,4,2,CREAM);
    if (!open){
        for (int i=-1; i<=1; ++i) line(cx-7+i*3,cy+6-i*2,cx+4+i*3,cy-6-i*2,BRASS);
    } else {
        ring(cx,cy,12+(g->clock/4)%5,((g->clock/10)&1) ? AQUA : 0xa77);
        lamp_symbol(cx,cy+13,g->stage==SALVAGED ? HIT_LAMP : AIM_LAMP);
    }
}

/* Exercise the guest's own copy and pointer arithmetic across every packed plate.
   Published ink sums come from the original, full-color native pixels at press time. */
char *prove_plates(void){
    static const unsigned expected[5]={BACKGLASS_INK,PLAYFIELD_INK,MERIDIAN_INK,GARDEN_INK,VAULT_INK};
    unsigned short *decoded=malloc(PLATE_PIXELS*sizeof(unsigned short));
    if (!decoded) return "cannot allocate 320x236 pixels for the plate ink check";
    char *failure=0;
    for (int i=0; i<5 && !failure; ++i){
        const unsigned short *src=backglass;
        if (i==1) src=playfield;
        if (i==2) src=meridian;
        if (i==3) src=garden;
        if (i==4) src=vault;
        for (int y=0; y<GLASS_H; y+=8){
            int rows=GLASS_H-y<8 ? GLASS_H-y : 8;
            src=expand_band(src,decoded+y*GLASS_W,rows*GLASS_W);
        }
        unsigned hash=2166136261u;
        for (int j=0; j<PLATE_PIXELS; ++j) hash=(hash^decoded[j])*16777619u;
        if (hash!=expected[i]){
            if (!i) failure="backglass pixels disagree with the signed press proof";
            if (i==1) failure="Sonar Shelf pixels disagree with the press proof";
            if (i==2) failure="Meridian Wreck pixels disagree with the press proof";
            if (i==3) failure="Glass Garden pixels disagree with the press proof";
            if (i==4) failure="Blackwater pixels disagree with the press proof";
        }
    }
    /* Selftest runs before opening VGA. Exercise the normal compositor against
       its own two RAM buffers so transient erasure is part of the pixel proof. */
    if (!failure){
        pixels=malloc(PLATE_PIXELS*sizeof(unsigned short));
        if (!pixels) failure="cannot allocate the target lamp test frame";
        else {
            plate=decoded;
            failure=prove_target_lamps(pixels);
            free(pixels);
            pixels=0;
            plate=0;
            mounted_rom=0;
        }
    }
    free(decoded);
    return failure;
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

/* Count distinct switch closures. A single-shot order leaves the end of the header clear. */
static void order_tally(int contacts, int total){
    patch(292,139,17,7);
    if (!total) return;
    int hit=0;
    while (contacts){
        ++hit;
        contacts &= contacts-1;
    }
    char tally[4];
    tally[0]='0'+hit;
    tally[1]='/';
    tally[2]='0'+total;
    tally[3]=0;
    text_at(292,139,tally,CREAM,1);
}

/* The order pairs each physical shot with the switch count or reward for that stage. */
static void order(struct Game *g){
    const char *top="SURVEY THE SHELF";
    const char *bottom=g->bells ? "RING A NEW BELL" : "RING TWO BELLS";
    int contacts=0;
    int total=0;
    if (g->stage==SOUNDINGS){ contacts=g->bells; total=2; }
    if (g->stage==VENTS){
        top="SAMPLE VENTS";
        bottom=g->vents==1 ? "HIT RIGHT BANK" : g->vents==2 ? "HIT LEFT BANK" : "HIT BOTH BANKS";
        contacts=g->vents;
        total=2;
    }
    if (g->stage==MOON_POOL){ top="SHOOT MOON POOL"; bottom="LOCK IN THE CUP"; }
    if (g->stage==HATCHES){
        top="DROP HATCH DOGS";
        bottom="LIT DOG PAYS 2500";
        contacts=g->dogs;
        total=DOGS;
    }
    if (g->stage==CARGO_HOLD){ top="SHOOT OPEN HOLD"; bottom="CARGO"; }
    if (g->stage==CURRENTS){
        top=g->flowers==1 ? "RIDE RIGHT PLUME" : g->flowers==2 ? "RIDE LEFT PLUME" : "RIDE EITHER PLUME";
        bottom="SHOOT UP THE ROOT";
        if (g->flow_time) bottom=g->flow_side ? "HOLD M TO PUMP" : "HOLD Z TO PUMP";
        if (g->flowers==3){ top="LENS RECOVERED"; bottom="PEARL PAYS DOUBLE"; }
        contacts=g->flowers;
        total=2;
    }
    if (g->stage==PEARL){
        if (g->open_seals==OPEN_SEALS){ top="SHOOT THE PEARL"; bottom="JACKPOT"; }
        else {
            top="HIT ORBITING KEYS";
            bottom="TO OPEN THE IRIS";
            contacts=g->open_seals;
            total=KEYS;
        }
    }
    if (g->stage==SALVAGED){ top="PEARL RECOVERED"; bottom="RETURN TO PORT"; }
    order_tally(contacts,total);
    patch(210,148,103,24);
    text_at(212,150,top,CREAM,1);
    text_at(212,163,bottom,AQUA,1);
    if (g->stage==CARGO_HOLD) digits(265,163,cargo_value(g),4,AMBER,1);
    if (g->stage==PEARL && g->open_seals==OPEN_SEALS)
        digits(265,163,jackpot_value(g),5,AMBER,1);
}

/* The telegraph prioritizes plunger feedback and important notices over idle status. */
static void dispatch(struct Game *g, int ready, int id, int cradle){
    patch(209,180,104,23);
    const char *a="";
    const char *b="";
    if (ready && g->charge){
        text_at(212,182,"SPRING TENSION",AQUA,1);
        for (int i=0; i<12; ++i) box(213+i*8,194,6,5,g->charge>i*5 ? AMBER : PETROL);
        return;
    }
    if (id==TILTED){ a="TILT"; b="COILS OFF"; }
    else if (cradle>=0){
        a=cradle ? "TAP Z TO AIM" : "TAP M TO AIM";
        b=cradle ? "RELEASE M TO FIRE" : "RELEASE Z TO FIRE";
    } else if (ready && id==BELL_RESCUE){ a="BELL RESCUE"; b="SPACE TO SERVE"; }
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
    else if (id==JACKPOT || id==LENS_ABOARD || id==BELL_ABOARD){
        text_at(212,182,id==JACKPOT ? "PEARL ON BOARD" : id==LENS_ABOARD ? "GLASS LENS ABOARD" : "SHIP BELL ABOARD",AMBER,1);
        text_at(212,194,"+",AQUA,1);
        digits(220,194,g->paid,g->paid>=10000 ? 5 : 4,CREAM,1);
        return;
    }
    else if (id==HATCH_OPEN){ a="HOLD IS FLOODING"; b="CASH THE BELL"; }
    else if (id==SWEEP_HIT){ a="LANTERN SHOT"; b="+2500"; }
    else if (id==DOG_DOWN){ a="HATCH DOG DOWN"; b="+700"; }
    else if (id==FLOW_LIT){ a="ROOT PRIMED"; b="RIDE TO THE CROWN"; }
    else if (id==BLOOM){ a="FIRST BLOOM"; b="12S TO LINK BOTH"; }
    else if (id==ADD_BALL){ a="RELIEF BALL"; b="MAGAZINE EMPTY"; }
    else if (id==TILT_WARN){ a="CABINET NUDGE"; b="LET IT SETTLE"; }
    else if (id==BALL_LOST && g->finish){ a="FINAL DRAIN"; b="CLOSING DIVE LOG"; }
    else if (g->deck==VAULT && !g->relief_used && jackpot_value(g)<(g->cargo&GLASS_LENS ? 90000 : 45000)){
        a="ADD A BALL";
        b=g->vents==1 ? "HIT RIGHT BANK" : g->vents==2 ? "HIT LEFT BANK" : "HIT BOTH BANKS";
    }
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
    int detail=g->bells+8*g->vents;
    if (g->stage==HATCHES) detail=g->dogs;
    if (g->stage==CARGO_HOLD) detail=cargo_value(g);
    if (g->stage==CURRENTS) detail=g->flowers+4*(g->flow_time ? g->flow_side+1 : 0);
    if (g->stage==PEARL) detail=g->open_seals+8*(jackpot_value(g)/1000);
    int ord=g->stage*10000+detail;
    if (ord!=order_shown){ order(g); order_shown=ord; }
    if (g->number!=balls_shown){
        patch(210,47,103,9);
        if (g->watch) text_at(280,48,"WATCH",AMBER,1);
        else {
            if (g->practice){
                box(211,48,47,7,INK);
                text_at(211,48,"PRACTICE",AMBER,1);
            }
            text_at(265,48,"BALL",AQUA,1);
            digits(291,48,g->number,1,CREAM,1);
            text_at(297,48,"/3",AQUA,1);
        }
        balls_shown=g->number;
    }
    int cargo=g->cargo+4*g->bell_save;
    if (cargo!=cargo_shown){
        patch(285,5,30,17);
        if (g->cargo & SHIP_BELL){
            disc(292,13,7,INK);
            disc(292,12,3,g->bell_save ? AMBER : BRASS);
            box(288,15,9,2,g->bell_save ? CREAM : BRASS);
            dot(292,18,AMBER);
        }
        if (g->cargo & GLASS_LENS){
            disc(307,13,7,INK);
            ring(307,13,5,AQUA);
            disc(307,13,3,0x8a5);
            dot(306,12,PEARL_WHITE);
        }
        cargo_shown=cargo;
    }
    int ready=0;
    int cradle=-1;
    for (int i=0; i<BALLS; ++i){
        if (g->ball[i].state==READY) ready=1;
        if (g->ball[i].state==CRADLED) cradle=g->ball[i].side;
    }
    int id=g->tilt ? TILTED : g->notice_time ? g->notice : QUIET;
    int mode=id+32*(ready+2*(g->saver>0)+4*(g->charge ? 1+(g->charge-1)/5 : 0));
    mode+=2048*(cradle+1)+8192*(g->vents+4*g->relief_used);
    if (g->deck==VAULT) mode+=65536*(jackpot_value(g)/1000);
    if (mode!=telegraph_shown){ dispatch(g,ready,id,cradle); telegraph_shown=mode; }
}

/* All pictures are full-resolution native plates; changing decks invalidates every gauge. */
static const unsigned short *table_plate(int deck){
    if (deck==WRECK) return meridian;
    if (deck==GARDEN) return garden;
    if (deck==VAULT) return vault;
    return playfield;
}

/* Restore the right print after a modal sheet, including a pending voyage choice. */
void show_table(struct Game *g){
    if (g->chart_time){ show_route(g); return; }
    sound_scene(g->deck);
    reset_plate(table_plate(g->deck));
    lamp_symbol(214,211,AIM_LAMP);
    text_at(222,208,"AIM",AMBER,1);
    lamp_symbol(247,211,HIT_LAMP);
    text_at(255,208,"HIT",MINT,1);
    lamp_symbol(278,211,BONUS_LAMP);
    text_at(285,208,"BONUS",ICE_BLUE,1);
    route_shown=-1;
    score_shown=-1;
    order_shown=-1;
    telegraph_shown=-1;
    meter_shown=-1;
    balls_shown=-1;
    cargo_shown=-1;
}

/* Draw insert halos and sight marks under the mechanical pieces and the balls. */
void draw_table(struct Game *g){
    if (g->chart_time){
        if (mounted_rom!=backglass || route_shown!=g->choice) show_route(g);
        return;
    }
    if (mounted_rom!=table_plate(g->deck)) show_table(g);
    erase_pieces();
    inserts(g);
    if (g->deck==WRECK) hatch_lamps(g);
    if (g->deck==GARDEN) current_lamps(g);
    if (g->deck==VAULT) orrery(g);
    if (g->cap_time) winch(g);
    for (int i=0; i<BALLS; ++i) if (g->ball[i].state==CRADLED) sight(g,&g->ball[i]);
    bat(0,g->flip[0]);
    bat(1,g->flip[1]);
    for (int i=0; i<BALLS; ++i){
        struct Ball *b=&g->ball[i];
        if (b->state==READY || b->state==ROLLING || b->state==CRADLED) chrome(b,g->deck==VAULT);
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

/* Names on the manifest match the plates mounted inside the cabinet. */
static const char *site_name(int deck){
    if (deck==WRECK) return "MERIDIAN WRECK";
    if (deck==GARDEN) return "GLASS GARDEN";
    if (deck==VAULT) return "BLACKWATER";
    return "SONAR SHELF";
}

/* The brass clip holds an illustration-only print. Captions never pass through a scaler. */
static void postcard(int x, int y, int deck){
    const unsigned short *src=postcards[deck][0];
    box(x-2,y-2,CARD_W+4,CARD_H+4,BRASS);
    for (int row=0; row<CARD_H; ++row){
        unsigned short *dst=pixels+(y+row)*GLASS_W+x;
        for (int col=0; col<CARD_W; ++col) *dst++=*src++;
    }
}

/* A practice ticket starts any single plate and keeps ranked expeditions separate. */
void show_chart(int deck){
    sound_scene(SHELF);
    sheet("PELAGIC / UNRANKED PRACTICE","CHART ROOM");
    text_at(25,74,"CHOOSE A PLAYFIELD",PETROL,1);
    for (int i=0; i<DECKS; ++i){
        int y=94+19*i;
        if (i==deck) box(25,y-4,131,15,PETROL);
        disc(31,y+3,2,i==deck ? AMBER : BRASS);
        text_at(39,y,site_name(i),i==deck ? CREAM : INK,1);
    }
    postcard(168,91,deck);
    const char *prize="THE MOON POOL";
    if (deck==WRECK) prize="THE SHIP BELL";
    if (deck==GARDEN) prize="THE GLASS LENS";
    if (deck==VAULT) prize="THE BLACK PEARL";
    text_at(169,154,prize,INK,1);
    text_at(25,178,"THREE BALLS. THIS TICKET PLAYS ONE SITE.",PETROL,1);
    text_at(25,198,"ARROWS  PICK     ENTER  PLAY     ESC  BACK",INK,1);
}

/* The fork is only offered with the ball safe in the bell. The live choice
   spells out the benefit of each specimen before the diver sets a course. */
static void show_route(struct Game *g){
    sheet("PELAGIC / EXPEDITION CHART",g->cargo ? "PRESS YOUR LUCK" : "CHOOSE A SITE");
    for (int i=0; i<2; ++i){
        int x=i ? 165 : 27;
        int deck=route_deck(g,i);
        int selected=i==g->choice;
        box(x-4,72,132,94,selected ? PETROL : 0xade);
        postcard(x,78,deck);
        text_at(x,137,site_name(deck),selected ? CREAM : INK,1);
        const char *prize=deck==WRECK ? "SAVE ONE DRAIN" : deck==GARDEN ? "DOUBLE THE PEARL" : "GO FOR THE PEARL";
        text_at(x,151,prize,selected ? AQUA : PETROL,1);
        if (selected) box(x-2,73,128,2,AMBER);
    }
    text_at(25,178,g->cargo ? "TRY ANOTHER SITE ON YOUR REMAINING BALLS." : "ONE RECOVERY OPENS THE BLACKWATER VAULT.",PETROL,1);
    text_at(25,198,g->watch ? "WATCH DIVE     ENTER  START YOUR OWN" : "Z / M  PICK     SPACE OR ENTER  DIVE",INK,1);
    route_shown=g->choice;
}

/* Render a boxed operator key on the field card, with its action beside it. */
static void key_row(int y, const char *key, const char *action){
    box(25,y-3,47,14,PETROL);
    text_at(29,y,key,CREAM,1);
    text_at(81,y,action,INK,1);
}

/* Pause preserves the balls, timer, tilt pendulum and plunger until play resumes. */
void show_pause(int sound_on, int practice){
    sheet("PELAGIC / CABINET CONTROLS","DIVE ON HOLD");
    key_row(81,"P / ESC","RESUME THIS BALL");
    key_row(104,"H","OPEN THE FIELD GUIDE");
    key_row(127,"S",sound_on ? "SOUND ON / SWITCH OFF" : "SOUND OFF / SWITCH ON");
    key_row(150,"Q",practice ? "RETURN TO THE CHART ROOM" : "ABANDON DIVE TO TITLE");
    box(24,182,269,1,BRASS);
    text_at(25,194,"THREE BALLS PER DIVE. EARLY DRAINS SAVE.",PETROL,1);
}

/* Each field-guide leaf pairs a site photograph with its physical shots and
   reward. Opening the guide during play bookmarks the currently mounted plate. */
void show_guide(int page){
    if (!page){
        sheet("FIELD GUIDE / AT THE GLASS","BALL CONTROL");
        key_row(80,"SPACE","HOLD TO CHARGE. RELEASE TO SERVE.");
        key_row(100,"Z / M","TAP TO FLIP. HOLD TO CATCH.");
        key_row(120,"CAUGHT","TAP THE OTHER BAT TO AIM.");
        key_row(140,"SHOOT","RELEASE THE BAT HOLDING THE BALL.");
        key_row(160,"N / UP","NUDGE. THREE QUICK SHOVES TILT.");
        text_at(25,179,"LEFT / RIGHT ALSO FLIP. P PAUSES. S MUTES.",PETROL,1);
    } else {
        int deck=page-1;
        sheet("FIELD GUIDE / EXPEDITION CHART",site_name(deck));
        postcard(26,75,deck);
        const char *depth="0200-1800 M";
        const char *specimen="MOON POOL";
        const char *reward="OPENS THE CHART";
        const char *a="RING TWO DIFFERENT BELLS TO SURVEY THE SHELF.";
        const char *b="A LIT TOP-LANE SKILL SHOT SKIPS THE SURVEY.";
        const char *c="THEN HIT BOTH SIDE BANKS AND THE MOON POOL.";
        const char *e="AT THE SPRING Z/M MOVES THE LIT SKILL LANE.";
        if (deck==WRECK){
            depth="3200 M"; specimen="SHIP BELL"; reward="SAVES ONE DRAIN";
            a="DROP THE THREE DOGS ACROSS THE CARGO HATCH.";
            b="THE MOVING LANTERN PAYS 2500 FOR A LIT DOG.";
            c="SHOOT THE OPEN HOLD TO LIFT THE SHIP BELL.";
            e="THE FLOOD LOWERS ITS VALUE FROM 8000 TO 2000.";
        } else if (deck==GARDEN){
            depth="4800 M"; specimen="GLASS LENS"; reward="DOUBLES THE PEARL";
            a="SHOOT UP THROUGH A ROOT AT THE BOTTOM.";
            b="HOLD ITS FLIPPER TO PUMP WATER TO THE CROWN.";
            c="BLOOM BOTH CROWNS TO GROW THE GLASS LENS.";
            e="LINK THE TWO WITHIN 12 SECONDS FOR 4000 MORE.";
        } else if (deck==VAULT){
            depth="6800 M"; specimen="BLACK PEARL"; reward="UP TO 90000";
            a="HIT ALL THREE ORBITING KEYS THEN THE PEARL.";
            b="AFTER A DRAIN HIT BOTH BANKS TO ADD ONE BALL.";
            c="ONE BALL PAYS 25000. EACH EXTRA ADDS 10000.";
            e="THE GLASS LENS DOUBLES THE ENTIRE JACKPOT.";
        }
        text_at(161,78,depth,PETROL,1);
        text_at(161,97,specimen,INK,1);
        text_at(161,113,reward,PETROL,1);
        text_at(25,138,a,INK,1);
        text_at(25,151,b,PETROL,1);
        text_at(25,164,c,INK,1);
        text_at(25,177,e,PETROL,1);
    }
    text_at(25,198,"ARROWS  TURN PAGE     H / ESC  CLOSE",INK,1);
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
    if (g->practice){
        int cleared=g->stage==SALVAGED || g->ball[0].state==LOCKED;
        sheet("PELAGIC / PRACTICE TICKET",cleared ? "SITE CLEARED" : "BACK ON DECK");
        postcard(26,78,g->deck);
        text_at(160,84,site_name(g->deck),INK,1);
        text_at(160,104,"POINTS",PETROL,1);
        digits(160,116,g->score,7,INK,2);
        text_at(26,153,"ENTER  PLAY THIS SITE AGAIN",INK,1);
        text_at(26,175,"C / ESC  CHOOSE ANOTHER PLAYFIELD",PETROL,1);
        return;
    }
    int won=g->stage==SALVAGED;
    sheet(won ? "SALVAGE RECEIPT / SPECIMEN H-01" : "SALVAGE RECEIPT / END OF SHIFT",
          won ? "PEARL RECOVERED" : "BACK IN PORT");
    text_at(25,77,won ? "ONE BLACK PEARL. ALL HANDS ACCOUNTED FOR." : "THE CREW HAULS YOUR DIVING BELL ABOARD.",PETROL,1);
    text_at(26,99,"POINTS",INK,1); digits(26,112,g->score,7,INK,2);
    text_at(155,99,"DEPTH / METERS",INK,1); digits(155,112,logged_depth(g),4,INK,2);
    box(25,136,267,1,BRASS);
    if (g->cargo) text_at(26,181,g->cargo==(SHIP_BELL|GLASS_LENS) ? "CARGO / SHIP BELL + GLASS LENS" :
        (g->cargo&SHIP_BELL) ? "CARGO / SHIP BELL" : "CARGO / GLASS LENS",PETROL,1);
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
