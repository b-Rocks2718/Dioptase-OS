#!/usr/bin/env python3
"""What Marl says. The last of the Stokers walked down through all seven strata
while the Damp was rising, and spoke into the brass tubes on the way. Brass
remembers what it is told while it cools, and says it again when it is warm:
nobody is at the other end. Every line has to be true both ways, as somebody
who talks to Wick now, and as somebody who hoped that there would be a Wick.
Here Marl is company and explains nothing: what a salt does and where to go is
for the player to find out, and whoever is lost can ask on the map. Nor does
Marl ever say how somebody can talk to a Wick who comes so much later, or why
the lowest fire went out: the lines and the tablets give all of the pieces, and
leave it to the player to lay them side by side.

LINES: name, how much is left of the voice (100 a strong old stoker .. 0 a
breath), text. The names become numbers in script.h."""

LINES = [
    # One to a picture, before the game begins.
    ('prologue-1', 90, "Under the world there were seven hearths. They kept the ground warm, and the dark asleep."),
    ('prologue-2', 90, "We fed them for nine hundred winters. Up there, nobody ever knew our names."),
    ('prologue-3', 90, "Then the lowest fire went out, and the dark woke up. We called it the Damp."),
    ('prologue-4', 90, "It climbed, from hearth to hearth. I sent my people up. Then I went down."),
    ('prologue-5', 90, "But first I laid something in the last warm cinders. Just in case."),

    # 1, the Cinder Galleries.
    ('cinder-wake', 100, "Good morning. If this pipe is warm enough to talk, then somebody is burning. Good."),
    ('cinder-name', 100, "I don't know what you are. I will call you Wick. A flame needs one."),
    ('cinder-fire', 100, "You carry the last fire there is. I would tell you to be careful, but I have met fires."),
    ('cinder-lamps', 100, "There are three lamps in these galleries, and a gate that has forgotten what it was for."),
    ('cinder-copper', 100, "Copper burns green. There is some in this pipe. You should have heard the gossip that ran along it."),
    ('cinder-lamp-1', 100, "That was the lamp by the tally hut. It always took two tries. Well done, if it took you one."),
    ('cinder-lamp-2', 100, "Two. There are a thousand feet of coal around you. Please don't light all of it."),
    ('cinder-lamp-3', 100, "Three. The gate is open. Mind the railway. I heard wheels, and nobody was driving."),
    ('cinder-boss', 100, "That used to be our train. Forty down in the morning, forty up at night. It never forgot anybody."),
    ('cinder-hearth', 100, "There. Did you feel the ground breathe in? One of seven. I am going down ahead of you."),

    # 2, Rootwell.
    ('root-arrive', 95, "Mind the stairs. There aren't any. The roots took them in the year I was born."),
    ('root-tube-1', 95, "Things grow in the dark here, and they lean towards you. Don't take it personally. You are the sun."),
    ('root-tube-2', 95, "The moths mean no harm. They only want what you have. That is what makes them dangerous."),
    ('root-salt', 95, "Strontium. We used it for signals. And once for a birthday."),
    ('root-lamp-1', 95, "That lamp hung in the nursery. We grew oranges down here. Nobody ever believed us."),
    ('root-lamp-2', 95, "Two. My mother lit this one every night. She said the roots were listening. I think they were only thirsty."),
    ('root-lamp-3', 95, "Three. She will be awake now, the old mother of the moths. She has not seen a light in a very long time."),
    ('root-hearth', 95, "Smell that. Sap and smoke. When I was small, that smell meant supper."),

    # 3, the Drowned Cistern.
    ('cistern-arrive', 88, "It was dry in my day. We kept the water out with pumps. We kept the pumps going with songs."),
    ('cistern-tube-1', 88, "You will not like it here. Nobody with a fire in them ever did."),
    ('cistern-tube-2', 88, "Yellow is sodium. It came in jars of oil, with a skull on the lid. I had eyebrows, once."),
    ('cistern-lamp-1', 86, "Somebody carved a face on every pillar. They thought the water should have company."),
    ('cistern-lamp-2', 84, "Two. I am standing in water to my knees while I say this. It was at my ankles when I began."),
    ('cistern-lamp-3', 84, "Three. The gate is under water. Of course it is. So is whatever lives behind it."),
    ('cistern-hearth', 84, "A fire under a lake. They told us that it could not be done. Twice."),

    # 4, the Rime Vaults.
    ('rime-arrive', 78, "This is where we kept the winter. Every city wants ice, and nobody asks who carries it."),
    ('rime-tube-1', 76, "The bells rang the hours. They froze in the middle of one. It has been a quarter to four ever since."),
    ('rime-tube-2', 76, "Pale fire is not hot. Don't ask me how. It was explained to me twice, and I was cold both times."),
    ('rime-lamp-1', 70, "My hands are stiff, so this will be short. One."),
    ('rime-lamp-2', 70, "Two. If you see a big man sitting in the ice, that is Tam. Be gentle. He only sat down for a minute."),
    ('rime-lamp-3', 68, "Three. He is getting up. I'm sorry. I should have made him come with me."),
    ('rime-hearth', 68, "He always fell asleep beside this hearth. Let him. He is warm now."),

    # 5, the Slag Foundry.
    ('slag-arrive', 74, "Everything you have seen so far was made here. Every lamp, every gate, every nail."),
    ('slag-tube-1', 74, "The machines never stopped. Nobody told them that we had left. I didn't have the heart."),
    ('slag-tube-2', 74, "White is magnesium. Don't look into it. I did, and for a week I saw it with my eyes shut."),
    ('slag-lamp-1', 72, "One. I was good at this, once. I made the brass that you are listening to."),
    ('slag-lamp-2', 70, "Two. Brass is strange. It is never quite finished cooling."),
    ('slag-lamp-3', 70, "Three. The Foreman is awake. We built it to keep the fire in. It will think that you are the fire."),
    ('slag-hearth', 70, "Seven hundred kettles, and not one cup of tea. That is five, Wick. Two more."),

    # 6, the Salt Cathedral.
    ('salt-arrive', 60, "We were digging for salt, and found this. Nobody dared to dig any further. We only sang."),
    ('salt-tube-1', 58, "Light bends in here, and so does sound. If you hear me twice, believe the second one."),
    ('salt-tube-2', 58, "Sulphur burns low and blue. We used to say that it is looking for something."),
    ('salt-lamp-1', 52, "One. I can't feel my feet. It is beautiful here. Both of these are true."),
    ('salt-lamp-2', 50, "Two. I should tell you something about brass. It remembers what is said to it while it cools."),
    ('salt-lamp-3', 48, "Three. You are clever. You always were, in my head."),
    ('salt-hearth', 48, "I have been talking to you for a very long time, Wick. I just didn't know when you would listen."),

    # 7, the Damp.
    ('damp-arrive', 34, "This is the last pipe. I have brought a chair."),
    ('damp-tube-1', 30, "It is not wicked, the dark. It was here first. It is cold, and nobody ever asked it to come closer."),
    ('damp-tube-2', 26, "I told them it was the wind. I was on watch that night. It was so warm there. I only sat down for a minute."),
    ('damp-lamp-1', 24, "One. I carried the egg up in my apron. It was so small. I thought, the fire will know what to do."),
    ('damp-lamp-2', 20, "Two. If it takes your shape, don't be afraid. It never had one of its own."),
    ('damp-lamp-3', 16, "Three. The last hearth wants every colour at once. That is all that daylight ever was."),
    ('damp-boss', 14, "It is only cold, Wick. Show it."),
    ('damp-hearth', 8, "Is it light? I can't tell from here. Tell me that it's light."),
    ('damp-end', 100, "Good morning."),

    # At the lamp where Wick wakes up again after its fire has gone out.
    ('again-1', 90, "If you hear me here again, don't be ashamed. I let one go out too, once."),
    ('again-2', 90, "A flame that goes out isn't gone. It only waits for the next one."),
    ('again-3', 90, "Slowly. Nobody is timing you. I stopped all the clocks."),
    ('again-4', 90, "Eat something first. That is what I always say."),
    ('again-5', 90, "I fell down these stairs four times. The fifth time I counted them."),
]
