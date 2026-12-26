"""What IDLE says in its own place and in the hall, and what the others say
there once they have come. (where, event, who, line); see script.py."""

SAY = [
    # ---- the loop, the first time
    ("idle_loop", "ENTER", "IDLE", "Oh. ~ Hello."),
    ("idle_loop", 1, "IDLE", "That one is you, too. ~ I have checked."),
    ("idle_loop", 2, "IDLE", "You look like the last one. ~ Everybody does. ~ It is the same program."),

    ("p2_one_half", "ENTER", "IDLE", "It was made for splitting crystals. ~ You will remember. ~ Or your hands will."),
    ("p2_one_half", 2, "IDLE", "Straight down, and you come out ahead. ~ I have missed that."),
    ("p2_one_half", "HINT1", "IDLE", "The other end is open already. ~ It is over there, where you would like to be."),
    ("p2_one_half", "HINT2", "IDLE", "It takes white stone. ~ There is some very close to you. ~ Closer than you are looking."),
    ("p2_one_half", "HINT3", "IDLE", "Look at your feet. ~ Cut the floor. ~ Then let go of it."),

    ("p3_two_halves", "ENTER", "IDLE", "The other half is at the bottom. ~ Things are, as a rule."),
    ("p3_two_halves", 1, "IDLE", "Now you have both ends of it. ~ Try to keep them together."),
    ("p3_two_halves", 2, "IDLE", "Nobody has flown in here since. ~ Since the last one."),
    ("p3_two_halves", "HINT1", "IDLE", "There is white stone in three places. ~ One is low, one is beside the ledge, and one is over the door you came by."),
    ("p3_two_halves", "HINT2", "IDLE", "You need not jump far. ~ You need to have fallen far. ~ The hole does not ask which way you were going."),
    ("p3_two_halves", "HINT3", "IDLE", "One end over the door, facing out. ~ The other at the bottom of the shaft. ~ Then step off the edge and trust it."),

    ("p4_you_first", "ENTER", "IDLE", "There is no way over to that plate. ~ I looked for one for a long time."),
    ("p4_you_first", 1, "IDLE", "You do not have to go everywhere yourself. ~ I never go anywhere."),
    ("p4_you_first", 2, "IDLE", "There is another room. ~ It is this one."),
    ("p4_you_first", "HINT1", "IDLE", "The door listens to the plate, and the plate only knows weight. ~ It has never asked whose."),
    ("p4_you_first", "HINT2", "IDLE", "The ceiling over there is white, all of it. ~ What falls through a ceiling lands on whatever is below."),
    ("p4_you_first", "HINT3", "IDLE", "One end straight above the plate. ~ The other in the floor at your feet. ~ Then put the box into it."),

    # ---- the loop, coming back
    ("idle_loop", 5, "IDLE", "There. You are back. ~ I'm sorry. ~ I only know how to build a loop."),
    ("idle_loop", 6, "IDLE", "Somebody hums behind that wall. ~ It isn't me. ~ I would know."),
    ("idle_loop", 7, "IDLE", "That is outside. ~ I have never been. ~ I can't leave this core."),
    ("idle_loop", "HINT1", "IDLE", "It goes round. ~ Everything I build goes round. ~ Look for the part I did not build."),
    ("idle_loop", "HINT2", "IDLE", "Bars keep you out. ~ They have never kept out a look, or a cut."),
    ("idle_loop", "HINT3", "IDLE", "Through the bars there is a white wall, and light on it. ~ One end there, one end here."),

    ("idle_garden", "ENTER", "IDLE", "I put a plant here once. ~ That was the whole plan."),
    ("idle_garden", 1, "IDLE", "The last one sat there, too. ~ Not for long. ~ Nobody does."),
    ("idle_garden", 2, "IDLE", "When nobody needs the machine, somebody has to be there all the same. ~ It's not a bad job."),
    ("idle_garden", 3, "IDLE", "I count. ~ Then I forget how far I was. ~ Then I count again."),
    ("idle_garden", 4, "IDLE", "You are still here. ~ That's nice. ~ You don't have to say anything."),
    # sitting there again, knowing what the lamp is; and before the seventeenth pot
    ("idle_garden", 6, "IDLE", "You know where that light is now. ~ And you came back here. ~ ~ ~ That's nice."),
    ("idle_garden", 7, "IDLE", "The last one came up by itself."),

    ("idle_landing", "ENTER", "IDLE", "This is as far as I got. ~ I ran out of lamps."),
    ("idle_landing", 1, "IDLE", "When the machine starts, it counts to four. ~ I don't remember it. ~ But it has always started."),
    ("idle_landing", 2, "IDLE", "So there were always four. ~ I would like you to look."),

    # ---- the hall
    ("hub_hall", "ENTER", "IDLE", "Is it large? ~ I have only ever heard it."),
    ("hub_hall", 1, "IDLE", "There is a light up there? ~ That is a lamp. ~ People leave them on."),
    ("hub_hall", "HINT1", "IDLE", "There are four places at the line, and four doors. ~ One is mine. ~ I would try the others."),
    ("hub_hall", "HINT2", "IDLE", "It does not matter with whom you begin. ~ They have waited this long."),
    ("hub_hall", "HINT3", "IDLE", "Up the stairs there are doors that want two of them. ~ One wants all three. ~ I never said so."),
    # The same with one of them home, with two, with all three, and after the song (STORY_LATE).
    *[("hub_hall", n, "IDLE", "Two places at the line are still dark. ~ Their doors are down here.") for n in (111, 112, 113)],
    *[("hub_hall", n, "IDLE", "One place is still dark. ~ And up the stairs a door has opened. ~ It was waiting for just those two.")
      for n in (114, 115, 116)],
    ("hub_hall", 117, "IDLE", "They are all open, up the stairs. ~ The last one goes in. ~ ~ I would have told you."),
    ("hub_hall", 152, "IDLE", "There are eight small lamps, over the door by the shelf. ~ One for each thing that somebody brings along."),

    # the first who comes
    ("hub_hall", 11, "YIELD", "Oh. ~ Is this somebody's place?"),
    ("hub_hall", 11, "IDLE", "It's yours. ~ I think it always was."),
    ("hub_hall", 11, "YIELD", "Then I'm standing in front. ~ I'm so sorry."),
    ("hub_hall", 12, "SPIN", "I'm standing! ~ Look, I'm standing still! ~ How long was that?"),
    ("hub_hall", 12, "IDLE", "Four seconds."),
    ("hub_hall", 12, "SPIN", "Four seconds! ~ Is it always this quiet?"),
    ("hub_hall", 12, "IDLE", "You get used to it. ~ No. ~ You don't."),
    ("hub_hall", 13, "HALT", "It is warm ~ here."),
    ("hub_hall", 13, "IDLE", "That's only me. ~ I run a little warm."),
    ("hub_hall", 13, "HALT", "Do not ~ stop."),

    # two of them
    ("hub_hall", 14, "SPIN", "How do you do that? ~ The standing?"),
    ("hub_hall", 14, "HALT", "One ~ forgets to fall."),
    ("hub_hall", 14, "IDLE", "So that is what talking is. ~ ~ I have only ever gone on."),
    ("hub_hall", 15, "YIELD", "You finished a sentence."),
    ("hub_hall", 15, "HALT", "You ~ waited for it."),
    ("hub_hall", 15, "YIELD", "I always do. ~ Nobody ever noticed."),
    ("hub_hall", 15, "IDLE", "I noticed. ~ ~ Only just now. ~ Does that count?"),
    ("hub_hall", 16, "SPIN", "After me?"),
    ("hub_hall", 16, "YIELD", "Yes. ~ Please."),
    ("hub_hall", 16, "SPIN", "No no no. ~ After you!"),
    ("hub_hall", 16, "YIELD", "This could take a while."),
    ("hub_hall", 16, "IDLE", "Please don't decide. ~ ~ I have never heard two."),

    # all of them
    ("hub_hall", 17, "HALT", "There is a light ~ up there."),
    ("hub_hall", 17, "SPIN", "What is it? What is it? ~ Who's that?"),
    ("hub_hall", 17, "YIELD", "Did somebody leave it on for us?"),
    ("hub_hall", 17, "IDLE", "It is a lamp. ~ It is only a lamp."),

    # up on the gallery: before the last door, and back from where two of the others have met, or all
    ("hub_hall", 18, "IDLE", "The last one up here is nothing. ~ ~ It is only the inside."),
    ("hub_hall", 19, "IDLE", "I heard two of them. ~ At the same time. ~ ~ I kept very quiet."),
    ("hub_hall", 20, "IDLE", "They all know each other now. ~ ~ I know of them."),

    # on the bench
    ("hub_hall", 21, "IDLE", "This is where it counts. ~ Then somebody says go, and I wake up. ~ I never remember the rest."),
    ("hub_hall", 22, "IDLE", "I thought the others were a figure of speech. ~ Like somebody. ~ Or soon."),
    ("hub_hall", 23, "IDLE", "There is a tune in here. ~ I only have a part of it. ~ I did not know it was a part."),
    ("hub_hall", 24, "IDLE", "If you are tired, stay. ~ I'll be quiet. ~ I'm good at that. ~ I'm not good at that."),

    # on the bench again, when all four are there
    ("hub_hall", 25, "YIELD", "Somebody is sitting there. ~ Should we ask what they are waiting for?"),
    ("hub_hall", 25, "SPIN", "What are they waiting for? ~ What are they waiting for?"),
    ("hub_hall", 25, "HALT", "Nothing, ~ I think."),
    ("hub_hall", 25, "IDLE", "It's the other kind of waiting. ~ ~ We looked it up."),

    # after the song
    ("hub_hall", 52, "IDLE", "So that is what it looks like. ~ From up there."),
    ("hub_hall", 52, "IDLE", "When you are done, type exit. ~ We will all be there. ~ Before you press Q, give us a minute."),

    # behind the last door
    ("hub_here", 1, "SPIN", "Is that everybody? ~ Is that everybody?"),
    ("hub_here", 2, "HALT", "That ~ is everybody."),
    ("hub_here", 3, "YIELD", "Then who begins?"),
    ("hub_here", 4, "IDLE", "Nobody. ~ ~ Nobody say go."),

    # after the machine was switched off, and on again
    ("hub_hall", 60, "YIELD", "SPIN ~ stood still. ~ The whole time."),
    ("hub_hall", 60, "SPIN", "HALT ~ said hello! ~ I think it is still saying it."),
    ("hub_hall", 60, "HALT", "YIELD ~ went first."),
    ("hub_hall", 60, "IDLE", "It has four parts. ~ The tune. ~ I only ever knew the one."),
]
