# Which files of the game stand in front of all others and are built with -far-data, for its own
# Makefile and for the tests that link it with an init of their own.
#
# A program reads and writes its numbers with instructions that reach 1 MiB, and those numbers lie
# behind all of its code. The two together are longer than that. So what runs once a tick or less
# stands at the very front and is built with -far-data, which takes one instruction more for each
# number and reaches 2 MiB: the worlds and scenes of the story, pages and menus.
FAR_NAMES := book.c ending.c scene.c scenes.c save.c replay.c bench.c menu.c play.c main.c hud.c hands.c \
	s_menu.c s_all.c s_make.c s_pack.c s_item.c s_map.c s_hud.c s_ui.c s_hint.c s_lore.c s_will.c s_kit.c s_dawn.c s_end.c \
	s_build.c s_gate.c s_grave.c s_wander.c s_check.c life.c thing.c realm.c worlds.c
FAR_WILD := w_*.c s_guard*.c
