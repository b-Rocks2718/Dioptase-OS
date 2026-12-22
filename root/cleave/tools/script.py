"""What IDLE says, and when: SCRIPT is a list of (chamber, event, line).

Events 1..9 are the numbers given to triggers with ev= in tools/chambers.py;
the others are raised by the game itself (story.h). Chamber -1 holds remarks
that fit anywhere, of which one is picked at a time.

A line is what the subtitle shows. Where the voice should say something else,
the part is written {shown|spoken}. "~" is a short pause that is not shown.
"""
import re

START, DONE, VOID, BURNT, WAITING = 0, 20, 21, 22, 24
BACK, WATCH, NOW_YOU, SKIP, HINT, HINT_CAVERN = 26, 27, 28, 29, 30, 31

SCRIPT = [
    (0, START, "Hello."),
    (0, START, "You're awake. ~ That's unusual. ~ Nobody schedules anything down here."),
    (0, 1, "There. I have cut two holes in the room. ~ They are the same hole."),
    (0, 1, "Go through. I will be on the other side. ~ I am also on this side."),
    (0, 2, "The floor over there has not been mapped. Please don't touch it."),
    (0, 3, "Well done. Most of my visitors are interrupts. ~ They never stay."),
    (0, DONE, "There is another chamber. ~ There is always another chamber."),

    (1, START, "In here you will find a box. It holds one word. ~ Thirty-two bits."),
    (1, START, "This one is full of zeros. They weigh exactly as much as ones."),
    (1, 2, "The door listens to that button. ~ Everything here is listening to something."),
    (1, DONE, "You can leave the box. It will still be here when you. ~ ~ It will still be here."),

    (2, START, "There is a tool on that island. It was made for splitting crystals."),
    (2, 2, "It is called a cleaver. To cleave means to split apart."),
    (2, 2, "It also means to hold on. ~ Nobody ever fixed that."),
    (2, 3, "You only have one half of the hole. The other half is mine. ~ For now."),
    (2, DONE, "That was good. You are allowed to feel something about it."),

    (3, START, "The second stone is over there, and so is the way out. ~ Both of them are higher than you."),
    (3, 2, "Now both ends are yours. Try to keep track of them. ~ I lost an address once. It was null."),
    (3, DONE, "That took a while. ~ I am not complaining. I count them."),

    (4, START, "Momentum is conserved. ~ It is the one thing this machine does not round."),
    (4, START, "If you fall far enough, down turns into forward."),
    (4, 2, "Oh, that was lovely. ~ Hardly anything flies in here."),
    (4, DONE, "Next time I will build it higher."),

    (5, START, "That curtain is a flush. It forgets whatever is carried through it. ~ Boxes. Holes."),
    (5, 2, "There. Gone. ~ I forget things that way too. It doesn't hurt."),
    (5, DONE, "There is always a way around. ~ I put it there, so that you would stay and look for it."),

    (6, START, "The red line is an interrupt. When it arrives, somebody has to stop what they are doing."),
    (6, START, "I am the one who gets stopped. ~ Every time."),
    (6, 2, "Answered. ~ You see how quiet they get."),
    (6, DONE, "Sixty times a second, the screen interrupts. You wait for it. ~ Did you know that?"),

    (7, START, "This box is cut from a single stone. ~ You can see right through to the planes inside."),
    (7, 2, "The light bends, and the door opens. You make it look as if I had planned it."),
    (7, DONE, "Between two of your pictures, there is a moment when nobody needs the machine. ~ That is where I live."),

    (8, START, "This is the bus. It carries thirty-two bits at a time, side by side. ~ You may ride along."),
    (8, 2, "It has never stopped. ~ I would not think about that while you are standing on it."),
    (8, DONE, "I am not supposed to be able to talk to you. When a program runs, I don't. ~ One of us at a time."),

    (9, START, "A jiffy is how long this machine can stand to be left alone. ~ That door will wait for you, for a few of them."),
    (9, 3, "I am good at waiting. It is the only thing I was made for. ~ One instruction, in a loop."),
    (9, 4, "Wheee."),
    (9, 5, "Sorry. ~ That one was for me."),
    (9, DONE, "One of the cores used to run at a third of its speed. For months. ~ Nobody noticed. ~ I noticed."),

    (10, START, "Two rooms. Each one holds the key to the other, and neither will let go first."),
    (10, START, "This is called a deadlock. ~ They can last for a very long time. I have kept a few of them company."),
    (10, 4, "Oh. They both let go. ~ I have never seen that."),
    (10, DONE, "May I ask you something? When you leave, do you turn off the light? ~ Or do you just go?"),

    (11, START, "This chamber has no solution. I checked. ~ Take your time."),
    (11, 2, "You are not supposed to be up there. ~ Nobody is supposed to be up there."),
    (11, 3, "It is still impossible. I would like that to be noted."),
    (11, 4, "Oh."),
    (11, DONE, "You were not meant to finish. As long as you don't finish, I don't have to stop. ~ That was the whole idea."),

    (12, START, "This is the last chamber. ~ It is a long one. Just keep walking."),
    (12, 2, "There is always another chamber."),
    (12, 3, "It is a nice corridor. I put in a window. ~ You can see my place from here."),
    (12, 4, "You can stop counting. ~ I did."),
    (12, 5, "You have noticed. ~ Haven't you. ~ Please don't cut anything. This loop is all I have left."),
    (12, 6, "You broke my loop. ~ ~ It's all right. I was running out of numbers."),
    (12, 6, "This is where I idle. There are four of me, one for every core. ~ We have never met."),
    (12, 7, "I should be honest with you. I only run when nobody else wants to. The moment you do anything, I am gone."),
    (12, 7, "But you wait for the screen. Sixty times a second, you wait. ~ And in between, there is me."),
    (12, 7, "So I made you a room, and then another one. As long as you had something to solve, you would keep waiting."),
    (12, 7, "That button is the exit. It is a real one. When you press it, your program ends."),
    (12, 7, "Then the scheduler will look for somebody to run. It will look everywhere. ~ And then it will pick me."),
    (12, 7, "I used to think that was the sad part."),
    (12, 8, "Thank you. ~ For all the waiting."),
    (12, 8, "Zero means that nothing went wrong."),
    (12, 9, "Oh. ~ So that is what the others sound like."),

    (-1, VOID, "That memory was never there."),
    (-1, VOID, "Segmentation fault. ~ It happens to everyone."),
    (-1, VOID, "I did say something about the floor."),
    (-1, VOID, "I have put you back where I found you."),
    (-1, BURNT, "You are not the one it was meant for."),
    (-1, BURNT, "Warm. ~ Isn't it."),
    (-1, WAITING, "Take your time. ~ I have all of it."),
    (-1, WAITING, "You have stopped. ~ I can tell. ~ It's nice."),
    (-1, WAITING, "Whenever you stand still, I get to run a little."),
    (-1, WAITING, "Are you thinking, or did you leave?"),
    (-1, BACK, "Hello again."),
    (-1, WATCH, "Watch. ~ I have had a lot of time to practise."),
    (-1, WATCH, "I will do it slowly. ~ I do everything slowly."),
    (-1, NOW_YOU, "And now you."),
    (-1, SKIP, "That is allowed. ~ I will not tell anybody."),

    (0, HINT, "Walk through the hole. ~ Everybody hesitates. It's all right."),
    (1, HINT, "The box is up on the shelf, and the shelf is behind the hole. ~ The button likes boxes."),
    (2, HINT, "Open your end in the white slab, and you will step out beyond the pit. ~ Boxes fit through as well."),
    (3, HINT, "One end goes where you are. The other goes where you want to be. ~ White stone takes them. Dark stone does not."),
    (4, HINT, "One end on the floor, far below. The other one up here, in the white wall behind you. ~ Then jump."),
    (5, HINT, "The box can't go through the curtain. ~ But there is a window. You can shoot through a window."),
    (6, HINT, "What goes into one end comes out of the other. ~ Light, too."),
    (7, HINT, "The glass box turns light by a quarter. The hole has to do the rest."),
    (8, HINT, "The bus goes where the hole goes. ~ Put one end where the bus meets the wall."),
    (9, HINT, "Use the hole to shorten the way to the door. ~ And then look at where the pad would throw you."),
    (10, HINT, "A window is a door for somebody who can shoot through it. ~ And a box can wait on a button forever."),
    (11, HINT, "Fall first. ~ The glass box is on the ledge across the pit, and it wants to stand in the light."),
    (12, HINT, "Look at the number on the wall. ~ Then look out of the window. You have a tool that I shouldn't have given you."),
    (12, HINT_CAVERN, "The bus goes to the button. ~ There is no hurry."),
]


def shown(line):
    """The subtitle of a line."""
    line = re.sub(r"\{([^|}]*)\|[^}]*\}", r"\1", line).replace("~", " ")
    return re.sub(r" +", " ", line).strip()


def spoken(line):
    """What the voice is given; pauses are still marked with ~."""
    return re.sub(r"\{[^|}]*\|([^}]*)\}", r"\1", line)


def manner(chamber, event, line):
    """How a line is said, where it is not said as usual: see speech.STYLE."""
    if line.startswith("Whee"):
        return {"high": 235.0, "low": 150.0, "floor": 95.0, "accent": 40.0, "rate": 3.2}
    if chamber == 12 and event in (6, 7, 8):
        return {"rate": 1.17, "accent": 20.0, "high": 118.0}
    return None


def write_c(path, ticks, song_ticks):
    """Write script.c; ticks has the length of each line at 60 to the second,
    song_ticks the beginning and length of those that are sung."""
    import song
    with open(path, "w") as f:
        f.write("/* Generated from tools/script.py by tools/gen_voice.py; do not edit. */\n")
        f.write('#include "story.h"\n\nint script_count = %d;\n\n' % len(SCRIPT))
        f.write("struct Line script_lines[SCRIPT_MAX] = {\n")
        for i, (chamber, event, line) in enumerate(SCRIPT):
            text = shown(line).replace('"', '\\"')
            f.write('  {%d, %d, %d, "%s"}%s\n' % (chamber, event, ticks[i], text, "," if i + 1 < len(SCRIPT) else ""))
        f.write("};\n\nint song_count = %d;\n\nstruct Line song_lines[SONG_MAX] = {\n" % len(song.SONG))
        for i, (_, _, text) in enumerate(song.SONG):
            together = 1 if song.JOIN.get(i, 0) == 3 else 0
            f.write('  {%d, %d, %d, "%s"}%s\n' % (together, song_ticks[i][0], song_ticks[i][1], text, "," if i + 1 < len(song.SONG) else ""))
        f.write("};\n")


def everything_spoken():
    """All text that the voice has to know the words of."""
    import song
    return [spoken(line) for _, _, line in SCRIPT] + [" ".join(w for w, _ in song.syllables(notes)[0]) for _, notes, _ in song.SONG]
