"""What can be asked for in the pause list of the six bridges: three hints for each
chamber, from "where to look" to "nearly told". Two speak in every pair, those
whose rules meet there, and they are not used to taking turns: the first and the
last hint are of one, the second of the other. WHEN: a few lines for moments, by
"enter" (the first time) or the number of a mark: b1 11 somebody stands on the
ceiling, b2 10 on the plate behind the slot, b4 10 on the far ledge, b5 10 on the
mat, b6 10 on the landing. They go on with what is said in the rooms before and
after (bridge_words.py). No line is longer than 115 letters. The lead edits these."""

SAY = [
    # ---- YIELD and SPIN: size, and one's own down
    ("b1_both", "hint1", "SPIN", "Out of a ceiling you come down! Boring! Out of a floor you go up! And you stay up! Up there!"),
    ("b1_both", "hint2", "YIELD", "The mat up there is for something large. It grows on the way. But then somebody has to carry it across."),
    ("b1_both", "hint3", "SPIN", "Go along with it! What the hole does to one, it does to both! And there's white stone up there to come home by!"),

    ("b2_letterbox", "hint1", "SPIN", "That mat is on my wall! On the wall! Stand on it! Oh. You are too small for it. Come back when you are big!"),
    ("b2_letterbox", "hint2", "YIELD", "It is only a low door for people who stand up. Somebody very tall could lie down. Nobody would mind."),
    ("b2_letterbox", "hint3", "SPIN", "Whoever comes out of a floor has their head where you looked when you cut it. So turn your back to my wall! Now!"),

    # ---- SPIN and HALT: one's own down, and still light
    ("b3_level", "hint1", "SPIN", "That isn't a pit! It's a drop! That way, not that way! And then the light has you. And then it doesn't!"),
    ("b3_level", "hint2", "HALT", "A light like that keeps the first thing that comes. It does not have to be you."),
    ("b3_level", "hint3", "SPIN", "Drop the box first! Then drop yourself! If it hangs there and you fall on it, it's a floor!"),

    ("b4_kept", "hint1", "HALT", "One button. It gives the hall to my light, or to the plumb. You may need us both."),
    ("b4_kept", "hint2", "SPIN", "Without the plumb this whole tunnel is a fall! And when the light has you, you still have all of it! All of it!"),
    ("b4_kept", "hint3", "HALT", "I keep your fall for you, and your hands are free. There is a button out there that nobody can walk to."),

    # ---- HALT and YIELD: still light, and size
    ("b5_under", "hint1", "YIELD", "The mat is for a very large guest. The door is for a small one. I never know which of the two to be."),
    ("b5_under", "hint2", "HALT", "What my light holds stays as it is. Also a mat that somebody has stood on."),
    ("b5_under", "hint3", "YIELD", "The light leaves by your hole. Cut it opposite the mat. And then do go home the same way. There is room beside it."),

    ("b6_round", "hint1", "HALT", "Each fall leaves half of you. After each one I have you, as long as you like."),
    ("b6_round", "hint2", "YIELD", "The little door is up on the landing. You will be small enough for it very soon. Only not up there."),
    ("b6_round", "hint3", "HALT", "I hold you. Your hands are free. The next fall need not end where the last one did."),
]

WHEN = [
    ("b1_both", "enter", "SPIN", "Is it coming? ~ Is it coming over? ~ What does it look like?"),
    ("b1_both", 11, "YIELD", "It's quite large. ~ And it stands on the ceiling. ~ With luggage."),
    ("b2_letterbox", "enter", "YIELD", "I wrote to it once. ~ I never sent it. ~ It might have had to answer."),
    ("b2_letterbox", 10, "SPIN", "Somebody lay down! ~ In my kitchen! ~ To be let in! ~ How polite is that?"),

    ("b3_level", "enter", "SPIN", "It said no! ~ Did you hear? ~ It isn't asleep! ~ It said no!"),
    ("b4_kept", "enter", "HALT", "I heard ~ somebody running."),
    ("b4_kept", 10, "SPIN", "It let go of you! ~ It never lets go! ~ What did you say to it?"),

    ("b5_under", "enter", "HALT", "going to say ~ something."),
    ("b5_under", 10, "YIELD", "Somebody large? ~ Here? ~ Oh, do keep the place. ~ I'll stand."),
    ("b6_round", "enter", "YIELD", "It hasn't finished its sentence. ~ I don't mind. ~ It's a lovely beginning."),
    ("b6_round", 10, "HALT", "Half. ~ And half again. ~ And still ~ you."),
]
