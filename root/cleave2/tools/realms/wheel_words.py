"""What SPIN says in the wheel. SAY: three hints for each chamber, from "where to
look" to "nearly told", for the pause list; WHEN: a few lines for moments, by
"enter" (the first time) or the number of a mark (ev=10 and 11, which the regions
raise already). SPIN is fast and cheerful, counts, never finishes, asks and does not
wait for the answer, and cannot look away from the lock. The lead edits these. No
line is longer than 115 letters: the subtitle has two rows of 60, and the name is in
the first."""

SAY = [
    # In the porch; behind its hatch (event 9) those of the garden.
    ("w1_watch_your_step", "hint1", "SPIN", "Those two were here before me! In at the wall, out at the floor. Go on, try! Which way is up, for you?"),
    ("w1_watch_your_step", "hint2", "SPIN", "One of them lies in the floor, like a door that fell over! Whoever walks out of it falls over, too. Whee!"),
    ("w1_watch_your_step", "hint3", "SPIN", "Walk in at the wall! You land on the kitchen, on your feet. The hatch is right next to you. See the mat?"),
    ("w1_watch_your_step", 109, "SPIN", "Somebody waters that garden! Somebody who stands on the wall. You just stood on one yourself! How was it?"),
    ("w1_watch_your_step", 109, "SPIN", "A hole in the floor is a door that fell over! Look where its roof is. That's where your head goes!"),
    ("w1_watch_your_step", 109, "SPIN", "One hole in the niche, one in the white wall. Then in at the wall, on foot! Your feet will find the garden!"),

    ("w2_other_peoples_doors", "hint1", "SPIN", "That door isn't broken! It's just not yours. It has a mat and everything. Whose is it? Who cares!"),
    ("w2_other_peoples_doors", "hint2", "SPIN", "The roof of a hole points where you were looking when you cut it. Your feet go the other way! Every time!"),
    ("w2_other_peoples_doors", "hint3", "SPIN", "So stand on the kitchen side when you cut the floor, and look away from it. Then in at the white wall!"),

    ("w3_upstairs_neighbours", "hint1", "SPIN", "Hello upstairs! They never answer. They've got a plate, though. Right above you! See it?"),
    ("w3_upstairs_neighbours", "hint2", "SPIN", "You fall into a floor, you fall out of a floor. And then? Who says it stops there? Not me!"),
    ("w3_upstairs_neighbours", "hint3", "SPIN", "Two holes in the floor, and one of them right under the plate. The crate first! Then you! Quick!"),

    ("w4_mind_your_head", "hint1", "SPIN", "One good wall, and the rest is nothing. Have you looked up? No, not that far. Mind your head!"),
    ("w4_mind_your_head", "hint2", "SPIN", "Whatever you pop out of is your floor. It is! Try it! And you can jump, can't you?"),
    ("w4_mind_your_head", "hint3", "SPIN", "One hole in the ceiling right above you, the other in the white over there. And up you go! Jump!"),

    ("w5_climbing_bean", "hint1", "SPIN", "You can walk on it, you know. It's only light, but it's in a hurry! I like that. Where would you send it?"),
    ("w5_climbing_bean", "hint2", "SPIN", "There's a shaft behind those bars. Send it up there and it's a wall. For somebody else it's a road! Who?"),
    ("w5_climbing_bean", "hint3", "SPIN", "One hole where the light ends, one at the foot of the shaft, through the bars. Then after it! On foot!"),

    ("w6_laundry_day", "hint1", "SPIN", "Too far to jump! You need a good long fall first. What's long around here? Anything? Behind you?"),
    ("w6_laundry_day", "hint2", "SPIN", "That passage is fourteen metres long. Or high! It depends who you ask. Ask somebody who's falling!"),
    ("w6_laundry_day", "hint3", "SPIN", "Cut the strip from the hall side, so that its roof points back to the door. Then in at the wall! Whee!"),

    ("w7_stepping_stone", "hint1", "SPIN", "It floats just opposite the only wall that's any good. You'd only have to fall that way. Why don't you?"),
    ("w7_stepping_stone", "hint2", "SPIN", "From here you can only look at it from here! That's what's wrong with here. What's on the other side?"),
    ("w7_stepping_stone", "hint3", "SPIN", "Up to the deck! Walk round it, look back, cut it again. There's white by the deck to walk into. Go!"),

    ("w8_picture_hook", "hint1", "SPIN", "Somebody boils tea with that! The light leaves where you were looking. So look up! No? You can't? Who can?"),
    ("w8_picture_hook", "hint2", "SPIN", "For the people on the kitchen wall, the deck isn't up. It's straight ahead! Lucky them!"),
    ("w8_picture_hook", "hint3", "SPIN", "Take the glass along, through the holes, and stand on the kitchen wall. Look at the deck. Put it down!"),

    ("w9_hold_your_breath", "hint1", "SPIN", "Eight seconds without the plumb! What first? What first? Don't ask me, I'd use them all at once!"),
    ("w9_hold_your_breath", "hint2", "SPIN", "You don't have to land on the ledge. The wall above it will do! And then you wait. I couldn't."),
    ("w9_hold_your_breath", "hint3", "SPIN", "One hole in the floor, one high in the white. Button! Fall across! And stay there till it comes back."),

    ("w10_note_to_self", "hint1", "SPIN", "There's a white brick on its side up there. On the kitchen wall they'd call that a door! See it?"),
    ("w10_note_to_self", "hint2", "SPIN", "They can cut it and not use it. You can use it and not cut it. If you two only knew each other!"),
    ("w10_note_to_self", "hint3", "SPIN", "Cut the brick from the kitchen wall. Home by the plumb. Then a plain hole down here, and in you go!"),

    ("w11_sunny_side_up", "hint1", "SPIN", "It has to lie on the floor and look at the deck. And you can't put it down like that! Can you?"),
    ("w11_sunny_side_up", "hint2", "SPIN", "The plumb doesn't turn things! It only drops them. Whatever way they were, that's how they land."),
    ("w11_sunny_side_up", "hint3", "SPIN", "No plumb, and let the glass fall against the hood, looking up. Then wait! It comes down like that!"),

    ("w12_preserves", "hint1", "SPIN", "The plate's on the ceiling of the cage. So what do you need in there? Something that falls up! Got one?"),
    ("w12_preserves", "hint2", "SPIN", "A crate can hang under the band, on its head. It doesn't mind! It goes through doors like that, too."),
    ("w12_preserves", "hint3", "SPIN", "Two holes in the floor send it up to the band. Then one into the cage, and one where the band ends!"),

    ("w13_head_over_heels", "hint1", "SPIN", "You always go in with your feet down. So you always come out the same way! Have you noticed? I have!"),
    ("w13_head_over_heels", "hint2", "SPIN", "A door can stand on its head, you know. Somebody up on the deck wouldn't see anything wrong with it."),
    ("w13_head_over_heels", "hint3", "SPIN", "Up by way of the tile. Cut the white wall from up there. Down by the plumb. Then walk in! Hold tight!"),

    ("w_lock", "hint1", "SPIN", "Somebody has it, you know. Who? No idea! Can't look now, I'm nearly through. Any moment now!"),
    ("w_lock", "hint2", "SPIN", "What I see goes where your holes go. And there's a hole in the axle, behind me? Really? What's in it?"),
    # When it has stopped (10).
    ("w_lock", 110, "SPIN", "Nothing falls now. Let go, and it takes you along! Or push off, and you go where you look. So this is slow!"),
    ("w_lock", "hint3", "SPIN", "Stand down there, where my feet would be, and look up into it. Then the plate! The one I'm looking at!"),
]

WHEN = [
    ("wheel_garden", "enter", "SPIN", "Oh! Hello! ~ Can't stop! ~ I've almost got it! ~ Any moment now!"),
    ("w2_other_peoples_doors", "enter", "SPIN", "Four billion and two! ~ Still locked! ~ Isn't it exciting?"),
    ("w3_upstairs_neighbours", 10, "SPIN", "They've got a visitor! ~ I can hear it walking about! ~ On its head!"),
    ("w5_climbing_bean", 10, "SPIN", "Look at you! ~ It never waits for anybody, does it? ~ Me neither!"),
    ("w6_laundry_day", 10, "SPIN", "Whee! ~ That's what I do all day! ~ Only round!"),
    ("w7_stepping_stone", "enter", "SPIN", "I can't stop, you know. ~ If I stop, everything falls! ~ Everybody knows that!"),
    ("w9_hold_your_breath", "enter", "SPIN", "Somebody must be holding it. ~ You'd think they'd say something!"),
    ("w_lock", "enter", "SPIN", "You're just in time! ~ This is it! ~ This time! ~ This time! ~ This time!"),
    ("w_lock", 11, "SPIN", "What are you doing down there? ~ There's nothing down there! ~ Is there?"),
]
