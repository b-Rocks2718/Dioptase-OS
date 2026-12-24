"""Where Marl puts the weight of a sentence, where it is not on its last word
that carries meaning (which is what speech.py does by itself).

FOCUS: for a line of tools/script.py by its name, the words that carry the
main accent of the phrase they are in. What follows such a word in its phrase
is said in its shadow, without accents of its own. A line whose text changes
keeps its marks for the words that are still there; marks for words that are
gone are reported by voice.py.
"""

FOCUS = {
    "prologue-1": ("seven",),
    "prologue-2": ("nine",),
    "cinder-name": ("know", "needs"),
    "cinder-fire": ("last", "met"),
    "cinder-lamps": ("three", "forgotten"),
    "cinder-copper": ("gossip",),
    "cinder-lamp-1": ("tally", "two"),
    "cinder-lamp-2": ("coal", "all"),
    "cinder-lamp-3": ("nobody",),
    "cinder-boss": ("our", "never"),
    "root-arrive": ("aren't",),
    "root-tube-1": ("dark", "lean"),
    "root-tube-2": ("have",),
    "root-lamp-1": ("oranges",),
    "root-lamp-3": ("awake",),
    "cistern-arrive": ("dry",),
    "cistern-tube-1": ("not", "ever"),
    "cistern-tube-2": ("skull", "eyebrows"),
    "cistern-lamp-2": ("knees", "ankles"),
    "cistern-lamp-3": ("course", "lives"),
    "rime-tube-1": ("middle", "four"),
    "rime-tube-2": ("not", "both"),
    "rime-lamp-3": ("come",),
    "rime-hearth": ("warm",),
    "slag-tube-2": ("look", "shut"),
    "slag-lamp-1": ("brass",),
    "slag-lamp-3": ("you",),
    "slag-hearth": ("one",),
    "salt-tube-1": ("bends", "second"),
    "salt-tube-2": ("looking",),
    "salt-lamp-1": ("beautiful", "both"),
    "salt-lamp-3": ("always",),
    "salt-hearth": ("when",),
    "damp-arrive": ("last",),
    "damp-tube-1": ("asked",),
    "damp-tube-2": ("watch", "warm"),
    "damp-lamp-1": ("know",),
    "damp-lamp-3": ("colour", "daylight"),
    "again-1": ("too",),
    "again-2": ("isn't", "next"),
    "again-4": ("always",),
    "again-5": ("four", "fifth"),
}

# Lines whose last short sentence is said as an afterthought: low, soft and
# soon after the one before ("... somebody is burning. Good.").
AFTERTHOUGHT = {"cinder-wake", "cistern-hearth", "slag-hearth"}
