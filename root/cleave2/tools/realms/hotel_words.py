"""What YIELD says in the hotel. SAY: three hints for each chamber, from "where to
look" to "nearly told", for the pause list; WHEN: a few lines for moments, by
"enter" (the first time) or the number of an event the region raises. YIELD
whispers, apologises, is delighted by whatever others do, and has never once begun
anything of its own. The lead edits these. No line is longer than 115 letters: the
subtitle has two rows of 60, and the name is in the first."""

SAY = [
    ("h1_do_drop_in", "hint1", "YIELD", "The hole in the floor and the one in the ceiling are a pair. They aren't quite the same size. Sorry."),
    ("h1_do_drop_in", "hint2", "YIELD", "Each time you fall through you're half as large. I did mean to have that looked at."),
    ("h1_do_drop_in", "hint3", "YIELD", "In the end you're too small for it, and it holds you. There's a little door in the wall. After you."),

    ("h2_after_you", "hint1", "YIELD", "There's a hatch for the cat. And two white panels that never agreed on a size."),
    ("h2_after_you", "hint2", "YIELD", "Whoever goes in at the large one comes out of the small one. One has to be small for that. So one is."),
    ("h2_after_you", "hint3", "YIELD", "In at the large, out at the small, and through the hatch. Behind it, the same, the other way round."),

    ("h3_excess_baggage", "hint1", "YIELD", "That mat is for larger guests. I'm so sorry. It has never noticed me either."),
    ("h3_excess_baggage", "hint2", "YIELD", "In by the small panel, out by the large. Then it notices you. The door stays the size it is, though."),
    ("h3_excess_baggage", "hint3", "YIELD", "A suitcase grows with whoever carries it. Leave it there, large, and be yourself again when you go."),

    ("h4_long_hall", "hint1", "YIELD", "The bell rings for six seconds, and the hall is so long. I usually wait for the next one."),
    ("h4_long_hall", "hint2", "YIELD", "It's only long for somebody your size. It's half as long for somebody twice as large."),
    ("h4_long_hall", "hint3", "YIELD", "Be large first, and ring then. The door at the far end makes you small again. It's very discreet."),

    ("h5_stairwell", "hint1", "YIELD", "The stair stops half way. I think they ran out of stair. But one can always fall."),
    ("h5_stairwell", "hint2", "YIELD", "You fly out of one hole as high as you fell into the other. Higher, if you come out larger."),
    ("h5_stairwell", "hint3", "YIELD", "One end in the small tiles below the board, one in the large ones. Then lean towards the gallery."),

    ("h6_winter_garden", "hint1", "YIELD", "One can't get over the glass. But one needn't. It's enough to see over it."),
    ("h6_winter_garden", "hint2", "YIELD", "Somebody large, on the tub, would see the panel by the door. And a trellis stops nobody's shot."),
    ("h6_winter_garden", "hint3", "YIELD", "From up there, move the small end into the glass house. Then go and be small again, as always."),

    ("h7_under_glass", "hint1", "YIELD", "The mirror leads into the case. It won't let you in. It isn't rude. It can't make you that small."),
    ("h7_under_glass", "hint2", "YIELD", "It makes an eighth of everybody, and we don't have eighths. We have quarters. A quarter of you, I mean."),
    ("h7_under_glass", "hint3", "YIELD", "Be a giant first. Then you fit, and can fetch the trunk. It will have grown when you're back."),

    ("h8_high_gallery", "hint1", "YIELD", "Nothing here makes you larger than you are. But you could be smaller when you start."),
    ("h8_high_gallery", "hint2", "YIELD", "Whoever falls as a half and comes out whole flies twice as high as they fell."),
    ("h8_high_gallery", "hint3", "YIELD", "Come up by the mouse door on the landing. Then one end below the edge, one below the gallery, and step off."),

    ("h9_long_way_round", "hint1", "YIELD", "You've been here before, haven't you? There was one more panel then. I lent it to somebody. Sorry."),
    ("h9_long_way_round", "hint2", "YIELD", "Through the wall you only ever arrive as a half. On foot you stay what you are."),
    ("h9_long_way_round", "hint3", "YIELD", "Go over by the large panel, and walk back through the hatch. Now you fit into the mouse door. Go again."),

    ("h_last", "hint1", "YIELD", "I'm only next door. The mats are for guests who have the size of the room, I'm afraid."),
    ("h_last", "hint2", "YIELD", "A door needn't let you through. It's enough if it lets a shot through. And once may be once too few."),
    ("h_last", "hint3", "YIELD", "The shutter of the last room leaves a gap, for a quarter of a guest. One may shrink twice, if the second hole is behind the open door."),
    # Once there is no further room (12).
    ("h_last", 112, "YIELD", "In the last room I can't go first. I did try. Perhaps if nobody was in a hurry. There is a seat."),

    ("h10_i_insist", "hint1", "YIELD", "It opens for somebody large, and is too small for them. I'm sorry. I laughed, the first time."),
    ("h10_i_insist", "hint2", "YIELD", "You don't fit, but your hand does. And the suitcase is small, if you leave it out here."),
    ("h10_i_insist", "hint3", "YIELD", "Stand on the large mat and put it through, on the small one. You hold the door for it, then it for you."),

    ("h11_without_a_stair", "hint1", "YIELD", "There's nothing to climb. But there's white stone overhead, and one can fall out of a ceiling."),
    ("h11_without_a_stair", "hint2", "YIELD", "Step into the floor below it. For a moment you're small, and high up, and have a hand free."),
    ("h11_without_a_stair", "hint3", "YIELD", "While you fall, cut the greatest tiles, and leave the floor as it is. You go in as a half and come out whole."),

    ("h12_luggage_first", "hint1", "YIELD", "The lift goes when somebody stands on the mat. I've watched it leave without me so often."),
    ("h12_luggage_first", "hint2", "YIELD", "The suitcase could stand there for you. But then somebody has to send it, from beside the lift."),
    ("h12_luggage_first", "hint3", "YIELD", "Go through together, so you're both small. Then lead the mouse door to the tile above the mat, and post it."),
]

WHEN = [
    ("hotel_lobby", "enter", "YIELD", "Oh! ~ Sorry. ~ After you."),
    ("hotel_lobby", 1, "YIELD", "Please, stay. ~ You were here first."),
    ("h2_after_you", "enter", "YIELD", "You go ahead. ~ I was only about to begin something."),
    ("h4_long_hall", "enter", "YIELD", "There's a bell. ~ I never rang it. ~ Somebody might have come."),
    ("hotel_lounge", 1, "YIELD", "I always lay for two. ~ I don't mind which of them comes."),
    ("h7_under_glass", "enter", "YIELD", "That's the smallest trunk we have. ~ Somebody must have packed so carefully."),
    ("h9_long_way_round", "enter", "YIELD", "I was going to sing something today. ~ Then you came. ~ That was much nicer."),
    ("h_last", "enter", "YIELD", "Oh, no, please. ~ I'll take the next room. ~ It's smaller, but I don't need much."),
    # Whoever sits down in one of the larger lobbies and stays.
    ("h_last", 1, "YIELD", "You aren't waiting for me? ~ Nobody ever did."),
    ("h_last", 2, "YIELD", "I like it when somebody sits. ~ Then I needn't run."),
    ("h_last", 3, "YIELD", "It's nice, this. ~ Two people, and nobody in front."),
    ("h_last", 10, "YIELD", "After you. ~ I'll be just next door."),
    ("h_last", 11, "YIELD", "There's always one more room. ~ There always was."),
    ("h_last", 12, "YIELD", "Oh. ~ ~ This was the last one."),
    # When one goes to the last door, and on the seat before it.
    ("h_last", 7, "YIELD", "No, no. ~ After you."),
    ("h_last", 4, "YIELD", "After you."),
    ("h_last", 5, "YIELD", "Really. ~ I don't mind waiting. ~ I'm very good at it."),
    ("h_last", 6, "YIELD", "You too? ~ ~ Then somebody would have to ..."),
]
