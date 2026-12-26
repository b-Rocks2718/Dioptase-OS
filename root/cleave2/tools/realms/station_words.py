"""What HALT says in the station. SAY: three hints for each chamber, from "where to
look" to "nearly told", for the pause list; WHEN: a few lines for moments, by
"enter" (the first time) or the number of a mark (ev=10 to 12, which the regions
raise already). HALT is slow, exact and tender, and may finish in one room what
was begun in another. The lead edits these. No line is longer than 115 letters:
the subtitle has two rows of 60, and the name is in the first."""

SAY = [
    ("s1_one_moment", "hint1", "HALT", "It would like to fall. It has been about to for a long time. Look at what is holding it."),
    ("s1_one_moment", "hint2", "HALT", "A light like that holds one thing. The first that it meets."),
    ("s1_one_moment", "hint3", "HALT", "Be the first. Step up into it, in front of the crate. It lets go of you when you jump."),

    ("s2_snowdrift", "hint1", "HALT", "Watch the crate. It goes past all three floors. It only never stops where you need it."),
    ("s2_snowdrift", "hint2", "HALT", "The light can go through your holes, too. The white strip looks at the place where the crate goes by."),
    ("s2_snowdrift", "hint3", "HALT", "As low on the strip as it will go: that is a step up to the first floor. Then move your cut to the top, and there is the next one."),

    ("s3_leisure", "hint1", "HALT", "Three seconds. You need six. But I have never understood why a clock must run."),
    ("s3_leisure", "hint2", "HALT", "There is white stone down in the cutting, and white stone behind the button. A light falls on the first."),
    ("s3_leisure", "hint3", "HALT", "Press it first. Then let the light fall on it. A clock that is held is still on. Mind the curtain."),

    ("s4_between_floors", "hint1", "HALT", "Call the lift, and look at the door above. It opens. For a moment."),
    ("s4_between_floors", "hint2", "HALT", "Below, the lift is in the way of the red light. Above, it is in the way again. There is a place where it is not."),
    ("s4_between_floors", "hint3", "HALT", "The tile between the two red lights looks across the shaft. What comes out of it meets the lift half way up."),

    ("s5_ticket_gate", "hint1", "HALT", "The scale shuts one door and opens the other. It should go down when you are between them. Not before."),
    ("s5_ticket_gate", "hint2", "HALT", "A crate can wait above a scale. Something has to hold it there, and something has to let go of it."),
    ("s5_ticket_gate", "hint3", "HALT", "Hang it in your light, over the scale. The curtain in the first door closes your holes. It does the rest."),

    ("s6_ghost_weight", "hint1", "HALT", "The lamp burns while you stand there. Both of you are only on because of the other."),
    ("s6_ghost_weight", "hint2", "HALT", "What the light holds stays as it is. Also a scale that has been pressed."),
    ("s6_ghost_weight", "hint3", "HALT", "Lead the lamp's light along the floor, on to the scale that lights it. Then step on it, and go."),

    ("s7_dead_reckoning", "hint1", "HALT", "There is one crate, and you need it in two places. At the lever it is a step. Over there it is a weight."),
    ("s7_dead_reckoning", "hint2", "HALT", "What I hold has not stopped. It has only been asked to wait. A slow thing stays slow. A fast one stays fast."),
    ("s7_dead_reckoning", "hint3", "HALT", "Let it fall down the chimney and fly out of the white wall. Stand on it in mid-flight. Then the lever."),

    ("s8_skyhook", "hint1", "HALT", "You have one bridge. When you move it, it is gone from under you. So stand on something else."),
    ("s8_skyhook", "hint2", "HALT", "The light crosses the bridge at the height of your knees. It will hold a crate there, over nothing."),
    ("s8_skyhook", "hint3", "HALT", "Take the crate along, and hang it low. Climb on it. From there you see the tile for the upper bridge."),

    ("s9_return_ticket", "hint1", "HALT", "The curtain closes whatever you have cut before you jump. So do not cut anything before you jump."),
    ("s9_return_ticket", "hint2", "HALT", "In the light you have all the time there is. And you still have your speed."),
    ("s9_return_ticket", "hint3", "HALT", "One end straight ahead, over the ledge. The other end high in the wall that looks at the gallery. Then let go."),

    ("s_call", "hint1", "HALT", "It is faster than you. So its way has to be ready before it leaves. It goes straight on, until a light holds it."),
    ("s_call", "hint2", "HALT", "Whoever stands nearer to the lamp takes its place. Look through the bars first: is the next light free?"),
    ("s_call", "hint3", "HALT", "From the gallery you can see both tiles, and there is a lever. And at the end there is only one step. You know how."),

    ("s10_skipping_stone", "hint1", "HALT", "One stop is not enough for this gap. There are two white places. There is one crate."),
    ("s10_skipping_stone", "hint2", "HALT", "If you move the light while you stand on it, it leaves without you. If you are in the air, it does not matter."),
    ("s10_skipping_stone", "hint3", "HALT", "Look at the second tile. Run, jump, and cut. The crate is faster than you, and will be there first."),

    ("s11_bootstrap", "hint1", "HALT", "From the platform you do not fall far enough. From the crate you do. But then the crate stays behind."),
    ("s11_bootstrap", "hint2", "HALT", "When you come up out of the floor, the light takes you instead of the crate. Look down. Where is it now?"),
    ("s11_bootstrap", "hint3", "HALT", "Pick it up while you hang there. Turn aside, so that the light does not take it from you. Then finish your jump."),

    ("s12_floorless", "hint1", "HALT", "The door is slow, and the lift is not. When the door is open there will be nothing in front of it. Except you."),
    ("s12_floorless", "hint2", "HALT", "There is a light in front of the door. It is a little higher than your head."),
    ("s12_floorless", "hint3", "HALT", "Jump into it with the crate in your hands, over the scale. Let the crate go. Wait. Then finish the jump."),
]

WHEN = [
    ("s1_one_moment", "enter", "HALT", "One."),
    ("s3_leisure", "enter", "HALT", "Moment."),
    ("s5_ticket_gate", "enter", "HALT", "I began to say something when you came in. ~ I think I have finished."),
    ("s7_dead_reckoning", "enter", "HALT", "The seven o'clock has not left yet. ~ It is on time."),
    ("s9_return_ticket", "enter", "HALT", "Somebody was going to call. ~ I did not want to miss it because I was moving."),
    ("s_call", "enter", "HALT", "There is a light in the hall. ~ It has been one step away for as long as I have been here."),
    ("s_call", 10, "HALT", "Something moved."),
    ("s_call", 11, "HALT", "I can almost hear it."),
    ("s_call", 56, "HALT", "Oh. ~ ~ There you are."),
    ("s_call", 57, "HALT", "I heard you. ~ It was one step. ~ The whole time."),
    ("s_call", 58, "HALT", "So that is what it does. ~ When one lets it."),
    ("s_call", 20, "HALT", "You came ~ the whole way. ~ ~ I only had to ~ wake up."),
]
