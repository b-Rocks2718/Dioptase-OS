# What nearly every row of pixels and every face looks up, on three pages side
# by side. Scattered over the program these tables and words took ten of a
# core's 16 translations, and a missing translation costs as much as some 145
# instructions. Every drawing process has its own copy, and no other process
# reads it. span.h, draw.h and road.h declare the words, span.c the tables; for
# the development machine span.c and road.c define them. All this is in .data
# although it begins as zeros, because .bss does not begin on a page.
  .data
  .align 4096
  .global span_shade
span_shade:                         # unsigned char[4096], 32 lights x 32 inks x 4 dither phases
  .space 4096
  .global span_fog
span_fog:                           # unsigned char[4096], step of haze by nearness
  .space 4096
  .global g_pic
g_pic:
  .space 4
  .global g_deep
g_deep:
  .space 4
  .global top_row
top_row:
  .space 4
  .global end_row
end_row:
  .space 4
  .global drawing
drawing:
  .space 4
  .global draw_reference
draw_reference:
  .space 4
  .global band_materials
band_materials:
  .space 4
  .global g_effort
g_effort:
  .space 4
  .global lamp_level
lamp_level:
  .space 4
  .global snow_limit
snow_limit:
  .space 4
  .global light_count
light_count:
  .space 4
  .global g_count
g_count:                            # struct DrawCount, seven words
  .space 28
  .global g_region
g_region:                           # struct Region, twelve words
  .space 48
  .global span_tables
span_tables:                        # struct LineTables, four words
  .space 16
  .global span_pairs
span_pairs:                         # unsigned[1056], only its last row reaches a fourth page
  .space 4224
