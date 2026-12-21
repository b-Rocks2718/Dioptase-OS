/* All drawing except the final word-aligned copy targets private RAM. The
   terminal waits on the foreground program. No other process should print
   while our borrowed mappings displace the text layer. */
#include "video.h"
#include "atlas.h"
#ifndef HOST
#include "../crt/sys.h"
#include "../crt/vga.h"
#endif

#define ROW_WORDS 160  /* Two pixels per aligned store. */
static unsigned words[HEIGHT][ROW_WORDS];
unsigned short *pixels;
unsigned char *atlas;
#ifndef HOST
static volatile short *display;
void ink_rows(volatile void *dst, void *src, int rows, int skip);
void reflect_row(void *dst, void *src, unsigned tint);
void ink_box(unsigned short *dst, int w, int h, int color);
void ink_runs(unsigned short *dst, unsigned *first, unsigned *end, unsigned short *palette,
              int x, int y, int dir, int tint);
#else
/* Portable reference for the native scanline copier in blit.s. */
static void ink_rows(unsigned short *dst, unsigned short *src, int rows, int skip) {
    while (rows--) {
        for (int i=0;i<WIDTH;i++) *dst++=*src++;
        src+=skip/2;
    }
}

/* Both RGB halves of a guest word have the same tint. */
static void reflect_row(unsigned short *dst, unsigned short *src, unsigned tint) {
    for (int i=0;i<WIDTH;i++) dst[i]=((src[i]&0xeee)>>1)+(tint&0xfff);
}
#endif

/* Assign the aligned working buffer without requesting any device mapping. */
void frame_init(void) {
    pixels=(unsigned short *)words;
}

/* Overlay two 8x8 tiles. Tile 0 exposes the pixel buffer and tile 1 hides the
   final four partly unmapped rows. Only tile entries at 0x7fbd000..0x7fbf57f
   and the first two patterns at 0x7fe8000..0x7fe80ff are written. Device
   mappings belong to the process until exit. The shell restores text mode. */
int video_init(void) {
    frame_init();
#ifndef HOST
    display=get_pixel_fb();
    volatile short *tiles=get_tile_fb();
    volatile short *map=get_tilemap();
    if (display==(volatile short *)-1 || tiles==(volatile short *)-1 ||
        map==(volatile short *)-1) return 0;
    set_tile_scale(0);
    set_pixel_scale(0);
    set_hscroll(0);
    set_vscroll(0);
    int area=TILE_HEIGHT*TILE_HEIGHT;
    for (int i=0;i<area;i++) {
        map[i]=(short)0xf000;
        map[i+area]=BLACK;
    }
    for (int i=0;i<FB_NUM_TILES;i++) tiles[i]=i>=FB_NUM_TILES-TILE_ROW_WIDTH;
    for (int i=0;i<NUM_SPRITES;i++) set_sprite_coords(i,HIDDEN_SPRITE_COORD,HIDDEN_SPRITE_COORD);
#endif
    return 1;
}

/* The sole publication point. No mid-frame writes are assumed atomic. */
void present(void) {
#ifndef HOST
    ink_rows(display,words,HEIGHT,0);
#endif
}

/* Keep effects clipped when the fighters touch either edge of the camera. */
void spot(int x, int y, int color) {
    if ((unsigned)x<WIDTH && (unsigned)y<HEIGHT) pixels[y*WIDTH+x]=color;
}

/* Intersect rectangles before computing their destination pointers. */
void rect(int x, int y, int w, int h, int color) {
    if (x<0) { w+=x; x=0; }
    if (y<0) { h+=y; y=0; }
    if (x+w>WIDTH) w=WIDTH-x;
    if (y+h>HEIGHT) h=HEIGHT-y;
    if (w<=0 || h<=0) return;
#ifndef HOST
    ink_box(pixels+y*WIDTH+x,w,h,color);
#else
    for (int i=0;i<h;i++) {
        unsigned short *p=pixels+(y+i)*WIDTH+x;
        for (int j=0;j<w;j++) p[j]=color;
    }
#endif
}

/* Integer error accumulation keeps the trails continuous at every slope. */
void line(int x, int y, int xx, int yy, int color) {
    int dx=distance(x,xx);
    int dy=-distance(y,yy);
    int sx=x<xx ? 1 : -1;
    int sy=y<yy ? 1 : -1;
    int err=dx+dy;
    for (;;) {
        spot(x,y,color);
        if (x==xx && y==yy) break;
        int next=err*2;
        if (next>=dy) { err+=dy; x+=sx; }
        if (next<=dx) { err+=dx; y+=sy; }
    }
}

/* Taper and split the ends of a horizontal ink stroke. */
void brush(int x, int y, int w, int h, int color) {
    for (int j=0;j<h;j++) {
        int a=(j*17%5)+(h-j)/3;
        int b=(j*11%7)+j/3;
        rect(x+a,y+j,w-a-b,1,color);
    }
}

/* The crossing diamond motif links the gauges, focus reticle and menu. */
void diamond(int x, int y, int size, int c) {
    for (int i=-size;i<=size;i++) {
        int r=size-distance(i,0);
        rect(x-r,y+i,r+r+1,1,c);
    }
}

/* Dialog insets have a broken gold keyline and dark plum interior. */
void window(int x, int y, int w, int h) {
    rect(x-2,y-2,w+4,h+4,BLACK);
    rect(x,y,w,h,INDIGO);
    rect(x,y,w,1,BRASS);
    rect(x,y+h-1,w,1,BRASS);
    for (int i=x+3;i<=x+w-4;i+=w-7) {
        diamond(i,y,2,GOLD);
        diamond(i,y+h-1,2,GOLD);
    }
}

/* Hand-set columns, least-significant bit at the top. Small letters are
   retained in the signature. Other inscriptions use compact capitals. */
static const unsigned char font[][5]={
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {65,127,65,0,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {7,8,112,8,7},{97,81,73,69,67},
    {62,81,73,69,62},{68,66,127,64,64},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},
    {8,8,8,8,8},{96,96,0,0,0},{64,48,8,6,1},{8,8,62,8,8},
    {95,0,0,0,0},{54,0,0,0,0},{28,34,65,0,0},{65,34,28,0,0},
    {72,84,84,84,32},{4,63,68,64,0},{124,8,4,4,0},{32,84,84,84,120},
    {0,0,0,0,0}
};

/* Spaces have an advance but no ink. Unavailable characters use that gap. */
static int glyph(int c) {
    if (c>='A' && c<='Z') return c-'A';
    if (c>='0' && c<='9') return c-'0'+26;
    if (c=='-') return 36;
    if (c=='.') return 37;
    if (c=='/') return 38;
    if (c=='+') return 39;
    if (c=='!') return 40;
    if (c==':') return 41;
    if (c=='(') return 42;
    if (c==')') return 43;
    if (c=='s') return 44;
    if (c=='t') return 45;
    if (c=='r') return 46;
    if (c=='a') return 47;
    return 48;
}

/* Keep the narrow glyphs and their trailing bearings consistent at both sizes. */
static int advance(int g) {
    if (g==8 || g==42 || g==43 || g==48) return 4;
    if (g==37 || g==40 || g==41) return 3;
    if (g==45 || g==46) return 5;
    return 6;
}

/* Measure a one-pixel em inscription for centering or clipping a menu band. */
int width(char *s) {
    int n=0;
    while (*s) n+=advance(glyph(*s++));
    return n;
}

/* The two sizes share outlines. Culling whole columns keeps HUD text cheap. */
static void print_at(int x, int y, char *s, int c, int size) {
    while (*s) {
        int g=glyph(*s++);
        int n=advance(g);
        for (int j=0;j<n-1;j++) {
            int bits=font[g][j];
            int yy=y;
            while (bits) {
                if (bits&1) {
                    if (size==1) spot(x+j,yy,c);
                    else rect(x+j*2,yy,2,2,c);
                }
                bits>>=1;
                yy+=size;
            }
        }
        x+=n*size;
    }
}

/* Left-aligned caption in native pixels. */
void text(int x, int y, char *s, int c) {
    print_at(x,y,s,c,1);
}

/* Center small legends around a moving point or window. */
void center(int x, int y, char *s, int c) {
    print_at(x-width(s)/2,y,s,c,1);
}

/* Double-size title used for announcements and the result card. */
void large(int x, int y, char *s, int c) {
    print_at(x-width(s),y,s,c,2);
}

/* A solid backing keeps combat instructions legible in all five landscapes. */
void label(int x, int y, char *s, int c) {
    int n=width(s);
    x=between(x,7+n/2,WIDTH-7-n/2);
    rect(x-n/2-3,y-2,n+5,11,BLACK);
    text(x-n/2,y,s,c);
}

/* Fixed digit fields never shift the neighboring gauges. */
void number(int x, int y, int value, int digits, int shade) {
    char buf[10];
    buf[digits]=0;
    for (int i=digits-1;i>=0;i--) {
        buf[i]='0'+value%10;
        value/=10;
    }
    text(x,y,buf,shade);
}

/* A quarter wave mirrored about its endpoints, with peak amplitude 64. */
int wave(int tick) {
    static const int s[17]={0,6,12,19,24,30,36,41,45,49,53,56,59,61,63,64,64};
    int phase=tick&31;
    int r=s[phase>16 ? 32-phase : phase];
    return tick&32 ? -r : r;
}

/* Map, gold, snow, rain and glowing ash move on independent depth planes. */
static void weather(int stage, int time, int origin, int near) {
    int count=near ? 14 : 31;
    if (stage==3) count*=2;
    for (int j=near*51;j<near*51+count;j++) {
        int speed=1+(j%3)+near;
        int u=wave(time/2+j*23);
        int x=((j*157+time*speed/3+u/5+500+origin*(near+1))%344)-12;
        int y=(j*137+time*speed/(stage==1 ? 4 : 2))%238;
        if (stage==3) {
            y=(j*137+time*6)%234;
            line(x,y,x-2,y+6+near*3,near ? IVORY : RGB(0x9cb));
        } else if (stage==1) {
            spot(x,y,WHITE);
            if (near && u>0) spot(x+1,y,ICE);
        } else if (stage>=2) {
            y=212-y;
            rect(x,y,1,near+1,j%3 ? GOLD : IVORY);
            if (near) spot(x+1,y+2,FLAME);
        } else {
            int c=near ? RED : j%2 ? WINE : FLAME;
            rect(x,y,2+near,1,c);
            spot(x+(u>0 ? 2+near : -1),y-1,c);
            if (near) { spot(x+1,y+1,FLAME); spot(x+2,y,GOLD); }
        }
    }
}

/* Petals blow across the close-up while the blade catches a sliding glint. */
void cover(int time) {
    ink_rows(pixels,(unsigned short *)atlas,HEIGHT,0);
    for (int i=0;i<23;i++) {
        int x=(time*(2+i%3)/3+57*i)%212+139;
        int y=(i*107+time/2+12+wave(i*11+time/3)/6)%235;
        int c=i%3==0 ? GOLD : RED;
        line(x,y,x+3,y+wave(i*5+time)/24,c);
        spot(x+1,y+1,FLAME);
    }
    int x=155+time%340;
    if (x<WIDTH) {
        int y=230-(x-155)/3;
        line(x-9,y+3,x+9,y-3,WHITE);
        line(x-1,y-5,x+1,y+5,GOLD);
        diamond(x,y,2,WHITE);
    }
}

/* Each pose starts with an index into the run array, followed by the tie,
   grip and blade-tip coordinates packed as unsigned byte pairs. */
static unsigned *cel(int who, int pose) {
    return (unsigned *)(atlas+CELS)+(who*POSES+pose)*4;
}

/* Mirror each nontransparent ink run about the planted foot. Restrict both
   endpoints before forming a framebuffer pointer, including while dashing. */
static void actor(unsigned *key, int x, int y, int face, int tint) {
    unsigned *runs=(unsigned *)(atlas+BRUSHES);
    unsigned short *palette=(unsigned short *)(atlas+COLORS);
    unsigned last=key[4];
    if (last>(COLORS-BRUSHES)/4) return;
#ifndef HOST
    if (key[0]<last)
        ink_runs(pixels,runs+key[0],runs+last,palette,x-face*PIVOT_X,y-PIVOT_Y,face,tint);
#else
    int base=y-PIVOT_Y;

    for (unsigned i=key[0];i<last;i++) {
        unsigned span=runs[i];
        int row=base+((span>>8)&255);
        if (row<0 || row>=HEIGHT) continue;
        int offset=(int)(span&255)-PIVOT_X;
        int n=(span>>16)&255;
        int left=x+(face>0 ? offset : 1-offset-n);
        if (left<0) { n+=left; left=0; }
        if (left+n>WIDTH) n=WIDTH-left;
        if (n<=0) continue;
        int c=tint ? tint : palette[span>>24];
        unsigned short *dest=pixels+row*WIDTH+left;
        for (int j=0;j<n;j++) dest[j]=c;
    }
#endif
}

/* Two light strips bend out of phase with the main silk tail. Speed lifts
   the cloth during lunges. No hidden physics state is needed for a replay. */
static void scarf(unsigned *key, int x, int y, int face, int time, int speed) {
    x+=face*((int)(key[1]&255)-PIVOT_X);
    y+=((int)(key[1]>>8)&255)-PIVOT_Y;
    int last=y;
    int length=53+speed;
    for (int i=0;i<length;i++) {
        int yy=y+i*(8-speed)/64+(i+8)*wave(i-time*2/3)/440+i*wave(i*2-time)/1000;
        int xx=x-i*face;
        int w=6-i*5/length;
        int fold=wave(i-time*2/3+12)>0;
        int low=yy<last ? yy : last;
        int high=yy>last ? yy : last;
        if ((unsigned)xx<WIDTH) {
            rect(xx,low,1,w+high-low,fold ? RED : WINE);
            spot(xx,yy,fold ? FLAME : RED);
            if (i<length*3/4) spot(xx,yy+w+2+i*wave(3*i/2-time)/560,RED);
        }
        last=yy;
    }
}

/* Draw the swept cutting edge between adjacent pose tips. Concentric ribbons
   taper toward the oldest key, outlining the arc without covering the body. */
static void slash(struct Actor *a, int x, int y, int frame, int c) {
    int j=(frame-32)%12;
    if (j<4 || j>10) return;
    int w=between(10-j,1,4);
    for (int k=0;k<w && j-k>=4;k++) {
        unsigned *p=cel(a->skin,frame-k);
        unsigned *q=cel(a->skin,frame-k-1);
        int a0=(int)(p[3]&255)-PIVOT_X;
        int a1=(int)(q[3]&255)-PIVOT_X;
        int b0=(int)((p[3]>>8)&255)-PIVOT_Y;
        int b1=(int)((q[3]>>8)&255)-PIVOT_Y;
        for (int i=0;i<=w-k;i++) {
            int m=32-i;
            int col=!i ? IVORY : i==1 && !k ? WHITE : c;
            line(x+a->face*a0*m/32,y+b0*m/32,x+a->face*a1*m/32,y+b1*m/32,col);
        }
    }
}

/* A shrinking ring becomes a bright four-point star when a strike can be
   parried. Red low attacks deliberately use a different silhouette. */
static void tell(struct Duel *d, struct Actor *a, unsigned *p, int x, int y) {
    int r=-a->age;
    if (a->move==CAST || r<=0) return;
    int now=r<=signal_time(d);
    int low=a->move==LOW;
    int c=low ? RED : GOLD;
    x+=a->face*((int)(p[3]&255)-PIVOT_X);
    y+=(int)((p[3]>>8)&255)-PIVOT_Y;
    x=between(x,10,309);
    y=between(y,36,173);
    int size=between(r,4,28);
    for (int i=0;i<64;i+=2)
        spot(x+wave(i)*size/64,y+wave(i+16)*size/64,c);
    if (now) {
        if (low) {
            diamond(x,y,9,RED);
            rect(x-1,y-6,3,7,IVORY);
            rect(x-1,y+3,3,2,WHITE);
        } else {
            line(x-21,y,x+21,y,GOLD);
            line(x,y-15,x,y+15,GOLD);
            diamond(x,y,7,FLAME);
            diamond(x,y,4,WHITE);
        }
    }
}

/* Draw one actor in arena coordinates. The dark twin left by a dash and
   the long bright line of an art are independent of the weapon's hitbox. */
static void fighter(struct Duel *d, int i, int origin, int floor, int time) {
    struct Actor *a=&d->a[i];
    int f=posture(a);
    unsigned *p=cel(a->skin,f);
    int x=origin+a->x;
    int y=floor-a->y;
    int c=i ? TEAL : RED;
    int rush=a->action==DASH || a->action==BURST;
    if (rush) {
        int sign=a->action==DASH ? (a->dx<0 ? -1 : 1) : a->face;
        actor(p,x-sign*24,y,sign,i ? RGB(0x258) : WINE);
        for (int j=0;j<8;j++) {
            int yy=y-6-(time*3+j*11)%30;
            line(x,yy,x-sign*(31+j*6),yy,j%2 ? c : IVORY);
        }
    }
    if (!a->skin && a->action!=FALL) scarf(p,x,y,a->face,time,rush ? 20 : a->walk ? 8 : 0);
    if (a->action==SWING && a->age<6)
        slash(a,x,y,f,a->move==LOW ? RED : i ? GOLD : c);
    int tint=a->hurt>9 && a->action!=FALL ? IVORY : 0;
    actor(p,x,y,a->face,tint);
    if (a->action==SWING && (i || d->versus)) tell(d,a,p,x,y);
    if (a->action==DEFLECT && a->age<=signal_time(d)) {
        int u=x+a->face*24;
        for (int j=-14;j<=14;j++) {
            int yy=y-36+wave(j)/2;
            int xx=u+wave(j+16)*a->face/4;
            line(xx,yy,xx+2*a->face,yy+1,ICE);
        }
    }
    if (a->action==BURST && a->age>=6 && a->age<=16 && (!d->result || d->ending<12)) {
        for (int j=0;j<4;j++) {
            int rise=29+j*13;
            int drop=16+((time+j*13)%51);
            line(0,floor-rise,319,floor-drop,c);
            line(0,floor-rise+1,319,floor-drop+1,WHITE);
        }
    }
}

/* Angular sparks, a radial shock and two long shards emphasize a contact.
   Moving them by effect lifetime keeps every frame of slow motion repeatable. */
static void sparks(struct Duel *d, int origin, int floor) {
    if (!d->life) return;
    int x=d->ex+origin;
    int y=floor-d->ey;
    int age=20-d->life;
    int gold=d->effect==PARRY || d->effect==REFLECT || d->effect==CLASH;
    int c=gold ? GOLD : d->effect==BLOCK ? ICE : RED;
    int power=d->effect==BLOCK ? 10 : gold ? 35 : 25;
    if (age<6) {
        int r=gold ? 18 : 10;
        diamond(x,y,r-age,c);
        diamond(x,y,r-age-4,IVORY);
        line(x-r*3,y+9,x+r*3,y-9,WHITE);
        line(x-r/2,y-r*2,x+r/2,y+r*2,WHITE);
    }
    for (int j=0;j<power;j++) {
        int u=wave(j*23);
        int v=wave(j*23+16);
        int t=(j*19%8+3)*(age+2);
        int l=t+(d->life/2+2)*(1+j%4);
        line(x+u*t/150,y+v*t/150+age*age/16,
             x+u*l/150,y+v*l/150+age*age/16,j%3 ? c : IVORY);
    }
    if (gold) {
        for (int j=0;j<64;j++) {
            int r=14+age*3;
            spot(x+wave(j)*r/64,y+wave(j+16)*r/64,IVORY);
        }
    }
}

/* A handful of moving birds and weather streaks introduce parallax in front
   of the distant hills. An even source x keeps the row transfer word aligned. */
static void hills(struct Duel *d, int time, int origin) {
    int stage=d->stage;
    unsigned short *base=(unsigned short *)(atlas+HORIZONS);
    /* Distant scenery travels two pixels for every five on the bank.
       The camera can follow a fighter into a corner without exhausting the
       72 pixels of painted scenery at either end of the visible window. */
    int off=(LAND_W-WIDTH)/2+((WIDTH/2-origin)/5)*2;
    ink_rows(pixels,base+stage*LAND_W*LAND_H+off,LAND_H,(LAND_W-WIDTH)*2);
    for (int j=0;j<6;j++) {
        int x=360-(time/4+j*16)%420+origin/4-40;
        int y=65+wave(j*19+time/6)/6+j*3;
        int k=wave(time*2-j*9)/24;
        line(x-3,y+k,x,y,INDIGO);
        line(x,y,x+3,y+k,INDIGO);
    }
    weather(stage,time,origin,0);
}

/* Reflect the already composited fight into shallow water. A small even
   displacement stays inside the frame because all source rows have another
   scanline on each side. Bank reeds hide the wrapped edge samples. */
static void pool(int stage, int time, int floor) {
    static const int tint[STAGES]={RGB(0x312),RGB(0x113),RGB(0x311),RGB(0x123),RGB(0x212)};
    int shade=tint[stage];
    for (int y=floor; y<HEIGHT;y++) {
        int depth=y-floor;
        int source=floor-2-depth*3/2;
        int drift=wave(depth*7+time*2)+wave(depth*17-time);
        int shift=2*(drift*(depth+7)/1440);
        reflect_row(pixels+y*WIDTH,pixels+source*WIDTH+shift,shade*65537u);
    }
    for (int j=0;j<51;j++) {
        int x=(j*97+wave(j*3+time)/8+11)%WIDTH;
        int y=floor+(j*17)%48;
        int len=2+(j*19+time/5)%18;
        rect(x,y,len,1,j%5 ? shade : j%2 ? PALE : RGB(0x779));
    }
    for (int j=0;j<26;j++) {
        int sign=j%2 ? 1 : -1;
        int x=sign==1 ? (j*7%23) : 319-(j*7%23);
        int y=floor+j*2;
        line(x-4*sign,y,x+sign*(9+wave(j+time)/13),y-7-(j*13%18),BLACK);
    }
}

/* Place the spinning projectile on the same path used by the collision test. */
static void blade(struct Duel *d, int origin, int floor, int time) {
    if (!d->blade.live) return;
    int x=origin+d->blade.x;
    int y=floor-d->blade.y;
    int c=d->blade.owner ? GOLD : TEAL;
    if (x<0 || x>=WIDTH) {
        if (d->blade.owner && (d->blade.returning || (WIDTH/2-x)*d->blade.dx>0)) {
            int u=x<0 ? 7 : WIDTH-8;
            diamond(u,y,6,BLACK);
            diamond(u,y,4,GOLD);
            spot(u,y,WHITE);
        }
        return;
    }
    line(x,y,x-d->blade.dx*7,y,c);
    diamond(x,y,8,BLACK);
    diamond(x,y,6,c);
    for (int j=0;j<4;j++) {
        int a=time*4+j*16;
        line(x,y,x+wave(a)/5,y+wave(a+16)/5,IVORY);
    }
    diamond(x,y,2,WHITE);
}

/* A scarlet sun replaces the scenery for the short silk art cutaway.
   Paint the horizon in broad overlapping strokes, then scatter a spiral
   of gilt leaves across the dark sky. Positions use recorded action time. */
static void red_sun(int t, int x) {
    rect(0,0,WIDTH,LAND_H,RGB(0x102));
    int r=73+between(t,0,12);
    int edge=r;
    x=between(x,80,240);
    for (int y=0;y<=r;y++) {
        while (edge*edge+y*y>r*r) edge--;
        rect(x-edge,97-y,2*edge+1,1,y>48 ? FLAME : RGB(0xf32));
        rect(x-edge,97+y,2*edge+1,1,y>47 ? WINE : RED);
    }
    for (int j=0;j<35;j++) {
        int u=(j*93+t)*3;
        int y=72+(u%110);
        rect(x-142+(j*67%162),y,39+(j*49)%96,j%2+1,RGB(0x102));
    }
    for (int i=0;i<70;i++) {
        int a=i*23+t;
        int radius=61+(i*37%116);
        int u=x+wave(a)*radius/64;
        int v=99+wave(a+16)*radius/96;
        line(u,v,u+wave(a+16)/14,v-wave(a)/18,i%3 ? GOLD : IVORY);
    }
}

/* Blinking leaves an empty shell shedding petals. A ground strike sends
   sheets of water up across the full arena, consistent with its reach. */
static void mask_art(struct Duel *d, int origin, int floor) {
    if (d->blink) {
        int x=origin+d->departure;
        int age=19-d->blink;
        if (age<10) actor(cel(d->a[1].skin,0),x,floor,-d->a[1].face,WINE);
        for (int i=0;i<36;i++) {
            int u=x+wave(i*51)*age/13;
            int v=floor-((i*43)%74)-age*2;
            line(u,v,u+wave(i*11)/21,v-4,i%2 ? IVORY : RED);
        }
    }
    if (d->quake) {
        for (int j=0;j<77;j++) {
            int x=j*5-20;
            int h=((j*11)%23+7)*d->quake/17;
            line(x,floor,x-7,floor-h,j%2 ? RED : PALE);
            line(x+2,floor,x-5,floor-h/2,IVORY);
            spot(x-9,floor-h-4,IVORY);
        }
    }
}

/* Ripples form under each fighter's stance even during a quiet exchange.
   A running foot or dash throws a short fan of droplets behind it. */
static void wakes(struct Duel *d, int origin, int floor, int time) {
    for (int i=0;i<2;i++) {
        struct Actor *a=&d->a[i];
        int x=origin+a->x;
        if (a->y) continue;
        for (int j=0;j<3;j++) {
            int r=(time/2+j*12+i*7)%36;
            int y=floor+1+r/6;
            int c=r<12 ? PALE : r<24 ? RGB(0x978) : DUSK;
            rect(x-r-13,y,8+r/5,1,c);
            rect(x+r+5,y,9-r/5,1,c);
        }
        int dir=a->action==DASH ? (a->dx<0 ? -1 : 1) : a->walk;
        if (dir && a->action!=FALL) {
            for (int j=0;j<10;j++) {
                int t=(time+j*7)%15;
                int u=x-dir*(10+t*(j%3+1));
                int v=floor-t*(15-t)*(1+j%4)/13;
                spot(u,v,IVORY);
                if (!(j%3)) spot(u+dir,v-1,ICE);
            }
        }
    }
}

/* Render the world before HUD or time controls. No reads from the device
   are necessary, even for reflections or the extended impact freeze. */
void landscape(struct Duel *d, int time) {
    int shake=d->stop ? wave(d->stop*19)/20 : 0;
    int origin=WIDTH/2-d->camera+shake;
    int floor=WATER+shake/2;
    struct Actor *art=d->a[0].action==BURST ? &d->a[0] : &d->a[1];
    int cutaway=art->action==BURST && art->age>=4 && art->age<=16 &&
                (!d->result || d->ending<12);
    if (cutaway) {
        /* Within the cutaway the backdrop has no scrolling seam. Center
           the pair symmetrically even at a hard stop on the riverbank. */
        origin=WIDTH/2-(d->a[0].x+d->a[1].x)/2+shake;
        red_sun(art->age,WIDTH/2);
    }
    else hills(d,time,origin);
    mask_art(d,origin,floor);
    for (int i=0;i<2;i++) {
        int x=origin+d->a[i].x;
        rect(x-25,floor-2,51,2,BLACK);
        rect(x-35,floor-1,70,1,INDIGO);
    }
    int first=d->a[1].action==SWING && d->a[1].age>=-2 ? 0 : 1;
    fighter(d,first,origin,floor,time);
    fighter(d,1-first,origin,floor,time);
    blade(d,origin,floor,time);
    sparks(d,origin,floor);
    pool(d->stage,time,floor);
    if (!cutaway) wakes(d,origin,floor,time);
    if (!cutaway) weather(d->stage,time,origin,1);
}
