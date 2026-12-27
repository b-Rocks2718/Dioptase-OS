# Painting OVERDRIVE 2

From the game directory, use Python with NumPy and Pillow. The tool always
publishes the binary, C identifiers and ordered JSON catalogue together.
Pass an explicit output path for a sheet. Each row shows two repeats in
each direction at full exposure, in lamplight and in cool low light.

```sh
python tools/pictures.py --sheet "$OUT/road.png" asphalt_lane wet_lane rail
python -m unittest discover -s tools/pictures -t tools -v
```

The game looks up region materials by name. Append new painting generators to
`GROUPS` in `tools/pictures.py` to preserve the C indices as well.
Each painting supplies linear RGB bytes, a least light per texel and a
mask where true means the background shows through. The palette has
five bits per colour channel. Light fields are combined with the sampled
light by bitwise OR in the face renderer. Level 16 is nominal full
exposure, 12 suits road paint and 20 or 24 suits neon. Always inspect the
result in the game, especially where coloured lamps can change the hue.

## Material sizes

Every page set listed here has a 128 × 128 original and 64, 32 and 16
pixel copies. U increases to the right, V down. The car travels towards
decreasing V. Sizes below are metres of geometry per repeat.

| Pictures | Mapping |
| --- | --- |
| `asphalt`, `wet`, `concrete`, `snow`, `causeway`, `ring` | Append `_lane` for a two-metre dash at the right edge, `_edge` for a solid right stripe or `_plain` for unmarked paving. Each covers 4 × 4. Append `_far` for three lanes over 12 × 16, with both outer lines. Use FACE_ROAD on driving surfaces, plus FACE_WET where lights reflect. |
| `gravel`, `cobbles`, `steel_deck`, `wood_deck`, `ice`, `tram_rail` | 4 × 4. Gravel also has the four road family suffixes, all unmarked. |
| `road_marks_arrow`, `road_marks_left`, `road_marks_right`, `road_marks_7`, `road_marks_crossing`, `start_line`, `stop_line` | 4 × 4 over the paving with FACE_CLEAR. Repeat across lanes for wide lines and crossings. |
| `kerb`, `verge` | 1 × 1 and 4 × 4 respectively. |
| `rail`, `post`, `lamp_post` | 4 along U, V rows 0–63 cover the steel band. Lower half open. Posts use 32 texels per metre starting at the top left. |
| `wall_low`, `fence_mesh`, `chevron`, `barrier_board` | 4 × 4 wall, 2 × 2 mesh with FACE_CLEAR, whole boards at about 2 × 2 and 4 × 2.3. Mirror U for a left chevron. |
| `rock`, `rock_wet`, `grass`, `grass_dry`, `sand` | 12 × 12 terrain. Keep strata horizontal on exposed cliff faces. |
| `sea`, `foam`, `river` | 16 × 16. Use FACE_CLEAR on foam. |
| `cypress`, `pine`, `agave`, `bush` | Whole crossed cutouts with FACE_CLEAR and FACE_BOTH. Try 3 × 11, 6 × 7, 2 × 1.5 and 3 × 2 respectively. |
| `wall_white`, `roof_tile`, `shutter_shop`, `awning` | 4 × 4. A whole shop shutter or awning can be stretched over a single bay. |
| `windows` | 4 × 3 per full 128 × 128 repeat, two shuttered windows per storey. Use FACE_WINDOWS. |
| `concrete`, `tunnel_wall`, `tunnel_roof`, `pillar`, `barrier_concrete`, `under_deck` | 4 × 4. Tunnel stripes and girders run along V. Fit the barrier across U. |
| `block_a` through `block_f`, `block_roof` | 16 × 12 walls with FACE_WINDOWS. Repeat roof panels at 4 × 4. |
| `shop_a` through `shop_d` | 8 × 4 street fronts. Check the order of the corners so the lettering reads from the road. |
| `sign_a` through `sign_f`, `sign_g` through `sign_l` | Whole cutouts with FACE_CLEAR. Wide signs about 9 × 5, tall blades 5 × 10. Give a nearby lamp the same colour to catch the wet road. |
| `billboard_a` through `billboard_d` | 16 × 8 printed boards. Supply lighting on the wall. |
| `ring_sea_0` through `ring_sea_7`, `ring_city_0` through `ring_city_7` | Horizon IDs 0 and 1. Each layer is 1024 × 64. U starts east and turns through north, west and south. Rows 0–63 are the far layer, 64–127 near. Both end at sea level. |
| `station_sign`, `station_edge`, `station_roof`, `station_window` | VYLO. Mast sign 5 × 10, canopy band 4 × 1, underside 4 × 4, shop bay 4 × 3. Append `_off` to each of these four for an unlit copy. |
| `station_wall`, `station_floor` | 4 × 3 wall, 4 × 4 pavement. Use FACE_WET on the pavement. |
| `board_coast`, `board_city`, `board_harbour`, `board_flats`, `board_pass`, `board_tide`, `board_ring` | Blue through routes A1–A7 in region order. One face per board at 8 × 4. |
| `board_lighthouse`, `board_port`, `board_viaduct`, `board_village`, `board_left`, `board_right` | Brown sight panels B1–B4 at 8 × 4. Add a 4 × 4 blue arrow panel beside any through route. |
| `paint_gate`, `paint_closed_2` through `paint_closed_4`, `paint_hello` | Single boards 4 × 2.3. The first closure notice is `barrier_board`. |
| `paint_seven_arrow`, `paint_seven_arrow_left` | 1.6 × 1.1. Face the driver with the matching arrow. |
| `screen_white`, `speaker_post` | Whole cinema screen, around 16 × 9. Post cutout 0.5 × 1.4 with FACE_CLEAR and FACE_BOTH. |
| `garage_door`, `garage_wall`, `hedge`, `gate_wood` | 4 × 3 door or workshop bay. Use FACE_CLEAR on the 4 × 2 hedge and each 2 × 1.5 gate leaf. |
| `container_a` through `container_f` | One numbered side, 6 × 2.6 or 12 × 2.6. Red, green, yellow, blue, cream, plum. |
| `rust_plate`, `crane_steel`, `pipe_in`, `tank`, `hazard`, `quay`, `water_oil` | 4 × 4 plate, open crane bay (FACE_CLEAR), pipe and tank. Hazard 2 × 2, quay 8 × 8, oil 16 × 16. |
| `salt`, `salt_wet`, `plane_skin`, `pole` | 12 × 12 salt with matching UVs for wet and dry. 2 × 2 per pair of fuselage windows. 6 × 10 whole pole cutout. |
| `snow_field`, `rock_black`, `ice_wall` | 12 × 12 ground and cliff, 8 × 8 vertical ice. |
| `snow_pole`, `fir`, `hotel_wall`, `gallery` | Whole cutouts for the marker (1 × 2.5) and fir (6 × 10). Hotel 6 × 3 per floor with FACE_WINDOWS. Gallery 5 × 5 per open bay with FACE_CLEAR. |
| `mud`, `sea_floor`, `foundation`, `weed` | Ground 12 × 12, wall 4 × 4, whole weed 1.5 × 2 cutout. |
| `old_lane`, `old_plain`, `old_edge`, `old_far` | Match the asphalt family above. Use FACE_OLD on the luminous faces that switch with the lamps. |
| `old_rail`, `old_sign`, `old_chevron`, `old_lamp` | Use the kit's `rail` mapping with V from 0 to 64. The exit is 8 × 4, chevron 2 × 2 and lamp cutout 2 × 5. |
| `stand_seats`, `board_ads_a` through `board_ads_d`, `pit_wall`, `scoreboard` | 6 × 4 seating block. Four 8 × 3 period adverts, 4 × 1.5 pit barrier and one 12 × 6 scoreboard. |
| `old_crowd`, `old_arch`, `old_start`, `ring_flag` | Cheering spectators 8 × 4, neon across 4 × 1, five start lamps 12 × 3. Use OLD on all three. The faded chequered flag is a 3 × 2 cutout. |
| `city_below`, `quay_lamp`, `liner_ports` | Fully luminous 256 × 256 street grid with enhanced junctions on smaller levels. The 3.5 × 7.4 lamp cutout has its post on the right. One 24 × 3 repeat has eight cabin lights. |
| `milky_0` through `milky_3` | Four contiguous luminous cutouts, 512 × 128 total. East to north, elevation 48° at the top and 5° at the bottom. |
| `ring_harbour`, `ring_flats`, `ring_peaks`, `ring_tide`, `ring_ring` | Horizon IDs 2 through 6. Append `_0` through `_7` to each, using the same two layers as sea and city. |

### Sign placement

At the normal 170 pixel focal length, a head-on 8 × 4 board covers only
14 × 7 pixels at 100 m. Use the separate direction arrows for advance
warning and repeat the name close to the turn. In the night viewer the
short names become clear at about 25–50 m.

Give each illuminated mast a lamp at the centre of the bulb, about a
quarter of the way down the face and 0.6 m in front. For example,
`w.lamp(point, (255,175,68), .83, 0, 10, 4)` gives a bright point even
at 600 m on a clear straight. At that distance the sign itself covers
only one or two columns and haze obscures its paint. Switch off the lamp
together with the four luminous faces.

## Flat artwork

Build the DICN directory and C identifiers with the same Python environment.
The optional overlay inputs are 320 × 236 PNGs saved by the host viewer at zoom 1.

```sh
python tools/icons.py --sheet "$OUT/icons.png" --overlay "$OUT/coast.png" "$OUT/city.png" "$OUT/overlay.png"
```

The complete list of IDs and pixel sizes is generated in `icons.h`. Use
the names below with the `ICON_` prefix. Coordinates are top left except
for the centred marks on the map. The seven region suffixes in game order
are COAST, CITY, HARBOUR, FLATS, PASS, TIDE and RING.

| Names | Size and placement |
| --- | --- |
| `TITLE`, `MADE_BY`, `WORDS_END` | 240 × 78, 150 × 9, 91 × 9. Centre the first two independently. The third is separate and does not appear on the title. |
| `PLACE_` + region | 35 high, widths 148, 124, 181, 147, 131, 220 and 181. Centre at y = 28. |
| `LED`, `HAND`, `MENU` | Add printable ASCII code minus 32, or use the numeric suffix directly (`LED_65`). Radio 6 × 9, pen 9 high, menu 11 high. Advance by icon width. The white menu letters take a colour in the flat command. |
| `RADIO`, `RADIO_LEFT`, `RADIO_MIDDLE`, `RADIO_RIGHT` | Complete 300 × 14 strip or 6 × 14 pieces. For the full strip, place the speaker at (8,3) and up to 45 letters starting at (20,2). |
| `VOICE_` + LOU, ODETTE, BRAM, INES, TWINS, VEIT, SAL, SEVEN, KIT, NELL, RADIO, BELL | 8 × 8, in that order. |
| `LAMP_OFF`, `LAMP_ON`, `LAMP_RUN`, `LAMP_BLUE`, `LAMP_GOLD`, `LAMP_VIOLET`, `DIGIT_0` through `DIGIT_9` | Six states of one 5 × 5 lamp. Place twelve using offsets in `icons.h`. Numerals 9 × 13 at (18,18), (29,18), (40,18) within the 60 × 44 dial. |
| `PACE_LEFT_1` through `PACE_LEFT_6`, `PACE_RIGHT_1` through `PACE_RIGHT_6` | 24 × 18. Tightest to gentlest. |
| `PACE_` + TIGHTENS, OPENS, LONG, CREST, JUMP, DONT_CUT, CAUTION, BRIDGE, TUNNEL, ICE | 24 × 18 supplementary notes. |
| `KEY_` + W, A, S, D, UP, LEFT, DOWN, RIGHT, SPACE, SHIFT, Q, E, F, R, M, Z, C, P | Add `_DOWN` to the key name for the pressed state. 13 × 12 or 36 × 12 for SPACE and SHIFT. |
| `MENU_MARK_ON`, `MENU_MARK_OFF`, `MIRROR` | 14 × 11 pointers, 112 × 30 frame with a clear 104 × 22 centre at (4,4). |
| `MAP_PAPER`, `MAP_COFFEE`, `MAP_CLIP`, `MAP_NAME_` + region | 320 × 236 paper, 54 × 51 stain, 12 × 27 clip. Region names are 9 high, widths 34, 27, 48, 34, 27, 83 and 55. |
| `MAP_` + STATION, STATION_OFF, FILM, CASSETTE, PAINT, LAMP, VALVE, POSTCARD, GATE_MESH, GATE_STEEL, GATE_WATER, GATE_GAP, GATE_LAMP, CROSS | Centred 15 × 15 marks. |
| `MAP_RIVAL_` + ODETTE, BRAM, INES, TWINS, VEIT, SAL, SEVEN | Centred 15 × 15, in voice order. |
| `MAP_ARROW_0` through `MAP_ARROW_15` | Centred 19 × 19, clockwise from up. |
| `CASSETTE`, `LABEL_` + cassette music name | 64 × 40 shell. Place the 56 × 14 label at (4,3). Use `ICON_LABEL_COAST + music - 1` for the fourteen cassette numbers in `audio.h`. |
| `POSTCARD_` + region, `POSTCARD_VILLAGE`, `POSTCARD_BACK` | 128 × 84. On the back use x = 5 to 61 for a note and x = 72 to 119 for the address, starting at y = 30. |
