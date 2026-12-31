# User-mode GEODE 2 renderer. Instructions and flags follow docs/ISA.md.
# Arguments in r1-r8, results in r1, r1-r19 caller-saved. Preserve r20-r27
# on the aligned word stack or in unused caller registers. No TLS, traps or
# privileged state. One process owns Hot, each job owns disjoint fan columns
# within its rows. crew.c publishes the completed fan before any row is read.
#
# Byte offsets from Hot (Col starts at zero), checked at startup.
  .define CAM_X 0
  .define CAM_Y 4
  .define CAM_Z 8
  .define SPLIT 12
  .define ROW_LO 16
  .define ROW_HI 20
  .define COS_PITCH 24
  .define SIN_PITCH 28
  .define DEPTH_SCALE 32
  .define COL 36
  .define RX 40
  .define RZ 44
  .define LENGTH 48
  .define REACH 52
  .define MAX_D 56
  .define TEX_D 60
  .define MIP_D 64
  .define SIDE_X 68
  .define SIDE_Z 72
  .define DELTA_X 76
  .define DELTA_Z 80
  .define STEP_X 84
  .define STEP_Z 88
  .define JUMP_X 92
  .define JUMP_Z 96
  .define RX8 100
  .define RZ8 104
  .define SCALE 108
  .define CELL 112
  .define ENTRY 116
  .define EXIT 120
  .define AXIS 124
  .define LOWEST 128
  .define HIGHEST 132
  .define TOP 136
  .define BOT 192
  .define OUT 248
  .define DEEP 252
  .define WET 256
  .define WET_COUNT 268
  .define WET_CELLS 5
  .define SUN_HUE 272
  .define LAMP_SCALE 276
  .define FOG_START 536
  .define FOG_SHIFT 540
  .define SUN 548
  .define GLOW 564
  .define OPEN 628
  .define LAMP 644
  .define DITHER 900
  .define LEFT 916
  .define SEA_CUT 980
  .define SEA_LEVEL 48        # TERRA_SEA
  .define RAY_BASE 992
  .define P_MARCH 996
  .define P_SHADE 1000
  .define P_FOG 1004
  .define P_VIEW 1008
  .define P_VERT 1012
  .define P_DAY 1016
  .define P_VOX 1020
  .define P_TEXTURES 1024
  .define P_MIPS 1028
  .define P_FACE 1032
  .define P_SIDES 1036
  .define P_SAT_U 1548
  .define P_SAT_V 2188
  .define P_PLANES 4052
  .define P_BLOCKS 4056
  .define RANGE_LIMIT 4064
  .define P_FAR 4068
  .define P_LITE 4072
  .define P_PAIRS 4076
  .define P_MEANS 984
  .define P_SHINE 988
  .define SAT_V_BASE 1932     # P_SAT_V - 256, within the signed add immediate
  .define SIDE_TILE 1023     # low ten bits in Hot.sides
  .define SIDE_PAIR 1024
  .define SOLID 2048

  .rodata
  .align 4
  .global gfx_layout
gfx_layout:
  .fill CAM_X
  .fill CAM_Y
  .fill CAM_Z
  .fill SPLIT
  .fill ROW_LO
  .fill ROW_HI
  .fill COS_PITCH
  .fill SIN_PITCH
  .fill DEPTH_SCALE
  .fill COL
  .fill RX
  .fill RZ
  .fill LENGTH
  .fill REACH
  .fill MAX_D
  .fill TEX_D
  .fill MIP_D
  .fill SIDE_X
  .fill SIDE_Z
  .fill DELTA_X
  .fill DELTA_Z
  .fill STEP_X
  .fill STEP_Z
  .fill JUMP_X
  .fill JUMP_Z
  .fill RX8
  .fill RZ8
  .fill SCALE
  .fill CELL
  .fill ENTRY
  .fill EXIT
  .fill AXIS
  .fill LOWEST
  .fill HIGHEST
  .fill TOP
  .fill BOT
  .fill OUT
  .fill DEEP
  .fill WET
  .fill WET_COUNT
  .fill WET_CELLS
  .fill SUN_HUE
  .fill LAMP_SCALE
  .fill FOG_START
  .fill FOG_SHIFT
  .fill SUN
  .fill GLOW
  .fill OPEN
  .fill LAMP
  .fill DITHER
  .fill LEFT
  .fill SEA_CUT
  .fill SEA_LEVEL
  .fill RAY_BASE
  .fill P_MARCH
  .fill P_SHADE
  .fill P_FOG
  .fill P_VIEW
  .fill P_VERT
  .fill P_DAY
  .fill P_VOX
  .fill P_TEXTURES
  .fill P_MIPS
  .fill P_FACE
  .fill P_SIDES
  .fill P_SAT_U
  .fill P_SAT_V
  .fill P_MEANS
  .fill P_SHINE
  .fill P_FAR
  .fill RANGE_LIMIT
  .fill P_LITE
  .fill P_PAIRS
  .fill P_PLANES
  .fill P_BLOCKS
  .fill 64                     # cache entries
  .fill 16                     # sizeof(struct Block)
  .fill 6                      # Block.many
  .fill 944                    # View.warp_step relative to warp_start
  .fill 512                    # bytes per fan column

  .text
# At zero pitch each output row samples fan columns 0..319 in order.
# r1 dst at row start, r2 fan at first row, r3 sky quartet, r4 row count.
# No result. Changes r1-r15. Keep 32 columns (four fan pages) resident
# while advancing down the rows and resolve sky in screen coordinates.
  .global gfx_level
gfx_level:
  add  r5, r0, 10
  movi r6, 16384
gfx_level.strip:
  mov  r7, r1
  mov  r8, r2
  mov  r9, r3
  mov  r10, r4
gfx_level.row:
  lda  r11, [r9]
  lda  r12, [r9, 2]
  lda  r13, [r9, 4]
  lda  r14, [r9, 6]
  add  r3, r0, 8
gfx_level.four:
  lda  r15, [r8], 512
  and  r0, r15, 0x8000
  cmovnz r15, r11
  sda  r15, [r7], 2
  lda  r15, [r8], 512
  and  r0, r15, 0x8000
  cmovnz r15, r12
  sda  r15, [r7], 2
  lda  r15, [r8], 512
  and  r0, r15, 0x8000
  cmovnz r15, r13
  sda  r15, [r7], 2
  lda  r15, [r8], 512
  and  r0, r15, 0x8000
  cmovnz r15, r14
  sda  r15, [r7], 2
  add  r3, r3, -1
  bnz  gfx_level.four
  add  r7, r7, 576
  sub  r8, r8, r6
  add  r8, r8, 2
  add  r9, r9, 8
  add  r10, r10, -1
  bnz  gfx_level.row
  lsl  r3, r4, 3
  sub  r3, r9, r3
  add  r1, r1, 64
  add  r2, r2, r6
  add  r5, r5, -1
  bnz  gfx_level.strip
  ret

# Write a group of rows in strips of 32 so their fan pages stay in the TLB
# across rows. r1 output at row start, r2 fan at that row in column zero,
# r3 warp_start, r4 sky quartet, r5 row count > 0. No result, changes r1-r19.
# Shifting the fixed point cursor by seven leaves a byte offset in bits 9 up.
  .global gfx_present
gfx_present:
  movi r6, 0x3fe00
  mov  r7, r0
gfx_present.strip:
  mov  r8, r0
gfx_present.row:
  lsl  r9, r8, 2
  add  r9, r9, r3
  lwa  r10, [r9]
  lwa  r11, [r9, 944]
  mul  r12, r7, r11
  add  r10, r10, r12
  lsl  r12, r8, 1
  add  r13, r2, r12
  mul  r12, r12, 320
  add  r12, r1, r12
  lsl  r14, r8, 3
  add  r14, r14, r4
  lda  r15, [r14]
  lda  r16, [r14, 2]
  lda  r17, [r14, 4]
  lda  r18, [r14, 6]
  add  r19, r0, 8
gfx_present.four:
  lsr  r14, r10, 7
  and  r14, r14, r6
  add  r14, r13, r14
  lda  r14, [r14]
  and  r0, r14, 0x8000
  cmovnz r14, r15
  sda  r14, [r12], 2
  add  r10, r10, r11
  lsr  r14, r10, 7
  and  r14, r14, r6
  add  r14, r13, r14
  lda  r14, [r14]
  and  r0, r14, 0x8000
  cmovnz r14, r16
  sda  r14, [r12], 2
  add  r10, r10, r11
  lsr  r14, r10, 7
  and  r14, r14, r6
  add  r14, r13, r14
  lda  r14, [r14]
  and  r0, r14, 0x8000
  cmovnz r14, r17
  sda  r14, [r12], 2
  add  r10, r10, r11
  lsr  r14, r10, 7
  and  r14, r14, r6
  add  r14, r13, r14
  lda  r14, [r14]
  and  r0, r14, 0x8000
  cmovnz r14, r18
  sda  r14, [r12], 2
  add  r10, r10, r11
  add  r19, r19, -1
  bnz  gfx_present.four
  add  r8, r8, 1
  cmp  r8, r5
  bl   gfx_present.row
  add  r1, r1, 64
  add  r7, r7, 32
  cmp  r7, 320
  bnz  gfx_present.strip
  ret

  # Keep the march, run projection and clipping together on a 4 KiB page.
  .align 4096
# March one column from its initial free interval. r1 Col (also Hot),
# r2 View.ray. No result. Changes r1-r19, saves ra and r20-r27 on the
# word stack across strip calls. Neither bp nor the TLS register is used.
# r20 Hot, r21 march word, r22 bottom (exclusive), r23 top (inclusive),
# r24 horizon, r25 entry distance, r26 exit, r27 ray table. The three row
# cursors are pointers within height zero. Adding height << 10 selects a
# plane. Thus even a missed floor or ceiling takes just one table load.
  # After tile guards have been resolved, bit zero is free in the
  # register copy. It marks an interior ceiling, with its wall limit
  # in bits 3..9. No stored march word is changed.
  .define ROOM_ROOF 1
  .global gfx_march
gfx_march:
  push ra
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  mov  r20, r1
  mov  r27, r2
  lwa  r24, [r20, SPLIT]
  lsl  r24, r24, 2
  add  r24, r24, r27
  lwa  r25, [r20, ENTRY]
gfx_march.reload:
  lwa  r22, [r20, BOT]
  lwa  r23, [r20, TOP]
  lsl  r22, r22, 2
  lsl  r23, r23, 2
  add  r22, r22, r27
  add  r23, r23, r27
gfx_march.cell:
  lwa  r6, [r20, CELL]
  lsl  r7, r6, 2
  lwa  r8, [r20, P_MARCH]
  add  r7, r7, r8
  lwa  r21, [r7]
  lwa  r26, [r20, SIDE_X]
  lwa  r9, [r20, SIDE_Z]
  cmp  r26, r9
  cmovg r26, r9
  and  r0, r21, 0x80000000
  bnz  gfx_march.special
gfx_march.check:
  # A repeated water level is one surface. Leave both of its ends to
  # meet_water; the interior needs only to count cells up to WET_CELLS.
  lwa  r7, [r20, WET]
  and  r8, r21, 4
  or   r0, r7, r8
  bz   gfx_march.dry
  cmp  r8, r0
  bz   gfx_march.complex
  lsr  r8, r21, 17
  and  r8, r8, 127
  cmp  r7, r0
  bz   gfx_march.new_water
  cmp  r8, r7
  bnz  gfx_march.complex
  lwa  r9, [r20, SEA_CUT]
  cmp  r25, r9
  bge  gfx_march.complex
  lwa  r8, [r20, WET_COUNT]
  cmp  r8, WET_CELLS
  ble  gfx_march.complex
  # Split intervals may still need the C path. Avoid counting twice.
  lwa  r7, [r20, HIGHEST]
  cmp  r7, r0
  bnz  gfx_march.complex
  add  r8, r8, 1
  swa  r8, [r20, WET_COUNT]
  jmp  gfx_march.floor
gfx_march.new_water:
  # Once the distant surface hides the bed, a ray that is still
  # wholly above the water has no near strip to begin. The normal
  # ceiling remains visible. The eye must be above sea level here.
  lwa  r9, [r20, SEA_CUT]
  cmp  r25, r9
  bl   gfx_march.complex
  cmp  r8, SEA_LEVEL
  bnz  gfx_march.complex
  lsr  r9, r21, 24
  cmp  r9, 127
  bnz  gfx_march.complex
  lwa  r9, [r20, HIGHEST]
  cmp  r9, r0
  bnz  gfx_march.complex
  cmp  r22, r24
  ble  gfx_march.ceiling
  lsl  r8, r8, 10
  add  r8, r22, r8
  lwa  r8, [r8, -4]
  cmp  r8, r26
  bb   gfx_march.complex
  jmp  gfx_march.ceiling
gfx_march.dry:
  lwa  r7, [r20, HIGHEST]
  cmp  r7, r0
  bnz  gfx_march.split
gfx_march.floor:
  movi r8, 0x1fc00
  and  r8, r8, r21
  add  r9, r22, r8
  lwa  r10, [r9, -4]
  cmp  r22, r24
  ble  gfx_march.floor_up
  cmp  r10, r26
  bae  gfx_march.ceiling
  cmp  r10, r25
  bae  gfx_march.ground
  # Descending rays first meet the front wall if already below at entry.
  mov  r2, r22
  mov  r7, r23
  cmp  r7, r24
  cmovl r7, r24
gfx_march.down_wall:
  add  r22, r22, -4
  cmp  r22, r7
  ble  gfx_march.cross_up
  lwa  r10, [r9, -8]
  add  r9, r9, -4
  cmp  r10, r25
  bb   gfx_march.down_wall
  jmp  gfx_march.floor_wall
gfx_march.cross_up:
  cmp  r22, r23
  ble  gfx_march.floor_wall
  add  r9, r22, r8
  lwa  r10, [r9, -4]
  cmp  r10, r25
  bbe  gfx_march.floor_wall
  jmp  gfx_march.up_wall
gfx_march.floor_up:
  cmp  r10, r25
  bbe  gfx_march.ceiling
  mov  r2, r22
  # Above the horizon the distance test reverses.
gfx_march.up_wall:
  add  r22, r22, -4
  cmp  r22, r23
  ble  gfx_march.floor_wall
  lwa  r10, [r9, -8]
  add  r9, r9, -4
  cmp  r10, r25
  ba   gfx_march.up_wall
gfx_march.floor_wall:
  sub  r3, r2, r22
  lsr  r3, r3, 2
  sub  r2, r2, r27
  lsr  r2, r2, 2
  add  r2, r2, -1
  mov  r4, r0
  and  r0, r21, 0x80000000
  bz   gfx_march.wall_base
  lsr  r4, r21, 17
  and  r4, r4, 127
gfx_march.wall_base:
  lsr  r5, r8, 10
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_wall
  cmp  r22, r23
  ble  gfx_march.done
  cmp  r22, r24
  ble  gfx_march.ceiling
  movi r8, 0x1fc00
  and  r8, r8, r21
  add  r9, r22, r8
  lwa  r10, [r9, -4]
  cmp  r10, r26
  bae  gfx_march.ceiling
  # The remaining descending rays below the plane by exit hit its top.
gfx_march.ground:
  mov  r2, r22
  mov  r7, r23
  cmp  r7, r24
  cmovl r7, r24
gfx_march.ground_loop:
  add  r22, r22, -4
  cmp  r22, r7
  ble  gfx_march.draw_ground
  lwa  r10, [r9, -8]
  add  r9, r9, -4
  cmp  r10, r26
  bb   gfx_march.ground_loop
gfx_march.draw_ground:
  sub  r3, r2, r22
  lsr  r3, r3, 2
  sub  r2, r2, r27
  lsr  r2, r2, 2
  add  r2, r2, -1
  lsr  r4, r8, 10
  add  r5, r0, 1
  mov  r1, r20
  and  r0, r21, 0x80000000
  bnz  gfx_march.interior
  adpc ra, 4
  jmp  gfx_own
  jmp  gfx_march.after_ground
gfx_march.interior:
  adpc ra, 4
  jmp  gfx_other
gfx_march.after_ground:
  cmp  r22, r23
  ble  gfx_march.done

  # Same scan from above. A tie belongs to the ceiling, so its entry and
  # exit comparisons are inclusive. Never project the open sky as a wall.
gfx_march.ceiling:
  lsr  r4, r21, 24
  and  r4, r4, 127
  lsl  r8, r4, 10
  add  r9, r23, r8
  lwa  r10, [r9]
  cmp  r23, r24
  bge  gfx_march.ceiling_down
  cmp  r10, r26
  ba   gfx_march.step
  cmp  r10, r25
  ba   gfx_march.roof
  mov  r3, r23
  mov  r7, r22
  cmp  r7, r24
  cmovg r7, r24
gfx_march.roof_up:
  add  r23, r23, 4
  cmp  r23, r7
  bge  gfx_march.cross_down
  lwa  r10, [r9, 4]!
  cmp  r10, r25
  bbe  gfx_march.roof_up
  jmp  gfx_march.roof_wall
gfx_march.cross_down:
  cmp  r23, r22
  bge  gfx_march.roof_wall
  lwa  r10, [r9, 4]!
  cmp  r10, r25
  bb   gfx_march.roof_wall
  jmp  gfx_march.roof_down
gfx_march.ceiling_down:
  cmp  r10, r25
  bb   gfx_march.step
  mov  r3, r23
gfx_march.roof_down:
  add  r23, r23, 4
  cmp  r23, r22
  bge  gfx_march.roof_wall
  lwa  r10, [r9, 4]!
  cmp  r10, r25
  bae  gfx_march.roof_down
gfx_march.roof_wall:
  cmp  r4, 127
  bz   gfx_march.after_wall
  sub  r3, r23, r3
  lsr  r3, r3, 2
  sub  r2, r23, r27
  lsr  r2, r2, 2
  add  r2, r2, -1
  add  r5, r0, 128
  and  r0, r21, ROOM_ROOF
  bz   gfx_march.roof_limit
  lsr  r5, r21, 3
  and  r5, r5, 127
gfx_march.roof_limit:
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_wall
gfx_march.after_wall:
  cmp  r23, r22
  bge  gfx_march.done
  cmp  r23, r24
  bge  gfx_march.step
  lsr  r4, r21, 24
  and  r4, r4, 127
  lsl  r8, r4, 10
  add  r9, r23, r8
  lwa  r10, [r9]
  cmp  r10, r26
  ba   gfx_march.step
gfx_march.roof:
  mov  r3, r23
  mov  r7, r22
  cmp  r7, r24
  cmovg r7, r24
gfx_march.roof_loop:
  add  r23, r23, 4
  cmp  r23, r7
  bge  gfx_march.draw_roof
  lwa  r10, [r9, 4]!
  cmp  r10, r26
  bbe  gfx_march.roof_loop
gfx_march.draw_roof:
  sub  r3, r23, r3
  lsr  r3, r3, 2
  sub  r2, r23, r27
  lsr  r2, r2, 2
  add  r2, r2, -1
  mov  r5, r0
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_march.roof_plane
  cmp  r23, r22
  bge  gfx_march.done

  # Step to the nearer grid line. The z boundary wins an exact tie.
gfx_march.step:
  lwa  r1, [r20, MAX_D]
  cmp  r26, r1
  bge  gfx_march.limit
  mov  r25, r26
  swa  r25, [r20, ENTRY]
  lwa  r6, [r20, CELL]
  lwa  r7, [r20, SIDE_Z]
  cmp  r7, r26
  bz   gfx_march.z
  lwa  r1, [r20, STEP_X]
  lwa  r2, [r20, DELTA_X]
  add  r6, r6, r1
  add  r2, r2, r26
  swa  r6, [r20, CELL]
  swa  r2, [r20, SIDE_X]
  swa  r0, [r20, AXIS]
  jmp  gfx_march.cell
gfx_march.z:
  lwa  r1, [r20, STEP_Z]
  lwa  r2, [r20, DELTA_Z]
  add  r6, r6, r1
  add  r2, r2, r26
  add  r3, r0, 1
  swa  r6, [r20, CELL]
  swa  r2, [r20, SIDE_Z]
  swa  r3, [r20, AXIS]
  jmp  gfx_march.cell

  # A tile guard consumes no distance. Real special columns can still
  # miss the entire free interval, above its top or below its bottom.
gfx_march.special:
  and  r0, r21, 2
  bnz  gfx_march.done
  and  r0, r21, 1
  bz   gfx_march.bounds
  # The tiles lie in a ring: x goes round within the low 13 bits of a
  # cell's number, z within 16 (JUMP_X and JUMP_Z of geo.h).
  lwa  r9, [r20, AXIS]
  cmp  r9, r0
  bnz  gfx_march.guard_z
  lwa  r7, [r20, JUMP_X]
  movi r8, 8191
  add  r7, r6, r7
  xor  r7, r7, r6
  and  r7, r7, r8
  xor  r6, r6, r7
  swa  r6, [r20, CELL]
  jmp  gfx_march.cell
gfx_march.guard_z:
  lwa  r7, [r20, JUMP_Z]
  movi r8, 65535
  add  r6, r6, r7
  and  r6, r6, r8
  swa  r6, [r20, CELL]
  jmp  gfx_march.cell
gfx_march.bounds:
  lsr  r7, r21, 3
  and  r7, r7, 127
  mov  r9, r7
  lsl  r7, r7, 10
  add  r7, r22, r7
  lwa  r7, [r7, -4]
  cmp  r22, r24
  ble  gfx_march.high_up
  cmp  r7, r26
  bae  gfx_march.passed
  jmp  gfx_march.low
gfx_march.high_up:
  cmp  r7, r25
  bbe  gfx_march.passed
gfx_march.low:
  # A distant ray that never reaches sea level takes the ordinary
  # miss above. Only offer the sea shortcut where a row reaches it.
  cmp  r9, SEA_LEVEL
  bnz  gfx_march.low_test
  lwa  r8, [r20, SEA_CUT]
  cmp  r25, r8
  bge  gfx_march.complex
gfx_march.low_test:
  lsr  r7, r21, 17
  and  r7, r7, 127
  lsl  r7, r7, 10
  add  r7, r23, r7
  lwa  r7, [r7]
  cmp  r23, r24
  bl   gfx_march.low_up
  cmp  r7, r25
  bb   gfx_march.passed
  jmp  gfx_march.solid
gfx_march.low_up:
  cmp  r7, r26
  ba   gfx_march.passed
  jmp  gfx_march.solid
# Positive-distance opaque columns can stay in the marcher. The C path still
# closes any water sheet and records glass before projecting solid runs.
# r20-r27 retain the march state up to the call. Here the link has already
# been saved by gfx_march. The original intervals are in Col if split.
gfx_march.solid:
  lwa  r3, [r20, P_PAIRS]
  lsl  r4, r6, 5
  add  r3, r3, r4
  lwa  r5, [r20, WET]
  cmp  r5, r0
  bnz  gfx_march.complex
  cmp  r25, r0
  ble  gfx_march.complex
  lba  r4, [r3]
  cmp  r4, 255
  bz   gfx_march.complex
  lwa  r4, [r20, HIGHEST]
  cmp  r4, r0
  bnz  gfx_march.divided
  lba  r4, [r3, 17]
  cmp  r4, r0
  bz   gfx_march.opaque
  # One free interval and no pending water. Publish the bounds for
  # the late layers, which cannot consume any rows. Only r20-r27
  # survive the C call. It returns the original pair pointer in r1.
  sub  r1, r22, r27
  sub  r2, r23, r27
  lsr  r1, r1, 2
  lsr  r2, r2, 2
  swa  r1, [r20, BOT]
  swa  r2, [r20, TOP]
  swa  r26, [r20, EXIT]
  mov  r1, r20
  mov  r2, r3
  adpc ra, 4
  jmp  render_layers
  mov  r3, r1
  # Where nothing stands above the ground, clearing SPECIAL in
  # the register copy restores an ordinary floor and sky. Otherwise
  # only try an enclosing pair. MARCH_HIGH may describe a liquid.
  lda  r4, [r3, 2]
  lba  r5, [r3]
  or   r0, r4, r5
  bnz  gfx_march.wet_gap
  xor  r21, r21, 0x80000000
  jmp  gfx_march.floor
gfx_march.wet_gap:
  lwa  r7, [r20, CAM_Y]
  asr  r7, r7, 16
  jmp  gfx_march.room
gfx_march.opaque:
  # A cave underfoot is invisible if even the lowest free ray enters
  # above the bottom of the last solid run. A descending ray then hits
  # its top first, an ascending ray can never pass under it. With open
  # sky and the eye below it, no higher run can hide that top on entry.
  # Find the pair ending at MARCH_HIGH. A dry special column has such
  # a pair, since the only omitted runs touch y=0 or the world's roof.
  lwa  r7, [r20, CAM_Y]
  asr  r7, r7, 16
  lsr  r8, r21, 3
  and  r8, r8, 127
  cmp  r7, r8
  bl   gfx_march.room
  lsr  r9, r21, 24
  cmp  r9, 255                # SPECIAL | (MARCH_SKY << 24)
  bnz  gfx_march.spill
  cmp  r7, 127
  ble  gfx_march.spill
  mov  r9, r3
gfx_march.find_top:
  lba  r10, [r9, 1]
  cmp  r10, r8
  bz   gfx_march.test_top
  add  r9, r9, 2
  sub  r10, r9, r3
  cmp  r10, 16
  bg   gfx_march.find_top
  jmp  gfx_march.spill
gfx_march.test_top:
  lba  r10, [r9]
  lsl  r11, r10, 10
  add  r11, r11, r22
  lwa  r11, [r11, -4]
  cmp  r22, r24
  ble  gfx_march.test_up
  cmp  r11, r25
  bb   gfx_march.spill
  jmp  gfx_march.promote
gfx_march.test_up:
  cmp  r11, r25
  ba   gfx_march.spill
gfx_march.promote:
  # Only the register copy changes. Keep SPECIAL to select interior
  # material and the true lower wall limit, even after a wall call.
  and  r21, r21, 0xff000000
  lsl  r10, r10, 17
  or   r21, r21, r10
  lsl  r8, r8, 10
  or   r21, r21, r8
  jmp  gfx_march.floor
# One gap at eye height often spans the whole view in a hall. Look
# at the first two gaps only. A deeper one still takes the full merge.
# r7 eye block, r9 lower pair, r8 floor height, r12 roof height.
gfx_march.room:
  mov  r9, r3
  lba  r8, [r9, 1]
  cmp  r8, r7
  bg   gfx_march.spill
  lba  r12, [r9, 2]
  cmp  r12, r7
  bg   gfx_march.enclosed
  add  r9, r9, 2
  lba  r8, [r9, 1]
  cmp  r8, r7
  bg   gfx_march.spill
  lba  r12, [r9, 2]
  cmp  r12, r7
  ble  gfx_march.spill
gfx_march.enclosed:
  # A rising ray must enter strictly below the roof's upper edge.
  # A falling one already starts below it. The opposite argument
  # at the floor includes equality. Since the eye lies in the gap,
  # no ray can cross both planes, even within a single cell.
  lba  r13, [r9, 3]
  cmp  r13, 128
  bz   gfx_march.spill
  cmp  r23, r24
  bge  gfx_march.room_floor
  lsl  r11, r13, 10
  add  r11, r11, r23
  lwa  r11, [r11]
  cmp  r11, r25
  bbe  gfx_march.spill
gfx_march.room_floor:
  lba  r10, [r9]
  cmp  r10, r0
  bz   gfx_march.room_pack
  cmp  r22, r24
  ble  gfx_march.room_pack
  lsl  r11, r10, 10
  add  r11, r11, r22
  lwa  r11, [r11, -4]
  cmp  r11, r25
  bb   gfx_march.spill
gfx_march.room_pack:
  # SPECIAL selects the interior floor only when it does not start
  # at zero. The ceiling always needs its own material and lighting.
  lsl  r21, r12, 24
  lsl  r11, r10, 17
  or   r21, r21, r11
  cmp  r10, r0
  bz   gfx_march.room_primary
  or   r21, r21, 0x80000000
gfx_march.room_primary:
  lsl  r8, r8, 10
  or   r21, r21, r8
  lsl  r13, r13, 3
  or   r21, r21, r13
  or   r21, r21, ROOM_ROOF
  jmp  gfx_march.floor

# Tail call with the same strip arguments and clobbers as gfx_own.
gfx_march.roof_plane:
  and  r0, r21, ROOM_ROOF
  bnz  gfx_other
  jmp  gfx_own

gfx_march.divided:
  lba  r4, [r3, 17]
  cmp  r4, r0
  bnz  gfx_march.complex
  jmp  gfx_march.project
gfx_march.spill:
  sub  r1, r22, r27
  sub  r2, r23, r27
  lsr  r1, r1, 2
  lsr  r2, r2, 2
  swa  r1, [r20, BOT]
  swa  r2, [r20, TOP]
gfx_march.project:
  swa  r26, [r20, EXIT]
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_solid
  jmp  gfx_march.refresh

gfx_march.passed:
  # The outer free rays missed the interior runs. Mark this register
  # copy ordinary so even a wet or split fallback need not test again.
  # SPECIAL and WATER are mutually exclusive in stored cells.
  xor  r21, r21, 0x80000000
  jmp  gfx_march.check
gfx_march.split:
  # When gaps divide the free rows, the two extreme rays still rule out
  # a whole cell. Only hits need to walk the intervals in memory.
  movi r8, 0x1fc00
  and  r8, r8, r21
  add  r9, r22, r8
  lwa  r10, [r9, -4]
  cmp  r22, r24
  ble  gfx_march.split_up
  cmp  r10, r26
  bb   gfx_march.complex
  jmp  gfx_march.split_roof
gfx_march.split_up:
  cmp  r10, r25
  ba   gfx_march.complex
gfx_march.split_roof:
  lsr  r8, r21, 24
  and  r8, r8, 127
  lsl  r8, r8, 10
  add  r9, r23, r8
  lwa  r10, [r9]
  cmp  r23, r24
  bge  gfx_march.split_down
  cmp  r10, r26
  ba   gfx_march.step
  jmp  gfx_march.complex
gfx_march.split_down:
  cmp  r10, r25
  bb   gfx_march.step
gfx_march.complex:
  lwa  r1, [r20, HIGHEST]
  cmp  r1, r0
  bnz  gfx_march.memory
  sub  r1, r22, r27
  sub  r2, r23, r27
  lsr  r1, r1, 2
  lsr  r2, r2, 2
  swa  r1, [r20, BOT]
  swa  r2, [r20, TOP]
gfx_march.memory:
  swa  r26, [r20, EXIT]
  mov  r1, r20
  mov  r2, r21
  adpc ra, 4
  jmp  render_complex
gfx_march.refresh:
  lwa  r1, [r20, LOWEST]
  lwa  r2, [r20, HIGHEST]
  cmp  r1, r2
  bg   gfx_march.done
  lsl  r1, r1, 2
  lsl  r2, r2, 2
  add  r1, r20, r1
  add  r2, r20, r2
  lwa  r22, [r1, BOT]
  lwa  r23, [r2, TOP]
  lsl  r22, r22, 2
  lsl  r23, r23, 2
  add  r22, r22, r27
  add  r23, r23, r27
  jmp  gfx_march.step
  # The first crossing stops short of the true view limit. Spill the
  # register interval for render_cross, which may remove or split it.
  # Reload as after a complex column, without revisiting this cell.
gfx_march.limit:
  lwa  r1, [r20, RANGE_LIMIT]
  cmp  r26, r1
  bge  gfx_march.done
  lwa  r1, [r20, HIGHEST]
  cmp  r1, r0
  bnz  gfx_march.share
  sub  r1, r22, r27
  sub  r2, r23, r27
  lsr  r1, r1, 2
  lsr  r2, r2, 2
  swa  r1, [r20, BOT]
  swa  r2, [r20, TOP]
gfx_march.share:
  # render_cross closes a pending water strip at this grid crossing.
  swa  r26, [r20, EXIT]
  mov  r1, r20
  adpc ra, 4
  jmp  render_cross
  jmp  gfx_march.refresh

gfx_march.done:
  # The caller needs the exit distance to close a pending water surface.
  swa  r26, [r20, EXIT]
  pop  r27
  pop  r26
  pop  r25
  pop  r24
  pop  r23
  pop  r22
  pop  r21
  pop  r20
  pop  ra
  ret

# Copy [r2, r3) from the previous column in this item to Hot r1.
# No result. Changes r1-r10, preserves the link and callee registers.
# Align the two streams together, then move two rows per word.
# Immediate cmp sets flags for 2 minus the row count.
  .global gfx_borrow
gfx_borrow:
  lwa  r4, [r1, OUT]
  lwa  r5, [r1, DEEP]
  lsl  r6, r2, 1
  add  r4, r4, r6
  add  r5, r5, r6
  sub  r3, r3, r2
  and  r0, r2, 1
  bnz  gfx_borrow.one
gfx_borrow.more:
  cmp  r3, 2
  bg   gfx_borrow.tail
gfx_borrow.two:
  lwa  r9, [r4, -512]
  lwa  r10, [r5, -512]
  swa  r9, [r4], 4
  swa  r10, [r5], 4
  add  r3, r3, -2
  cmp  r3, 2
  ble  gfx_borrow.two
gfx_borrow.tail:
  cmp  r3, r0
  bz   gfx_borrow.done
gfx_borrow.one:
  lda  r9, [r4, -512]
  lda  r10, [r5, -512]
  sda  r9, [r4], 2
  sda  r10, [r5], 2
  add  r3, r3, -1
  bnz  gfx_borrow.more
gfx_borrow.done:
  ret

# Private strip scratch, starting at Hot.scratch. These slots are dead on
# return. Neither drawing routine can recurse or call the other one.
  .define RIGHT 920
  .define VOX 924
  .define FACE_OPEN 928
  .define DAY 932
  .define IN_FACE 936
  .define PART 940
  .define TEX_U 944
  .define EDGE_WORD 948
  .define EDGE_LAMP 952
  .define EDGE_LIT 956
  .define EDGE_HUE 960
  .define THRESHOLD 964
  .define OUT_LAMP 968
  .define FRONT_CELL 972

# Project the solid runs in one cell. Inputs r1 Hot, r2 destination Run[],
# r3 stored run pairs (no overflow marker), r4 exclusive end of those pairs.
# Returns count in r1. Changes r1-r19, saves the link on the word stack.
# For positive distances every projection is monotone within this band.
# Clip to the outermost free rows before projecting. The merge clips
# again for each free interval. Zero distances stay on the C path.
  .global gfx_runs
gfx_runs:
  push ra
  mov  r19, r1
  lwa  r5, [r1, HIGHEST]
  lsl  r5, r5, 2
  add  r5, r5, r1
  lwa  r12, [r5, TOP]
  lwa  r5, [r1, LOWEST]
  lsl  r5, r5, 2
  add  r5, r5, r1
  lwa  r13, [r5, BOT]
  lwa  r14, [r1, SPLIT]
  lwa  r15, [r1, CAM_Y]
  asr  r15, r15, 16
  lwa  r16, [r1, RAY_BASE]
  lwa  r17, [r1, ENTRY]
  lwa  r18, [r1, EXIT]
  mov  r1, r0
  # Expand only runs between the outer free rays. An omitted lower
  # run has over >= bot. An omitted upper one has under <= top, hence
  # also a_in <= top, so it cannot move the preceding run's top edge.
  # r9 and r10 address those two rays at height zero. The extreme
  # heights are at opposite ends of the cell for the two half bands.
  lsl  r9, r13, 2
  add  r9, r9, r16
  lsl  r10, r12, 2
  add  r10, r10, r16
  lba  r5, [r3]
  lba  r6, [r3, 1]
  cmp  r6, r0
  bz   gfx_runs.deep
  cmp  r5, r0
  bz   gfx_runs.low
gfx_runs.deep:
  # No ground in the list. Test an implicit [0,0) before the first pair.
  mov  r5, r0
  mov  r6, r0
gfx_runs.low:
  cmp  r6, 128
  bz   gfx_runs.high
  lsl  r7, r6, 10
  add  r7, r7, r9
  lwa  r7, [r7, -4]
  cmp  r13, r14
  ble  gfx_runs.low_up
  cmp  r7, r18
  bae  gfx_runs.next
  jmp  gfx_runs.high
gfx_runs.low_up:
  cmp  r7, r17
  bbe  gfx_runs.next
gfx_runs.high:
  cmp  r5, r0
  bz   gfx_runs.copy
  lsl  r7, r5, 10
  add  r7, r7, r10
  lwa  r7, [r7]
  cmp  r12, r14
  bl   gfx_runs.high_up
  cmp  r7, r17
  bb   gfx_runs.project
  jmp  gfx_runs.copy
gfx_runs.high_up:
  cmp  r7, r18
  ba   gfx_runs.project
gfx_runs.copy:
  swa  r5, [r2]
  swa  r6, [r2, 4]
  add  r2, r2, 24
  add  r1, r1, 1
  cmp  r6, 128
  bz   gfx_runs.project
gfx_runs.next:
  cmp  r6, r0
  bz   gfx_runs.read
  add  r3, r3, 2
  cmp  r3, r4
  bae  gfx_runs.sky
gfx_runs.read:
  lba  r5, [r3]
  lba  r6, [r3, 1]
  cmp  r6, r0
  bnz  gfx_runs.low
gfx_runs.sky:
  add  r5, r0, 127
  add  r6, r0, 128
  jmp  gfx_runs.high
gfx_runs.project:
  cmp  r1, r0
  bz   gfx_runs.done
  mov  r3, r1
  mov  r5, r12
  # From the ceiling down, r5 retains the next run's bottom on entry.
  # A descending ray already inside that run cannot meet this one's top.
gfx_runs.loop:
  add  r2, r2, -24
  lwa  r6, [r2, 4]
  mov  r7, r17
  adpc ra, 4
  jmp  gfx_bound
  swa  r8, [r2, 20]
  cmp  r6, r15
  bg   gfx_runs.over
  mov  r7, r18
  adpc ra, 4
  jmp  gfx_bound
  cmp  r8, r5
  cmovl r8, r5
gfx_runs.over:
  swa  r8, [r2, 12]
  lwa  r6, [r2]
  mov  r8, r13
  cmp  r6, r0
  bz   gfx_runs.bottom
  mov  r7, r17
  adpc ra, 4
  jmp  gfx_bound
gfx_runs.bottom:
  mov  r5, r8
  swa  r8, [r2, 16]
  cmp  r6, r15
  ble  gfx_runs.under
  mov  r7, r18
  adpc ra, 4
  jmp  gfx_bound
gfx_runs.under:
  swa  r8, [r2, 8]
  add  r3, r3, -1
  bnz  gfx_runs.loop
gfx_runs.done:
  pop  ra
  ret

# Merge the visible runs with the free intervals in the same order as
# meet_runs. Private entry from gfx_march with r1/r20 Hot, r3 pairs,
# r21 march word. Keep the marcher's r20-r27 intact on return. The
# aligned stack holds ten projected runs (eight pairs plus ground and
# sky), then fourteen output intervals, then the input and end cursors.
# Strip routines may use all caller registers and Hot.scratch.
  .define RUN_SIZE 24
  .define FREE_ROWS 240
  .define CURSOR 352
  .define RUN_END 356
  .define MERGE_BYTES 360
gfx_solid:
  push ra
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  add  sp, sp, -360
  mov  r2, sp
  add  r4, r3, 16
  adpc ra, 4
  jmp  gfx_runs
  cmp  r1, r0
  bz   gfx_solid.done
  mul  r1, r1, RUN_SIZE
  add  r1, r1, sp
  swa  r1, [sp, RUN_END]
  lwa  r2, [r20, LOWEST]
  lsl  r2, r2, 2
  add  r2, r20, r2
  add  r27, sp, FREE_ROWS
  # r22..r23 delimit the remaining rows (exclusive bottom, top).
  # r24 points to the current run. r27 is the next output pair.
gfx_solid.interval:
  swa  r2, [sp, CURSOR]
  lwa  r22, [r2, BOT]
  lwa  r23, [r2, TOP]
  mov  r24, sp
gfx_solid.run:
  lwa  r25, [r24, 12]
  cmp  r25, r22
  bge  gfx_solid.next
  lwa  r26, [r24, 8]
  cmp  r26, r23
  ble  gfx_solid.keep
  cmp  r25, r23
  cmovl r25, r23
  cmp  r26, r22
  cmovg r26, r22
  bge  gfx_solid.faces
  # The gap under this run cannot meet any higher run. Keep it now.
  add  r1, sp, CURSOR
  cmp  r27, r1
  bae  gfx_solid.faces
  swa  r26, [r27], 4
  swa  r22, [r27], 4
gfx_solid.faces:
  # [r25,r26) hit this run. Its underside ends at the horizon.
  mov  r22, r25
  cmp  r25, r26
  cmovge r22, r26
  bge  gfx_solid.next
  lwa  r7, [r24, 16]
  lwa  r2, [r20, SPLIT]
  cmp  r2, r26
  cmovg r2, r26
  cmp  r7, r25
  cmovl r7, r25
  sub  r3, r2, r7
  ble  gfx_solid.front
  mov  r26, r7
  add  r2, r2, -1
  lwa  r4, [r24]
  mov  r5, r0
  lsr  r6, r21, 24
  and  r6, r6, 127
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_solid.plane
gfx_solid.front:
  lwa  r25, [r24, 20]
  cmp  r25, r22
  cmovl r25, r22
  cmp  r25, r26
  cmovg r25, r26
  bge  gfx_solid.top
  lwa  r4, [r24]
  cmp  r4, 127
  bz   gfx_solid.top
  sub  r3, r26, r25
  add  r2, r26, -1
  lwa  r5, [r24, 4]
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_wall
gfx_solid.top:
  sub  r3, r25, r22
  ble  gfx_solid.next
  lwa  r4, [r24, 4]
  cmp  r4, 128
  bz   gfx_solid.next
  add  r2, r25, -1
  add  r5, r0, 1
  lsr  r6, r21, 10
  and  r6, r6, 127
  mov  r1, r20
  adpc ra, 4
  jmp  gfx_solid.plane
gfx_solid.next:
  cmp  r22, r23
  ble  gfx_solid.advance
  add  r24, r24, RUN_SIZE
  lwa  r1, [sp, RUN_END]
  cmp  r24, r1
  bb   gfx_solid.run
gfx_solid.keep:
  add  r1, sp, CURSOR
  cmp  r27, r1
  bae  gfx_solid.advance
  swa  r23, [r27], 4
  swa  r22, [r27], 4
gfx_solid.advance:
  lwa  r2, [sp, CURSOR]
  lwa  r3, [r20, HIGHEST]
  lsl  r3, r3, 2
  add  r3, r20, r3
  add  r2, r2, 4
  cmp  r2, r3
  bbe  gfx_solid.interval
  # Only now may the result overwrite the original intervals.
  add  r1, sp, FREE_ROWS
  sub  r2, r27, r1
  lsr  r2, r2, 3
  add  r2, r2, -1
  swa  r0, [r20, LOWEST]
  swa  r2, [r20, HIGHEST]
  cmp  r2, r0
  bl   gfx_solid.done
  mov  r3, r20
gfx_solid.copy:
  lwa  r4, [r1], 4
  lwa  r5, [r1], 4
  swa  r4, [r3, TOP]
  swa  r5, [r3, BOT]
  add  r3, r3, 4
  cmp  r1, r27
  bb   gfx_solid.copy
gfx_solid.done:
  add  sp, sp, MERGE_BYTES
  pop  r27
  pop  r26
  pop  r25
  pop  r24
  pop  r23
  pop  r22
  pop  ra
  ret

# Same register arguments as gfx_own, plus the cached plane height
# in r6. Only that plane may take the cached light and material.
gfx_solid.plane:
  cmp  r4, r6
  bz   gfx_own
  jmp  gfx_other

# Project on the whole band. Inputs r1 Hot, r2 height below 128,
# r3 positive distance. Return row in r1, clobber r1-r19 only.
# Keep the incoming link in r18 while gfx_bound checks the estimate.
  .global gfx_row
gfx_row:
  mov  r18, ra
  mov  r19, r1
  mov  r6, r2
  mov  r7, r3
  lwa  r12, [r1, ROW_LO]
  lwa  r13, [r1, ROW_HI]
  lwa  r14, [r1, SPLIT]
  lwa  r16, [r1, RAY_BASE]
  adpc ra, 4
  jmp  gfx_bound
  mov  r1, r8
  mov  ra, r18
  ret

# First free row below height r6 at positive distance r7, in r8.
# r12/r13 delimit the rows, r14 split, r16 ray, r19 Hot. Changes
# r4 and r8-r11. Use projected_row's estimate, then settle the exact
# boundary with the table: its rounding decides every tie.
gfx_bound:
  mov  r8, r12
  cmp  r6, 128
  bz   gfx_bound.done
  lwa  r4, [r19, SIN_PITCH]
  lwa  r8, [r19, CAM_Y]
  lsl  r11, r6, 16
  cmp  r4, r0
  bnz  gfx_bound.tilt
  # Rise times FOCAL fits a signed word throughout the 128-block world.
  sub  r8, r8, r11
  mul  r8, r8, 160
  div  r8, r8, r7
  add  r8, r8, r14
  jmp  gfx_bound.clip
gfx_bound.tilt:
  # Rotate rise and depth in units of 1/512 block. r11 becomes
  # forward distance, r10 the perpendicular rise.
  sub  r8, r11, r8
  asr  r8, r8, 7
  lwa  r9, [r19, DEPTH_SCALE]
  lsl  r11, r7, 1
  mulhu r9, r11, r9
  lsr  r9, r9, 7
  lwa  r10, [r19, COS_PITCH]
  mul  r11, r9, r10
  mul  r9, r9, r4
  mul  r10, r8, r10
  mul  r8, r8, r4
  add  r11, r11, r8
  ble  gfx_bound.behind
  sub  r10, r10, r9
  add  r9, r0, 160
  div  r11, r11, r9
  add  r8, r0, 1
  cmp  r11, r0
  cmovz r11, r8
  div  r8, r10, r11
  sub  r8, r8, 118           # VIEW_H / 2 minus the projected rise
  jmp  gfx_bound.clip
gfx_bound.behind:
  mov  r8, r13
  cmp  r4, r0
  cmovl r8, r12
gfx_bound.clip:
  cmp  r8, r12
  cmovl r8, r12
  cmp  r8, r13
  cmovg r8, r13
  lsl  r10, r6, 10
  add  r10, r10, r16
  lsl  r11, r8, 2
  add  r11, r11, r10
  # Below the horizon the row is below the plane when d > reach.
  # Above, it is below the plane when d < reach.
gfx_bound.back:
  cmp  r8, r12
  ble  gfx_bound.ahead
  lwa  r4, [r11, -4]
  cmp  r8, r14
  ble  gfx_bound.back_up
  cmp  r4, r7
  bae  gfx_bound.ahead
  jmp  gfx_bound.earlier
gfx_bound.back_up:
  cmp  r4, r7
  bbe  gfx_bound.ahead
gfx_bound.earlier:
  add  r11, r11, -4
  add  r8, r8, -1
  jmp  gfx_bound.back
gfx_bound.ahead:
  cmp  r8, r13
  bge  gfx_bound.done
  lwa  r4, [r11]
  cmp  r8, r14
  bl   gfx_bound.ahead_up
  cmp  r4, r7
  bb   gfx_bound.done
  jmp  gfx_bound.later
gfx_bound.ahead_up:
  cmp  r4, r7
  ba   gfx_bound.done
gfx_bound.later:
  add  r11, r11, 4
  add  r8, r8, 1
  jmp  gfx_bound.ahead
gfx_bound.done:
  ret

# Composite n > 0 rows upwards. Inputs r1 colour, r2 depth, r3 late
# colour, r4 late depth, r5 sky phase (stride four half words), all at
# the bottom row. r6 count, r7 nonzero for cutouts. No result. Changes
# r1-r12, no stack or calls. A hole or a nearer solid keeps its pixel.
  .global gfx_lay
gfx_lay:
  movi r8, 0xeee
gfx_lay.next:
  lda  r9, [r3]
  and  r0, r9, 0x8000
  bnz  gfx_lay.skip
  lda  r10, [r4]
  lda  r11, [r2]
  cmp  r10, r11
  ba   gfx_lay.skip
  cmp  r7, r0
  bnz  gfx_lay.cut
  # Clear each channel's low bit before taking the half sum. Glass
  # and water preserve the depth behind them for the model projector.
  lda  r12, [r1]
  and  r0, r12, 0x8000
  bz   gfx_lay.mix
  lda  r12, [r5]
gfx_lay.mix:
  and  r12, r12, r8
  and  r9, r9, r8
  add  r9, r9, r12
  lsr  r9, r9, 1
  jmp  gfx_lay.write
gfx_lay.cut:
  sda  r10, [r2]
gfx_lay.write:
  sda  r9, [r1]
gfx_lay.skip:
  add  r1, r1, -2
  add  r2, r2, -2
  add  r3, r3, -2
  add  r4, r4, -2
  add  r5, r5, -8
  add  r6, r6, -1
  bnz  gfx_lay.next
  ret

# Interior plane, e.g. a bridge. r1 Hot, r2 bottom row, r3 count,
# r4 height, r5 top flag. Tail call gfx_flat with corners in r6,
# tile in r7 and last corner hue in r8. Caller registers only, no stack.
# A neighbouring ray often hits the same face. Cache the view-independent
# values in the worker's own page. A full tag includes the ring cell,
# plane (including height 128) and side. Cell zero is a guard, never a hit.
  .define PLANE_MASK 63
  .define CORNERS 256         # one word per slot in each of four arrays
  .define TILE_IDS 512
  .define HUE_IDS 768
  .global gfx_other
gfx_other:
  lwa  r9, [r1, CELL]
  lwa  r19, [r1, P_PLANES]
  cmp  r19, r0
  bz   gfx_other.material
  lsr  r10, r9, 4
  xor  r10, r10, r9
  xor  r10, r10, r4
  and  r10, r10, PLANE_MASK
  lsl  r10, r10, 2
  add  r19, r19, r10
  lsl  r11, r9, 9
  lsl  r12, r4, 1
  or   r11, r11, r12
  or   r11, r11, r5
  lwa  r12, [r19]
  cmp  r11, r12
  bnz  gfx_other.miss
  lwa  r6, [r19, CORNERS]
  lwa  r7, [r19, TILE_IDS]
  lwa  r8, [r19, HUE_IDS]
  jmp  gfx_flat
gfx_other.miss:
  swa  r11, [r19]
gfx_other.material:
  # The block lies one below its top or at its underside. The two
  # parity bits select a quadrant for faces painted across four blocks.
  lsl  r10, r9, 7
  add  r10, r10, r4
  sub  r10, r10, r5
  lwa  r11, [r1, P_VOX]
  add  r10, r10, r11
  lba  r10, [r10]
  lsl  r10, r10, 4           # 16 bytes per Block
  lwa  r11, [r1, P_BLOCKS]
  add  r10, r10, r11
  lba  r11, [r10, 6]         # Block.many
  cmp  r5, r0
  bz   gfx_other.bottom
  lda  r7, [r10]
  and  r0, r11, 1
  bz   gfx_other.vertices
  jmp  gfx_other.part
gfx_other.bottom:
  lda  r7, [r10, 4]
  and  r0, r11, 4
  bz   gfx_other.vertices
gfx_other.part:
  lsr  r10, r9, 4
  and  r10, r10, 2
  and  r11, r9, 1
  or   r10, r10, r11
  xor  r10, r10, 3
  add  r7, r7, r10
gfx_other.vertices:
  lwa  r10, [r1, P_DAY]
  add  r10, r10, r9
  lba  r10, [r10]
  lsl  r9, r9, 7
  add  r9, r9, r4
  lsl  r9, r9, 1
  lwa  r11, [r1, P_VERT]
  add  r9, r9, r11
  mov  r6, r0
  mov  r11, r0
  lwa  r12, [r1, SUN_HUE]
  add  r18, r0, 255
  # Visit the two x neighbours, then the next z row. As in vert_word,
  # use the brighter hue plus half the weaker intensity, capped at 255.
gfx_other.corner:
  lda  r13, [r9]
  and  r14, r13, 63
  add  r14, r1, r14
  lba  r14, [r14, GLOW]
  lsr  r15, r13, 10
  and  r15, r15, 15
  add  r15, r1, r15
  lba  r15, [r15, SUN]
  mul  r15, r15, r10
  lsr  r15, r15, 8
  lsr  r8, r13, 6
  and  r8, r8, 15
  mov  r16, r14
  cmp  r15, r14
  cmovg r8, r12
  cmovg r14, r15
  cmovg r15, r16
  lsr  r15, r15, 1
  add  r14, r14, r15
  cmp  r14, r18
  cmovg r14, r18
  and  r14, r14, 252
  lsr  r13, r13, 14
  or   r14, r14, r13
  lsl  r14, r14, r11
  or   r6, r6, r14
  add  r11, r11, 8
  cmp  r11, 32
  bz   gfx_other.ready
  add  r9, r9, 256
  cmp  r11, 16
  bnz  gfx_other.corner
  # Columns are 256 bytes apart in x and 8192 apart in z.
  movi r17, 7680
  add  r9, r9, r17
  jmp  gfx_other.corner

gfx_other.ready:
  cmp  r19, r0
  bz   gfx_flat
  swa  r6, [r19, CORNERS]
  swa  r7, [r19, TILE_IDS]
  swa  r8, [r19, HUE_IDS]
  jmp  gfx_flat

# Walls, planes and their lighting fit in the next instruction page.
  .align 4096
# Corner light. Input r1 packed vertex, r12 day, r13 face openness table,
# r20 Hot. Return r1 brightness | openness << 16, r2 hue. Clobbers r3-r7.
gfx_vertex:
  and  r3, r1, 63
  add  r3, r20, r3
  lba  r3, [r3, GLOW]
  lsr  r4, r1, 10
  and  r4, r4, 15
  add  r4, r20, r4
  lba  r4, [r4, SUN]
  mul  r4, r4, r12
  lsr  r4, r4, 8
  lsr  r2, r1, 6
  and  r2, r2, 15
  lwa  r5, [r20, SUN_HUE]
  mov  r6, r3
  cmp  r4, r3
  cmovg r2, r5
  cmovg r3, r4
  cmovg r4, r6
  lsr  r4, r4, 1
  add  r3, r3, r4
  add  r7, r0, 255
  cmp  r3, r7
  cmovg r3, r7
  lsr  r1, r1, 14
  add  r1, r13, r1
  lba  r1, [r1]
  lsl  r1, r1, 16
  or   r1, r1, r3
  ret

# Lamp and corner light. r1 packed word, r2 horizontal lamp distance,
# r3 signed vertical separation, r20 Hot. Return r1 raw brightness, r2
# lamp, r3 visible brightness (4..248). Clobbers r4-r8.
gfx_lamp:
  cmp  r2, 255
  bl   gfx_lamp.none
  sub  r4, r0, r3
  cmovns r3, r4
  lsr  r3, r3, 13
  lwa  r4, [r20, LAMP_SCALE]
  mul  r3, r3, r4
  lsr  r3, r3, 8
  mov  r4, r2
  cmp  r2, r3
  cmovl r2, r3
  cmovl r3, r4
  lsr  r4, r3, 2
  lsr  r3, r3, 3
  add  r2, r2, r4
  add  r2, r2, r3
  cmp  r2, 255
  bl   gfx_lamp.none
  add  r2, r20, r2
  lba  r2, [r2, LAMP]
  jmp  gfx_lamp.mix
gfx_lamp.none:
  mov  r2, r0
gfx_lamp.mix:
  lsr  r4, r1, 16
  and  r1, r1, 255
  mov  r5, r1
  mov  r6, r2
  cmp  r2, r1
  cmovg r5, r2
  cmovg r6, r1
  lsr  r6, r6, 1
  add  r5, r5, r6
  mul  r3, r4, r5
  lsr  r3, r3, 8
  add  r7, r0, 4
  add  r8, r0, 248
  cmp  r3, r7
  cmovl r3, r7
  cmp  r3, r8
  cmovg r3, r8
  ret

# Select a shade ramp by the lamp's share. r1 hue, r2 lamp, r3 raw light,
# r20 Hot. Return ramp in r1. Clobbers r2-r6.
gfx_shade:
  lwa  r4, [r20, COL]
  and  r4, r4, 1
  bz   gfx_shade.even
  lsr  r5, r2, 1
  add  r2, r2, r5
  jmp  gfx_shade.choose
gfx_shade.even:
  lsr  r5, r2, 2
  sub  r2, r2, r5
gfx_shade.choose:
  mul  r5, r2, 5
  cmp  r5, r3
  bl   gfx_shade.addr
  add  r1, r1, 16
  cmp  r2, r3
  bl   gfx_shade.addr
  add  r1, r1, 16
  mul  r6, r3, 5
  cmp  r2, r6
  bl   gfx_shade.addr
  add  r1, r1, 16
gfx_shade.addr:
  lsl  r1, r1, 14
  lwa  r4, [r20, P_SHADE]
  add  r1, r4, r1
  ret

# Distant face. r1 packed light, r2 hue, r3 tile, r4 height, r20 Hot.
# Return the grain-dithered, fogged colour in r1. Clobbers r2-r11.
gfx_far:
  lwa  r5, [r20, CELL]
  lsl  r5, r5, 7
  or   r5, r5, r4
  movi r6, 2654435761
  mul  r5, r5, r6
  lsr  r6, r5, 15
  xor  r5, r5, r6
  movi r6, 2246822519
  mul  r5, r5, r6
  lsr  r5, r5, 24
  lsr  r6, r1, 16
  and  r1, r1, 255
  mul  r1, r1, r6
  lsr  r1, r1, 8
  and  r7, r5, 7
  add  r1, r1, r7
  add  r7, r0, 255
  cmp  r1, r7
  cmovg r1, r7
  lsr  r1, r1, 3
  lsl  r2, r2, 5
  or   r1, r1, r2
  lsl  r1, r1, 9
  lwa  r6, [r20, P_MEANS]
  add  r6, r6, r3
  lba  r6, [r6]
  and  r0, r5, 48
  bnz  gfx_far.sample
  lwa  r7, [r20, P_SHINE]
  add  r7, r7, r3
  lba  r7, [r7]
  cmp  r7, r0
  cmovnz r6, r7
gfx_far.sample:
  lwa  r7, [r20, P_SHADE]
  add  r1, r7, r1
  lsl  r6, r6, 1
  add  r1, r1, r6
  lda  r1, [r1]

# Apply fog to a 12-bit colour in r1 for the strip at Hot r20.
# Return r1, clobber r6-r7. Also entered by the cached plane path.
gfx_fog:
  lwa  r6, [r20, ENTRY]
  lwa  r7, [r20, LENGTH]
  # Entry is below 2^28 at the steepest band, length below 2^20.
  # Splitting the shift between them gives the middle word directly.
  lsl  r6, r6, 4
  lsl  r7, r7, 12
  mulhu r6, r6, r7
  lwa  r7, [r20, FOG_START]
  sub  r6, r6, r7
  lwa  r7, [r20, FOG_SHIFT]
  asr  r6, r6, r7
  bnps gfx_far.done
  add  r7, r0, 10
  cmp  r6, r7
  cmovg r6, r7
  lwa  r7, [r20, P_FOG]
  lsl  r6, r6, 13
  add  r7, r7, r6
  lsl  r1, r1, 1
  add  r1, r7, r1
  lda  r1, [r1]
gfx_far.done:
  ret

# Vertical strip, ABI arguments Hot, bottom row, count, lo, hi (exclusive).
# No result, changes r1-r19. Save ra and r20-r27 on the aligned word stack.
# r20 Hot, r21 current tau address, r22 last tau address, r23 entry << 3,
# r24 current block, r25 last block, r26 colour cursor, r27 depth cursor.
  .global gfx_wall
gfx_wall:
  push ra
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  mov  r20, r1
  lsl  r6, r2, 1
  lwa  r26, [r20, OUT]
  lwa  r27, [r20, DEEP]
  add  r26, r26, r6
  add  r27, r27, r6
  lwa  r23, [r20, ENTRY]
  lwa  r7, [r20, AXIS]
  cmp  r7, r0
  bl   gfx_wall.inside
  cmp  r5, r4
  ble  gfx_strip_return
  lwa  r21, [r20, P_VIEW]
  lsl  r6, r6, 1
  add  r21, r21, r6
  add  r6, r3, -1
  lsl  r6, r6, 2
  sub  r22, r21, r6
  lsl  r23, r23, 3
  lwa  r8, [r20, CAM_Y]
  lwa  r9, [r21]
  lwa  r10, [r22]
  mulh r9, r23, r9
  mulh r10, r23, r10
  add  r9, r9, r8
  add  r10, r10, r8
  asr  r24, r9, 16
  asr  r25, r10, 16
  add  r5, r5, -1
  cmp  r24, r4
  cmovl r24, r4
  cmp  r24, r5
  cmovg r24, r5
  cmp  r25, r4
  cmovl r25, r4
  cmp  r25, r5
  cmovg r25, r5

  # Air colours already include material, light and grain. In ordinary
  # columns clamp against the neighbouring floor and ceiling directly.
  # Tile seams and holes in that column still need the full trim below.
  lwa  r6, [r20, CELL]
  lwa  r8, [r20, ENTRY]
  lwa  r9, [r20, TEX_D]
  cmp  r8, r9
  bl   gfx_wall.material
  lwa  r15, [r20, P_FAR]
  cmp  r15, r0
  bz   gfx_wall.material
  # Bit 31 of the material word is FACE_COLOUR. If no exposed side
  # has colour, even the nearest visible height is immaterial.
  lwa  r9, [r20, P_FACE]
  lsl  r10, r6, 4
  add  r9, r9, r10
  lwa  r9, [r9, 8]
  cmp  r9, r0
  bge  gfx_wall.dark
  lwa  r9, [r20, STEP_X]
  lwa  r10, [r20, STEP_Z]
  cmp  r7, r0
  cmovnz r9, r10
  sub  r9, r6, r9
  lsl  r9, r9, 2
  lwa  r10, [r20, P_MARCH]
  add  r9, r9, r10
  lwa  r9, [r9]
  cmp  r9, r0
  bl   gfx_wall.material
  lsr  r10, r9, 24
  lsr  r9, r9, 10
  and  r9, r9, 127
  cmp  r24, r9
  cmovl r24, r9
  cmp  r24, r10
  cmovge r24, r5
  cmp  r24, r5
  cmovg r24, r5
  add  r10, r10, -1
  cmp  r25, r10
  cmovg r25, r10
  cmp  r25, r24
  cmovl r25, r24
  lsr  r19, r8, 10
  jmp  gfx_wall.cached
gfx_wall.material:
  # Select the transverse axis, the step through this face and the two
  # corner columns. The cell index runs from one, hence reversed parity.
  add  r13, r20, OPEN
  cmp  r7, r0
  bnz  gfx_wall.z
  lwa  r9, [r20, STEP_X]
  lwa  r10, [r20, JUMP_X]
  lwa  r11, [r20, RZ]
  lwa  r12, [r20, CAM_Z]
  add  r13, r13, 4
  lsr  r14, r6, 5
  add  r15, r0, 32
  cmp  r9, r0
  setl r16
  mov  r17, r16
  jmp  gfx_wall.coords
gfx_wall.z:
  lwa  r9, [r20, STEP_Z]
  lwa  r10, [r20, JUMP_Z]
  lwa  r11, [r20, RX]
  lwa  r12, [r20, CAM_X]
  add  r13, r13, 8
  mov  r14, r6
  add  r15, r0, 1
  cmp  r9, r0
  setg r16
  setl r17
  lsl  r17, r17, 5
gfx_wall.coords:
  swa  r13, [r20, FACE_OPEN]
  add  r17, r6, r17
  lsl  r17, r17, 8
  lwa  r18, [r20, P_VERT]
  add  r17, r17, r18
  swa  r17, [r20, LEFT]
  and  r14, r14, 1
  xor  r14, r14, 1
  xor  r18, r14, r16
  swa  r18, [r20, PART]
  # The distant material uses only the left vertex and tile parity.
  lwa  r18, [r20, TEX_D]
  cmp  r8, r18
  bge  gfx_wall.previous
  lsl  r15, r15, 8
  add  r15, r17, r15
  swa  r15, [r20, RIGHT]
  mul  r15, r8, r11
  mulh r11, r8, r11
  lsr  r15, r15, 16
  lsl  r11, r11, 16
  or   r15, r15, r11
  add  r15, r15, r12
  lsr  r11, r15, 16
  and  r11, r11, 1
  lsr  r15, r15, 8
  and  r15, r15, 255
  cmp  r11, r14
  bz   gfx_wall.parity
  asr  r11, r15, 7
  add  r11, r11, -1
  and  r15, r11, 255
gfx_wall.parity:
  swa  r15, [r20, IN_FACE]
  lsr  r15, r15, 4
  mul  r16, r16, 15
  xor  r15, r15, r16
  swa  r15, [r20, TEX_U]

gfx_wall.previous:
  # Look through a tile guard to find the actual column in front. Trim
  # endpoint heights rounded into its solid blocks, as in wall().
  sub  r9, r6, r9
  lwa  r11, [r20, P_MARCH]
  lsl  r12, r9, 2
  add  r11, r11, r12
  lwa  r11, [r11]
  and  r0, r11, 1
  bz   gfx_wall.front
  sub  r10, r9, r10
  cmp  r7, r0
  bnz  gfx_wall.previous_z
  xor  r10, r10, r9
  movi r11, 8191
  and  r10, r10, r11
  xor  r9, r9, r10
  jmp  gfx_wall.front
gfx_wall.previous_z:
  movi r9, 65535
  and  r9, r9, r10
gfx_wall.front:
  swa  r9, [r20, FRONT_CELL]
  lwa  r12, [r20, P_DAY]
  add  r12, r12, r9
  lba  r12, [r12]
  swa  r12, [r20, DAY]
  lwa  r11, [r20, P_VOX]
  lsl  r6, r6, 7
  add  r6, r6, r11
  swa  r6, [r20, VOX]
  lsl  r9, r9, 7
  add  r9, r9, r11
  add  r10, r20, P_SIDES
gfx_wall.trim_low:
  cmp  r24, r5
  bge  gfx_wall.trim_high
  add  r11, r9, r24
  lba  r11, [r11]
  lsl  r11, r11, 1
  add  r11, r10, r11
  lda  r11, [r11]
  and  r0, r11, SOLID
  bz   gfx_wall.trim_high
  add  r24, r24, 1
  jmp  gfx_wall.trim_low
gfx_wall.trim_high:
  cmp  r25, r24
  ble  gfx_wall.start
  add  r11, r9, r25
  lba  r11, [r11]
  lsl  r11, r11, 1
  add  r11, r10, r11
  lda  r11, [r11]
  and  r0, r11, SOLID
  bz   gfx_wall.start
  add  r25, r25, -1
  jmp  gfx_wall.trim_high
gfx_wall.start:
  lsr  r19, r8, 10
  lwa  r10, [r20, TEX_D]
  cmp  r8, r10
  bge  gfx_wall.far
  lwa  r10, [r20, REACH]
  mulh r10, r8, r10
  swa  r10, [r20, OUT_LAMP]
  lwa  r10, [r20, MIP_D]
  cmp  r8, r10
  bl   gfx_wall.near
  lwa  r9, [r20, FRONT_CELL]
  lsl  r9, r9, 8
  lwa  r10, [r20, P_LITE]
  add  r9, r9, r10
  swa  r9, [r20, LEFT]
  jmp  gfx_wall.mid
gfx_wall.near:
  lwa  r10, [r20, COL]
  and  r10, r10, 1
  lsl  r10, r10, 3
  add  r10, r10, r20
  add  r10, r10, DITHER
  swa  r10, [r20, THRESHOLD]
  mov  r1, r24
  adpc ra, 4
  jmp  gfx_wall_light
  swa  r1, [r20, EDGE_WORD]
  swa  r2, [r20, EDGE_LAMP]
  swa  r3, [r20, EDGE_LIT]
  swa  r9, [r20, EDGE_HUE]

  # Walk the blocks upwards, reusing each upper edge as the next lower
  # edge. Compute the shade ramp once per block, then sample each row.
gfx_wall.block:
  add  r1, r24, 1
  adpc ra, 4
  jmp  gfx_wall_light
  lwa  r14, [r20, EDGE_LIT]
  sub  r15, r3, r14
  lsl  r14, r14, 6
  swa  r3, [r20, EDGE_LIT]
  lwa  r3, [r20, EDGE_WORD]
  swa  r1, [r20, EDGE_WORD]
  add  r3, r3, r1
  lsr  r3, r3, 1
  lwa  r4, [r20, EDGE_LAMP]
  swa  r2, [r20, EDGE_LAMP]
  add  r2, r2, r4
  lsr  r2, r2, 1
  lwa  r1, [r20, EDGE_HUE]
  swa  r9, [r20, EDGE_HUE]
  lwa  r4, [r20, COL]
  and  r0, r4, 1
  cmovz r1, r9
  adpc ra, 4
  jmp  gfx_shade
  mov  r16, r1
  adpc ra, 4
  jmp  gfx_wall_tile
  lwa  r4, [r20, TEX_U]
  lwa  r5, [r20, P_TEXTURES]
  lsl  r3, r3, 8
  lsl  r4, r4, 4
  add  r4, r4, 15
  add  r18, r5, r3
  add  r18, r18, r4
  lsl  r4, r24, 16
  lwa  r5, [r20, CAM_Y]
  sub  r5, r5, r4
  movi r6, 65535
  # Fold the two dither thresholds into the base brightness once.
  lwa  r8, [r20, THRESHOLD]
  lwa  r9, [r8]
  lwa  r10, [r8, 4]
  add  r9, r9, r14
  add  r10, r10, r14
gfx_wall.pixel:
  lwa  r1, [r21]
  mulh r1, r23, r1
  add  r1, r1, r5
  # Only boundary rows fall outside the unsigned fraction range.
  cmp  r1, r6
  ba   gfx_wall.edge
gfx_wall.sample:
  lsr  r2, r1, 12
  sub  r2, r18, r2
  lba  r2, [r2]
  lsl  r2, r2, 1
  mul  r1, r1, r15
  asr  r1, r1, 10
  mov  r3, r9
  and  r0, r21, 4
  cmovnz r3, r10
  add  r1, r1, r3
  and  r1, r1, 0x3e00
  add  r1, r1, r16
  add  r1, r1, r2
  lda  r1, [r1]
  sda  r1, [r26], -2
  sda  r19, [r27], -2
  add  r21, r21, -4
  cmp  r21, r22
  bge  gfx_wall.pixel
  jmp  gfx_strip_return
gfx_wall.edge:
  cmp  r1, r0
  cmovl r1, r0
  bl   gfx_wall.sample
  cmp  r24, r25
  cmovge r1, r6
  bge  gfx_wall.sample
  add  r24, r24, 1
  jmp  gfx_wall.block

  # A half-size wall takes one sample of air from the column we left.
  # Shift the 13 light bits into vertex format and select full openness.
  # r12 day and r13 orientation persist across calls. Reuse LEFT for
  # the air column now that both vertex pointers are dead.
gfx_wall.mid:
  lwa  r12, [r20, DAY]
  lwa  r13, [r20, FACE_OPEN]
gfx_wall.mid_block:
  lwa  r1, [r20, LEFT]
  lsl  r2, r24, 1
  add  r1, r1, r2
  lda  r1, [r1]
  lsl  r1, r1, 1
  movi r2, 0xc000
  or   r1, r1, r2
  adpc ra, 4
  jmp  gfx_vertex
  mov  r9, r2
  lwa  r2, [r20, OUT_LAMP]
  lsl  r3, r24, 16
  lwa  r4, [r20, CAM_Y]
  sub  r14, r4, r3
  movi r3, 32768
  sub  r3, r3, r14
  adpc ra, 4
  jmp  gfx_lamp
  lsr  r15, r3, 3
  mov  r3, r1
  mov  r1, r9
  adpc ra, 4
  jmp  gfx_shade
  lsl  r15, r15, 9
  add  r16, r1, r15
  adpc ra, 4
  jmp  gfx_wall_tile
  lwa  r4, [r20, TEX_U]
  lwa  r5, [r20, P_MIPS]
  lsl  r3, r3, 6
  lsr  r4, r4, 1
  lsl  r4, r4, 3
  add  r4, r4, 7
  add  r18, r5, r3
  add  r18, r18, r4
  movi r6, 65535
gfx_wall.mid_pixel:
  lwa  r1, [r21]
  mulh r1, r23, r1
  add  r1, r1, r14
  cmp  r1, r6
  ba   gfx_wall.mid_edge
gfx_wall.mid_sample:
  lsr  r2, r1, 13
  sub  r2, r18, r2
  lba  r2, [r2]
  lsl  r2, r2, 1
  add  r2, r16, r2
  lda  r1, [r2]
  sda  r1, [r26], -2
  sda  r19, [r27], -2
  add  r21, r21, -4
  cmp  r21, r22
  bge  gfx_wall.mid_pixel
  jmp  gfx_strip_return
gfx_wall.mid_edge:
  cmp  r1, r0
  cmovl r1, r0
  bl   gfx_wall.mid_sample
  cmp  r24, r25
  cmovge r1, r6
  bge  gfx_wall.mid_sample
  add  r24, r24, 1
  jmp  gfx_wall.mid_block

  # In darkness all rows in this strip use the same fogged black.
  # r26/r27 point at the bottom pixel and its depth. r3 counts rows.
gfx_wall.dark:
  lsr  r19, r8, 10
  mov  r1, r0
  adpc ra, 4
  jmp  gfx_fog
gfx_wall.dark_fill:
  sda  r1, [r26], -2
  sda  r19, [r27], -2
  add  r3, r3, -1
  bnz  gfx_wall.dark_fill
  jmp  gfx_strip_return

  # Take the fog row once per strip. Each pixel addresses the cached
  # colour directly, even if a steep ray skips a block between rows.
gfx_wall.far:
  lwa  r15, [r20, P_FAR]
  cmp  r15, r0
  bz   gfx_wall.under
  lwa  r6, [r20, CELL]
gfx_wall.cached:
  lsl  r6, r6, 8
  add  r15, r15, r6
  lwa  r14, [r20, CAM_Y]
  lwa  r7, [r20, LENGTH]
  lsl  r6, r23, 1
  lsl  r7, r7, 12
  mulhu r6, r6, r7
  lwa  r7, [r20, FOG_START]
  sub  r6, r6, r7
  lwa  r7, [r20, FOG_SHIFT]
  asr  r6, r6, r7
  cmovs r6, r0
  add  r7, r0, 10
  cmp  r6, r7
  cmovg r6, r7
  lwa  r7, [r20, P_FOG]
  lsl  r6, r6, 13
  add  r7, r7, r6
gfx_wall.cached_row:
  lwa  r3, [r21], -4
  mulh r3, r23, r3
  add  r3, r14, r3
  asr  r3, r3, 16
  cmp  r3, r25
  cmovg r3, r25
  cmp  r3, r24
  cmovl r3, r24
  lsl  r3, r3, 1
  add  r3, r15, r3
  lda  r1, [r3]
  lsl  r1, r1, 1
  add  r1, r7, r1
  lda  r1, [r1]
  sda  r1, [r26], -2
  sda  r19, [r27], -2
  cmp  r21, r22
  bge  gfx_wall.cached_row
  jmp  gfx_strip_return

  # Under water the palette is different, so keep the original sample.
gfx_wall.under:
  lwa  r14, [r20, CAM_Y]
  lwa  r15, [r20, LEFT]
  add  r16, r0, -1
gfx_wall.far_row:
  lwa  r3, [r21], -4
  mulh r3, r23, r3
  add  r3, r14, r3
  asr  r3, r3, 16
  cmp  r3, r25
  cmovg r3, r25
  cmp  r3, r24
  cmovg r24, r3
  cmp  r16, r24
  bz   gfx_wall.store
  mov  r16, r24
  lsl  r1, r24, 1
  add  r1, r15, r1
  lda  r1, [r1]
  adpc ra, 4
  jmp  gfx_vertex
  adpc ra, 4
  jmp  gfx_wall_tile
  mov  r4, r24
  adpc ra, 4
  jmp  gfx_far
gfx_wall.store:
  sda  r1, [r26], -2
  sda  r19, [r27], -2
  cmp  r21, r22
  bge  gfx_wall.far_row
  jmp  gfx_strip_return

  # An eye in a solid run sees black, including through a cutout.
gfx_wall.inside:
  lsr  r23, r23, 10
gfx_wall.black:
  sda  r0, [r26], -2
  sda  r23, [r27], -2
  add  r3, r3, -1
  bnz  gfx_wall.black
  jmp  gfx_strip_return

# Wall tile for block r24 in Hot r20. Return r3, clobber r4-r6.
gfx_wall_tile:
  lwa  r4, [r20, VOX]
  add  r4, r4, r24
  lba  r4, [r4]
  lsl  r4, r4, 1
  add  r4, r20, r4
  lda  r4, [r4, P_SIDES]
  movi r5, SIDE_TILE
  and  r3, r4, r5
  and  r0, r4, SIDE_PAIR
  bz   gfx_wall_tile.done
  lwa  r5, [r20, PART]
  and  r6, r24, 1
  xor  r6, r6, 1
  lsl  r6, r6, 1
  add  r3, r3, r5
  add  r3, r3, r6
gfx_wall_tile.done:
  ret

# Horizontal interpolation along one edge. r1 height, r20 Hot. Return
# r1 raw brightness, r2 lamp, r3 visible brightness and r9 nearest hue.
# Clobbers r4-r18. Keep the original link in r18 until the tail call.
gfx_wall_light:
  mov  r18, ra
  mov  r17, r1
  and  r10, r1, 127
  lsl  r10, r10, 1
  lwa  r1, [r20, LEFT]
  add  r1, r1, r10
  lda  r1, [r1]
  lwa  r12, [r20, DAY]
  lwa  r13, [r20, FACE_OPEN]
  adpc ra, 4
  jmp  gfx_vertex
  mov  r8, r1
  mov  r9, r2
  lwa  r1, [r20, RIGHT]
  add  r1, r1, r10
  lda  r1, [r1]
  adpc ra, 4
  jmp  gfx_vertex
  lwa  r10, [r20, IN_FACE]
  cmp  r10, 128
  cmovle r9, r2
  sub  r1, r1, r8
  mul  r1, r1, r10
  lsl  r8, r8, 8
  add  r1, r1, r8
  lsr  r1, r1, 8
  movi r11, 0x00ff00ff
  and  r1, r1, r11
  lwa  r2, [r20, OUT_LAMP]
  lwa  r3, [r20, CAM_Y]
  lsl  r17, r17, 16
  sub  r3, r17, r3
  mov  ra, r18
  jmp  gfx_lamp

# Common return for strips that saved the link and eight callee registers.
gfx_strip_return:
  pop  r27
  pop  r26
  pop  r25
  pop  r24
  pop  r23
  pop  r22
  pop  r21
  pop  r20
  pop  ra
  ret

# Cached floor or ceiling. Same arguments as own_flat, returns through
# gfx_flat with its register contract. Select one half of the face record.
  .global gfx_own
gfx_own:
  lwa  r6, [r1, P_FACE]
  lwa  r7, [r1, CELL]
  lsl  r7, r7, 4
  add  r6, r6, r7
  lwa  r19, [r1, ENTRY]
  lwa  r11, [r1, TEX_D]
  cmp  r19, r11
  bl   gfx_own.full
  lwa  r11, [r1, P_FAR]
  cmp  r11, r0
  bz   gfx_own.full
  cmp  r4, 0
  bz   gfx_flat.empty
  cmp  r4, 127
  bz   gfx_flat.empty
  # Pick the half word before replacing r1 by the colour. Keep the
  # caller's link and Hot register live through gfx_fog and the fill.
  mov  r17, r20
  mov  r20, r1
  mov  r18, ra
  mov  r16, r3
  lwa  r14, [r20, OUT]
  lwa  r15, [r20, DEEP]
  lsl  r9, r2, 1
  add  r14, r14, r9
  add  r15, r15, r9
  add  r7, r6, 2
  cmp  r5, r0
  cmovz r6, r7
  lda  r1, [r6, 12]
  adpc ra, 4
  jmp  gfx_fog
  lsr  r2, r19, 10
  jmp  gfx_flat.fill
gfx_own.full:
  lwa  r7, [r6, 8]
  cmp  r5, r0
  bz   gfx_own.roof
  lwa  r6, [r6]
  lsr  r8, r7, 20
  jmp  gfx_own.parts
gfx_own.roof:
  lwa  r6, [r6, 4]
  lsr  r8, r7, 24
  lsr  r7, r7, 10
gfx_own.parts:
  movi r9, 1023
  and  r7, r7, r9
  and  r8, r8, 15

# Floor or ceiling. ABI inputs Hot, bottom row, count, height, top flag,
# packed corners, tile and hue. No result, clobbers r1-r19. Saves the
# link and r20-r27 on the word stack, restored by gfx_strip_return.
# r20 Hot, r21 ray distance cursor, r22 rows left, r23 entry, r24/r25
# cell entry coordinates, r26/r27 colour and depth cursors.
  .global gfx_flat
gfx_flat:
  cmp  r4, 0
  bz   gfx_flat.empty
  cmp  r4, 127
  bz   gfx_flat.empty
  lwa  r19, [r1, ENTRY]
  lwa  r11, [r1, TEX_D]
  cmp  r19, r11
  bl   gfx_flat.textured
  # One colour per distant strip fits entirely in caller-saved registers.
  # Keep the link in r18 and the caller's Hot register in r17.
  mov  r17, r20
  mov  r20, r1
  mov  r18, ra
  mov  r16, r3
  lwa  r14, [r20, OUT]
  lwa  r15, [r20, DEEP]
  lsl  r9, r2, 1
  add  r14, r14, r9
  add  r15, r15, r9
  and  r10, r6, 3
  add  r10, r20, r10
  add  r11, r10, 12
  cmp  r5, r0
  cmovz r10, r11
  lba  r11, [r10, OPEN]
  lsl  r11, r11, 16
  and  r1, r6, 252
  or   r1, r1, r11
  mov  r2, r8
  mov  r3, r7
  adpc ra, 4
  jmp  gfx_far
  lsr  r2, r19, 10
gfx_flat.fill:
  sda  r1, [r14], -2
  sda  r2, [r15], -2
  add  r16, r16, -1
  bnz  gfx_flat.fill
  mov  r20, r17
  mov  ra, r18
gfx_flat.empty:
  ret
gfx_flat.textured:
  push ra
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  push r26
  push r27
  mov  r20, r1
  mov  r22, r3
  mov  r23, r19
  lwa  r26, [r20, OUT]
  lwa  r27, [r20, DEEP]
  lsl  r9, r2, 1
  add  r26, r26, r9
  add  r27, r27, r9
  add  r10, r20, OPEN
  add  r11, r10, 12
  cmp  r5, r0
  cmovz r10, r11
  and  r11, r6, 3
  add  r11, r10, r11
  lba  r11, [r11]
  lsl  r11, r11, 16
  and  r1, r6, 252
  or   r1, r1, r11
gfx_flat.near:
  # Save the material while the registers hold four packed corner words.
  swa  r7, [r20, PART]
  swa  r8, [r20, EDGE_HUE]
  mov  r12, r1
  lsr  r6, r6, 8
  and  r11, r6, 3
  add  r11, r10, r11
  lba  r11, [r11]
  lsl  r11, r11, 16
  and  r13, r6, 252
  or   r13, r13, r11
  lsr  r6, r6, 8
  and  r11, r6, 3
  add  r11, r10, r11
  lba  r11, [r11]
  lsl  r11, r11, 16
  and  r14, r6, 252
  or   r14, r14, r11
  lsr  r6, r6, 8
  and  r11, r6, 3
  add  r11, r10, r11
  lba  r11, [r11]
  lsl  r11, r11, 16
  and  r15, r6, 252
  or   r15, r15, r11
  lwa  r16, [r20, CAM_Y]
  lsl  r3, r4, 16
  sub  r16, r3, r16
  lwa  r17, [r20, RX8]
  lwa  r18, [r20, RZ8]
  lwa  r19, [r20, SCALE]
  lwa  r21, [r20, RAY_BASE]
  lsl  r4, r4, 10
  add  r21, r21, r4
  lsl  r2, r2, 2
  add  r21, r21, r2
  # Only bits 9..15 of the entry coordinates are needed. Multiplying
  # low words suffices, including for a negative ray direction.
  lwa  r24, [r20, CAM_X]
  lwa  r25, [r20, CAM_Z]
  lwa  r3, [r20, AXIS]
  cmp  r3, r0
  bl   gfx_flat.origin
  bnz  gfx_flat.z
  lwa  r3, [r20, RZ]
  mul  r3, r23, r3
  lsr  r3, r3, 16
  add  r25, r25, r3
  lwa  r24, [r20, STEP_X]
  lsr  r24, r24, 31
  lsl  r24, r24, 7
  jmp  gfx_flat.fraction_z
gfx_flat.z:
  lwa  r3, [r20, RX]
  mul  r3, r23, r3
  lsr  r3, r3, 16
  add  r24, r24, r3
  lwa  r25, [r20, STEP_Z]
  lsr  r25, r25, 31
  lsl  r25, r25, 7
  lsr  r24, r24, 9
  and  r24, r24, 127
  jmp  gfx_flat.light
gfx_flat.origin:
  lsr  r24, r24, 9
  and  r24, r24, 127
gfx_flat.fraction_z:
  lsr  r25, r25, 9
  and  r25, r25, 127
gfx_flat.light:
  # A strip of at most three rows takes one sample in the middle. Longer
  # strips interpolate between endpoints, with the first sample's hue mix.
  mov  r9, r0
  lsr  r10, r22, 1
  cmp  r22, 3
  cmovge r9, r10
  lsl  r9, r9, 2
  sub  r9, r21, r9
  lwa  r1, [r9]
  adpc ra, 4
  jmp  gfx_flat_light
  lsl  r4, r3, 6
  swa  r4, [r20, EDGE_LIT]
  mov  r3, r1
  lwa  r1, [r20, EDGE_HUE]
  adpc ra, 4
  jmp  gfx_shade
  swa  r1, [r20, EDGE_WORD]
  mov  r10, r0
  cmp  r22, 3
  bge  gfx_flat.texture
  add  r1, r22, -1
  lsl  r1, r1, 2
  sub  r1, r21, r1
  lwa  r1, [r1]
  adpc ra, 4
  jmp  gfx_flat_light
  lwa  r4, [r20, EDGE_LIT]
  lsl  r3, r3, 6
  sub  r3, r3, r4
  add  r4, r22, -1
  div  r10, r3, r4
gfx_flat.texture:
  lwa  r9, [r20, EDGE_LIT]
  lwa  r11, [r20, EDGE_WORD]
  lwa  r12, [r20, COL]
  and  r12, r12, 1
  lsl  r12, r12, 3
  add  r12, r12, r20
  add  r12, r12, DITHER
  add  r24, r24, P_SAT_U
  add  r25, r25, SAT_V_BASE
  add  r24, r24, r20
  add  r25, r25, r20
  lwa  r13, [r20, PART]
  lwa  r14, [r20, MIP_D]
  cmp  r23, r14
  bge  gfx_flat.mip
  lwa  r14, [r20, P_TEXTURES]
  lsl  r13, r13, 8
  add  r13, r13, r14
  # Each ray table entry gives both the depth and the way from the
  # cell boundary. Saturating lookup tables absorb edge rounding.
gfx_flat.full:
  lwa  r1, [r21]
  sub  r2, r1, r23
  mulhu r2, r2, r19
  and  r2, r2, 255
  mul  r3, r2, r17
  mul  r4, r2, r18
  asr  r3, r3, 7
  asr  r4, r4, 7
  add  r3, r3, r24
  add  r4, r4, r25
  lba  r3, [r3, 256]
  lba  r4, [r4, 512]
  add  r3, r3, r4
  add  r3, r3, r13
  lba  r3, [r3]
  lsl  r3, r3, 1
  and  r4, r21, 4
  add  r4, r12, r4
  lwa  r4, [r4]
  add  r4, r4, r9
  and  r4, r4, 0x3e00
  add  r4, r4, r11
  add  r4, r4, r3
  lda  r4, [r4]
  lsr  r1, r1, 10
  sda  r4, [r26], -2
  sda  r1, [r27], -2
  add  r9, r9, r10
  add  r21, r21, -4
  add  r22, r22, -1
  bnz  gfx_flat.full
  jmp  gfx_strip_return
gfx_flat.mip:
  lwa  r14, [r20, P_MIPS]
  lsl  r13, r13, 6
  add  r13, r13, r14
  # Half-size tile. Drop a bit of each coordinate before indexing.
gfx_flat.small:
  lwa  r1, [r21]
  sub  r2, r1, r23
  mulhu r2, r2, r19
  and  r2, r2, 255
  mul  r3, r2, r17
  mul  r4, r2, r18
  asr  r3, r3, 7
  asr  r4, r4, 7
  add  r3, r3, r24
  add  r4, r4, r25
  lba  r3, [r3, 256]
  lba  r4, [r4, 512]
  lsr  r3, r3, 2
  and  r3, r3, 56
  lsr  r4, r4, 1
  add  r3, r3, r4
  add  r3, r3, r13
  lba  r3, [r3]
  lsl  r3, r3, 1
  and  r4, r21, 4
  add  r4, r12, r4
  lwa  r4, [r4]
  add  r4, r4, r9
  and  r4, r4, 0x3e00
  add  r4, r4, r11
  add  r4, r4, r3
  lda  r4, [r4]
  lsr  r1, r1, 10
  sda  r4, [r26], -2
  sda  r1, [r27], -2
  add  r9, r9, r10
  add  r21, r21, -4
  add  r22, r22, -1
  bnz  gfx_flat.small
  jmp  gfx_strip_return

# Bilinear light for one distance in r1. Corners in r12-r15, vertical
# separation in r16, ray factors r17-r19 and entry as in gfx_flat.
# Return brightness, lamp and visible light as gfx_lamp. Clobbers r4-r11.
gfx_flat_light:
  sub  r2, r1, r23
  mulhu r2, r2, r19
  and  r2, r2, 255
  mul  r3, r2, r17
  mul  r4, r2, r18
  asr  r3, r3, 7
  asr  r4, r4, 7
  add  r3, r3, r24
  add  r4, r4, r25
  add  r5, r0, 128
  cmp  r3, r0
  cmovl r3, r0
  cmp  r3, r5
  cmovg r3, r5
  cmp  r4, r0
  cmovl r4, r0
  cmp  r4, r5
  cmovg r4, r5
  lsl  r3, r3, 1
  lsl  r4, r4, 1
  movi r5, 0x00ff00ff
  sub  r6, r13, r12
  mul  r6, r6, r3
  lsl  r7, r12, 8
  add  r6, r6, r7
  lsr  r6, r6, 8
  and  r6, r6, r5
  sub  r7, r15, r14
  mul  r7, r7, r3
  lsl  r8, r14, 8
  add  r7, r7, r8
  lsr  r7, r7, 8
  and  r7, r7, r5
  sub  r7, r7, r6
  mul  r7, r7, r4
  lsl  r6, r6, 8
  add  r7, r7, r6
  lsr  r7, r7, 8
  lwa  r2, [r20, REACH]
  mulh r2, r1, r2
  and  r1, r7, r5
  mov  r3, r16
  jmp  gfx_lamp

# Shade and blend one near water strip in place. Inputs r1 Col, r2 reach
# at the bottom row, r3 count, r4 light, r5 light step, r6 palette, r7
# wave offsets, r8 time. Hot.scratch supplies fan, depth, sky, texture,
# mip and the two alternating thresholds, all starting at the bottom.
# User-mode leaf. Clobbers r1-r19, saves r20-r25 on the word stack.
# Like gfx_lay in blend mode this never replaces a solid's depth.
  .global gfx_water
gfx_water:
  push r20
  push r21
  push r22
  push r23
  push r24
  push r25
  lwa  r9, [r1, CAM_X]
  lwa  r10, [r1, CAM_Z]
  lwa  r11, [r1, RX]
  lwa  r12, [r1, RZ]
  lsl  r11, r11, 12
  lsl  r12, r12, 12
  lwa  r13, [r1, MIP_D]
  add  r1, r1, LEFT
  lwa  r14, [r1]
  lwa  r15, [r1, 4]
  lwa  r16, [r1, 8]
  lwa  r17, [r1, 12]
  lwa  r18, [r1, 16]
  lwa  r19, [r1, 20]
  lwa  r20, [r1, 24]
  movi r1, 0xeee
  movi r25, 0x3e00
gfx_water.row:
  lwa  r21, [r2], -4
  lda  r22, [r15], -2
  lsr  r23, r21, 10
  cmp  r23, r22
  ba   gfx_water.next
  # x and z in sixteenths of a block. Only the low five bits are
  # needed, including after adding the signed byte wave offsets.
  lsl  r22, r21, 4
  mulh r23, r22, r11
  mulh r24, r22, r12
  add  r23, r23, r9
  add  r24, r24, r10
  lsr  r23, r23, 12
  lsr  r24, r24, 12
  add  r22, r24, r8
  and  r22, r22, 31
  add  r22, r22, r7
  lba  r22, [r22]
  add  r22, r22, r23
  add  r23, r23, r8
  add  r23, r23, r8
  and  r23, r23, 31
  add  r23, r23, r7
  lba  r23, [r23]
  add  r23, r23, r24
  # u already contains the horizontal tile bit. Move v's tile bit
  # above it for either the 16x16 or the 8x8 image.
  and  r24, r23, 16
  lsl  r24, r24, 5
  cmp  r21, r13
  bge  gfx_water.mip
  and  r22, r22, 31
  lsl  r22, r22, 4
  and  r23, r23, 15
  add  r22, r22, r24
  add  r22, r22, r17
  jmp  gfx_water.sample
gfx_water.mip:
  and  r22, r22, 30
  lsl  r22, r22, 2
  and  r23, r23, 15
  lsr  r23, r23, 1
  lsr  r24, r24, 2
  add  r22, r22, r24
  add  r22, r22, r18
gfx_water.sample:
  add  r22, r22, r23
  lba  r22, [r22]
  add  r23, r4, r19
  and  r23, r23, r25
  lsl  r22, r22, 1
  add  r22, r22, r23
  add  r22, r22, r6
  lda  r22, [r22]
  and  r0, r22, 0x8000
  bnz  gfx_water.next
  lda  r23, [r14]
  and  r0, r23, 0x8000
  bz   gfx_water.blend
  lda  r23, [r16]
gfx_water.blend:
  and  r22, r22, r1
  and  r23, r23, r1
  add  r22, r22, r23
  lsr  r22, r22, 1
  sda  r22, [r14]
gfx_water.next:
  add  r14, r14, -2
  add  r16, r16, -8
  add  r4, r4, r5
  mov  r21, r19
  mov  r19, r20
  mov  r20, r21
  add  r3, r3, -1
  bnz  gfx_water.row
  pop  r25
  pop  r24
  pop  r23
  pop  r22
  pop  r21
  pop  r20
  ret
