# DELVE 2 surface guide

From the game directory run `python tools/pictures.py --sheet proof.png rock_brown brick_old`
with NumPy and Pillow. Omit names to proof everything, omit the sheet to rebuild
the asset alone. Run `python tools/pictures/check.py` for an independent readback.
Run `python -m unittest discover -s tools` to check exposure and gesture order too.
The sheet simulates neutral, amber and cool light and a perspective corner.
The room is a lighting study using the tone curve and dither thresholds of
draw_tables with black ambient darkness. In play a region can tint this darkness.
Each palette word has three copies of a five-bit light floor at shifts 6, 16 and 26.
Neutral light is 16 of 31, superseding the original four-bit scale.
The span loop combines this field by bitwise OR, so a floor of 16 can turn
a sampled 8 into 24. The proof mirrors that operation.

Use names in region sources. The ordered keys of `table.json` give permanent IDs
from zero. Each record has `size` in texels and `mean` as three linear RGB bytes excluding holes.
The black field, additive light ray and night panorama deliberately fall below
the ordinary 0.35 to 0.60 brightness range.
New groups go at the end of GROUPS. At default scale a tile
covers two metres square except for 64-square decals which cover one metre.
U points right, V down. Most walls repeat, framed pictures need one UV span.

## Workings

Alternate whole runs of rock_brown, rock_brown_2 and rock_brown_3. End the
diagonal rock_vein at a fault, with a crystal cluster. Keep brick_old, brick_old_2
and brick_old_3 for cut galleries, brick_moss near water. Frame with timber
(grain along V), cap with log_end. Use planks on platforms, slate_floor in dry
rooms, gravel in cuts. Rails on rail_floor run along V with centres at U = 32
and 96. Use iron_plate for riveted panels, iron_rust for neglected machinery.

## Halls

Use lime_big, lime_big_2 and lime_big_3 for great walls, lime_small for partitions,
lime_worn near water and plaster_old in living quarters. Each 32-texel row of
lime_trim is one frieze. Run column_shaft and cloth_indigo vertically. Break
floor_flags with floor_chequer or a floor_mosaic panel. Keep ceiling_star over
ceremonial spaces. Gold_leaf is a small accent. Fit book_spines and slate_shelf
in wood_dark frames with one shelf per 64 texels of V.

## Shared surfaces

Use crystal_green (light floor 24) and crystal_dark on matching cuts. Chain and
web need FACE_CLEAR, optionally FACE_BOTH. Cut a 32-texel strip from chain, one
link pair every 32 along V. Stretch web once across an opening. Ice and glass
are solid unless the face requests transparency. Place lava_crust, soot and
rust around kilns. Light_ray uses FACE_ADD, wide axis U, strongest at V zero.
Black is opaque, including in the smallest copy.

## House

Run wainscot below paper_rose or paper_rose_2. Match chalk_door to paper_rose
with identical origin. Use a single UV span on door_leaf. Paper_stripe pairs
with boards_painted and ceiling_plaster. Boards run along V. Keep carpet and
curtain together in formal rooms and tile_kitchen in service rooms.

## Painted panels

Place mural_01 through mural_09 separately, one complete UV span each.
For mural_10_1 through mural_10_6 use a rectangle three spans wide by two high,
1–3 across the top, 4–6 across the bottom. Keep the seams aligned. Frame these
works with lime_trim or plain lime_big, with a warm light a little off centre.

## Chalk panels

Chalk_01 through chalk_12 use the same origin and ground as rock_rough. Place
one full tile near the floor. The number corresponds to the painted panel
where one exists. Keep the two series in different rooms.

## Marks and notices

The 64-square decals sign_NAME and chalk_sign_NAME both need FACE_CLEAR.
Map once, with the origin at top left. The eight names in stroke order are
light, push, open, fire, wake, rise, after and hello. See PATHS in marks.py
for centre lines in texels and the first point of each dot. The spiral ends
inside its first corner. Board_1 to board_4 are the four complete notices in
brief order. Face each square toward the reader.

## Sea

Run the long ridges of wave_stone along U. Edge sand_marble with shell.
Use coral_paper on crossed, upright FACE_CLEAR | FACE_BOTH pieces with roots
at V = 127. Hull_planks run horizontally. Give water FACE_WATER for movement
and transparency. Lighthouse_white is chipped limewash for the tower.

## Wood

Wrap bark_sleeve around vertical trunks. Skin_wood fits smoother parts and
root has twisting grain along V. Lay moss_violet in small banks on ground_silver.
Slate_leaf needs FACE_CLEAR | FACE_BOTH and one span per leaf, tip up.
Ceiling_painted takes broad uninterrupted faces. Sun_shell has flecks of light.

Use tree_crown and wood_mist with CLEAR and BOTH. Wood_distance wraps the
valley walls at eight by six texels per metre. Silver_litter is the finer
leaf pattern for the same scale underfoot. Wood_moon spans the 34 by 13 m
backdrop above the gate. Shell_lit has a minimum light along its cracks.
Wood_leaves and pond_lilies use a single horizontal CLEAR span each.

## Rough stone and cloth

Rock_rough matches the drawings. Rock_chalk wraps on all sides. Avoid placing
a single bright spot directly on its white marks. Blanket repeats every metre,
coat is a dark twill with fine diagonal grain.

## Town and hill

Use wall_town below roof_slate, window_warm inside a timber frame with two by
two lights in a full span. Break cobble with grass_night. Sky_rain, sky_rain_2
and sky_rain_3 in that order make one turn of 384 texels. The top is V zero.
The last right edge joins the first left edge. The horizon crosses about V = 78.

## Further friezes and door leaves

Lime_trim_2 (kneeling figures) and lime_trim_3 (eyes and waves) have the same
32-texel repeat along V as lime_trim. Use one full UV span on door_mine,
door_order, door_seal or door_leaf. The last is the House door. Gate_iron
repeats every two metres. Use FACE_CLEAR for the gaps and FACE_BOTH if the
same face is visible from both sides.

## Chapel

Rose_window is pierced, use FACE_CLEAR | FACE_GLOW. Gallery_lace repeats across
the bay. Votive_row is a single bank of eight candles per repeat. Both, and the
tall choir_cloth, need FACE_CLEAR | FACE_BOTH. Flues run along V. Table_places
shows two settings facing one another along V.
Hour_dial has a clear surround and an empty centre for one sign.
Reply_slate needs FACE_CLEAR at its suspension rings. Votive_cold is the unlit twin of votive_row.

## More doors, and a railing

Door_red, door_green, door_plank and door_cream are full-span leaves like
door_leaf, the red one for the front of the House. Balusters needs FACE_CLEAR
and usually FACE_BOTH: one span is as high as the railing (rail and foot are in
the picture), three posts wide. Window_nothing shines a little by itself, one
span to a window.
Window_sea and window_dark (windows.py) have the lattice of window_warm: the first
shines blue-green, the second is the same glass with nobody at home, without FACE_GLOW.

## The turning hall and the landing

Blue_slate takes the light from the gallery separately from the cold roof.
Use one full span and FACE_CLEAR for each high_heading and for ore_dust.
Load_band holds two brass panels, each half a span wide.

Rose_shadow includes the skirting, spindle shadows and cornice. Fit one
span vertically from ceiling to floor. Run star_quilt over the ledges under
one high_bed cut-out. Sleepy_moon sits low enough in the round window to
clear the cross from the height of the player's eyes.
