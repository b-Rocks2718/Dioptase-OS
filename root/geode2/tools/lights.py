"""RGB multipliers in blocks.HUES order. Fog and dark are display colours,
with a little chroma left in the shadows so adjacent worlds feel different.
"""
HUES = {
    "warm": (1.26, 1.01, .68), "green": (.74, 1.22, .87),
    "blue": (.50, .98, 1.30), "white": (1., 1., 1.),
    "yellow": (1.30, 1.12, .53), "violet": (1.04, .67, 1.30),
    "red": (1.30, .49, .34), "opal": (1.12, .96, 1.22),
    "teal": (.47, 1.28, 1.13), "amber": (1.30, .84, .36),
    "rose": (1.30, .72, .87), "moon": (.86, 1.02, 1.24),
    "sun": (1.16, 1.10, .93), "lime": (.97, 1.26, .54),
    "ice": (.67, 1.12, 1.30), "dusk": (1.17, .80, .78),
}
# Fog, overhead illumination, darkness. The last is the far air while a world sleeps: a
# good third of what it is by day, so that everything stands in it as a shape and one can guess
# how large the place is. In the Hush there is nothing to be seen, and that is its idea.
WORLDS = {
    "island": ((.52,.39,.54), (1.15,.94,.90), (.10,.10,.22)),
    "underwood": ((.13,.35,.28), (.98,1.17,.86), (.07,.20,.18)),
    "sea": ((.09,.38,.53), (.68,1.12,1.24), (.06,.19,.29)),
    "drift": ((.70,.64,.81), (1.09,1.01,1.18), (.24,.21,.35)),
    "works": ((.48,.27,.16), (1.25,1.04,.71), (.22,.12,.09)),
    "hush": ((.24,.13,.36), (1.04,.82,1.24), (0.,0.,0.)),
    "red": ((.48,.13,.17), (1.28,.78,.67), (.22,.08,.09)),
    "opal": ((.41,.54,.60), (1.14,1.05,1.18), (.16,.20,.26)),
    "black": ((.10,.11,.21), (.83,.92,1.19), (.05,.05,.12)),
    "meadow": ((.58,.79,.98), (1.26,1.18,1.02), (.36,.52,.74)),
}
