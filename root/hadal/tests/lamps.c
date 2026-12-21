/*
 * Read the guest compositor's RAM frame after consecutive draws. A correct
 * counter alone cannot tell a player which hatch dog to shoot or which garden
 * root is spent. Compare the marks at real switches with their cabinet legend,
 * including the old position of a moving or retired shot.
 */
#include "../cabinet.h"

/* Horizontal centers of the three samples on the printed instrument strip. */
enum LegendLamp { AIM=214, HIT=247, BONUS=278 };

/* Match the lit strokes, allowing the different playfield prints to show through around them. */
static int has_lamp(const unsigned short *glass, int x, int y, enum LegendLamp sample){
    int ink=sample==AIM ? 0x5bf : sample==HIT ? 0xbf7 : 0xfd9;
    int dots=0;
    for (int row=-4; row<=4; ++row){
        for (int col=-6; col<=6; ++col){
            if (glass[(211+row)*GLASS_W+sample+col]!=ink) continue;
            if (glass[(y+row)*GLASS_W+x+col]!=ink) return 0;
            ++dots;
        }
    }
    return dots>0;
}

/* Switch banks, timed roots and the moving vault all use the ordinary table repaint path. */
char *prove_target_lamps(const unsigned short *glass){
    struct Game g;
    new_dive(&g,0);
    draw_table(&g);
    if (!has_lamp(glass,49,57,AIM) || !has_lamp(glass,89,86,AIM) || !has_lamp(glass,90,26,BONUS))
        return "fresh shelf failed to mark the survey bells and selected bonus lane";
    g.bells=1;
    g.clock=12;
    draw_table(&g);
    if (!has_lamp(glass,49,57,HIT) || !has_lamp(glass,130,57,AIM))
        return "crediting the port bell lost the distinction between surveyed and available bells";
    g.stage=VENTS;
    g.bells=3;
    g.vents=1;
    g.ball[0].skill=0;
    g.skill_hits=2;
    draw_table(&g);
    if (has_lamp(glass,89,86,AIM) || !has_lamp(glass,90,26,HIT) ||
        !has_lamp(glass,15,125,HIT) || !has_lamp(glass,169,125,AIM))
        return "the vent order retained a retired bell arrow or marked the wrong bank or bonus lane";
    g.stage=MOON_POOL;
    g.vents=3;
    draw_table(&g);
    if (!has_lamp(glass,169,125,HIT) || !has_lamp(glass,90,57,AIM))
        return "closing the banks failed to light the moon pool";

    practice_deck(&g,WRECK);
    draw_table(&g);
    hatch_hit(&g,2);
    draw_table(&g);
    if (!has_lamp(glass,117,89,HIT) || !has_lamp(glass,91,86,AIM))
        return "dropping the starboard dog failed to mark its empty slot beside the standing dog";
    hatch_hit(&g,1);
    hatch_hit(&g,0);
    draw_table(&g);
    if (!has_lamp(glass,117,89,HIT) || !has_lamp(glass,92,68,AIM))
        return "opening the wreck hold lost the dog check or omitted the bell shot";

    practice_deck(&g,GARDEN);
    draw_table(&g);
    g.flowers=2;
    g.flow_time=60;
    draw_table(&g);
    if (!has_lamp(glass,129,124,HIT) || !has_lamp(glass,33,65,AIM) || has_lamp(glass,55,124,AIM))
        return "priming the left root failed to move its arrow to the flower beside the completed right path";
    g.flow_time=0;
    draw_table(&g);
    if (!has_lamp(glass,55,124,AIM) || has_lamp(glass,33,65,AIM))
        return "an expired garden current left the crown marked instead of reopening its root";

    practice_deck(&g,VAULT);
    draw_table(&g);
    if (!has_lamp(glass,117,72,AIM)) return "first vault frame failed to place a live key on its orbit";
    g.open_seals=1;
    g.clock=48;
    turn_vault_wheel(&g);
    draw_table(&g);
    if (!has_lamp(glass,92,97,HIT) || has_lamp(glass,117,72,AIM))
        return "a broken key failed to carry its check along the orbit or left an arrow behind";
    g.open_seals=OPEN_SEALS;
    g.ball[1].state=EMPTY;
    relief_bank(&g,1);
    draw_table(&g);
    if (!has_lamp(glass,92,85,AIM) || !has_lamp(glass,15,125,BONUS) || !has_lamp(glass,169,125,HIT))
        return "open vault failed to distinguish the pearl shot, relief bank and credited bank";
    return 0;
}
