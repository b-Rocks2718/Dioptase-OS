"""How the regions of the game hang together. Gate lines in the region files name
only their own number (p0); where each leads is said here, so that rooms can
change places without anybody touching them.

A chain is a way through the game: each room's way out leads to the next one's
way in. IN_OUT has the numbers of these two gates where they are not 1 and 2.
LINKS are all other connections, "region:gate region:gate". A gate that is
neither in a chain nor in LINKS stays shut.
"""

IN_OUT = {
    "hotel_lobby": (0, 1), "hotel_corridor": (0, 1), "hotel_lounge": (0, 1),
    "wheel_garden": (0, 1), "wheel_spoke": (0, 1), "wheel_porch": (0, 1),
}

# Where a new game begins, and the place that is behind the title.
START = "idle_loop"
TITLE = "hub_hall"

# Names of the rooms there are; regions.py sets it. Those of a chain that are still
# to be built are passed over.
EXISTING = None

# The last room of each of the three realms: who gets to its end has freed the
# one who lives there.
ENDS = {"hotel": "h_last", "wheel": "w_lock", "station": "s_call"}

CHAINS = [
    ["idle_loop", "p2_one_half", "p3_two_halves", "p4_you_first"],
    ["hotel_lobby", "h1_do_drop_in", "h2_after_you", "h3_excess_baggage",
     "hotel_corridor", "h4_long_hall", "h5_stairwell", "h6_winter_garden",
     "hotel_lounge", "h7_under_glass", "h8_high_gallery", "h9_long_way_round", "h_last"],
    ["wheel_garden", "w1_watch_your_step", "w2_other_peoples_doors", "w3_upstairs_neighbours", "wheel_spoke",
     "w4_mind_your_head", "w5_climbing_bean", "w6_laundry_day", "w7_stepping_stone", "wheel_porch",
     "w8_picture_hook", "w9_hold_your_breath", "w10_note_to_self", "w_lock"],
    ["station_platform", "s1_one_moment", "s2_snowdrift", "s3_leisure", "s4_between_floors",
     "station_hall", "s5_ticket_gate", "s6_ghost_weight", "s7_dead_reckoning", "s8_skyhook", "s9_return_ticket",
     "station_waiting", "s_call"],
    ["kernel_landing", "k1_second_person", "k2_pillar", "k3_counter", "k4_blind_side", "k5_quarter_turn",
     "k6_again", "k7_what_he_takes", "k8_shoulders", "k9_half_scale", "k_relay", "k10_the_one_who_waits",
     "kernel_office", "kernel_desk"],
]

LINKS = """
p4_you_first:2 idle_loop:1
idle_loop:3 idle_garden:1
idle_garden:2 idle_landing:1
idle_landing:2 hub_hall:3
hub_hall:1 station_platform:1
hub_hall:2 hotel_lobby:0
hub_hall:4 wheel_garden:0
hub_hall:8 kernel_landing:1
hub_hall:12 kernel_desk:2
hub_hall:13 hub_here:1
hub_hall:5 b_rose:1
hub_hall:6 b_green:1
hub_hall:7 b_ice:1
b_rose:2 b1_both:1
b1_both:2 b2_letterbox:1
b2_letterbox:2 b_rose:3
b_green:2 b3_level:1
b3_level:2 b4_kept:1
b4_kept:2 b_green:3
b_ice:2 b5_under:1
b5_under:2 b6_round:1
b6_round:2 b_ice:3
h_last:2 hub_hall:9
w_lock:2 hub_hall:10
s_call:2 hub_hall:11
h6_winter_garden:3 h10_i_insist:1
h7_under_glass:3 h12_luggage_first:1
h8_high_gallery:3 h11_without_a_stair:1
w5_climbing_bean:3 w12_preserves:1
w9_hold_your_breath:3 w11_sunny_side_up:1
w10_note_to_self:3 w13_head_over_heels:1
s4_between_floors:3 s12_floorless:1
s7_dead_reckoning:3 s10_skipping_stone:1
s9_return_ticket:3 s11_bootstrap:1
k_relay:3 k11_hold_still:1
k_relay:4 k12_reflection:1
"""


# Whoever goes through these is of another size afterwards, on purpose.
OTHER_SIZE = {("h_last", 2)}

# The parts of the tune (bits of audio_layers) that play on the bridges: in each of
# the two rooms the part of one of the two, and where they meet both.
BRIDGES = {"b1_both": 2, "b2_letterbox": 4, "b_rose": 6, "b3_level": 4, "b4_kept": 8, "b_green": 12,
           "b5_under": 8, "b6_round": 2, "b_ice": 10}
MOST_LAYERS = 5


def layers(name):
    """Layers of a realm's piece that are heard in a region: one at the beginning
    of its chain, all of them at the end."""
    if name in BRIDGES:
        return BRIDGES[name]
    for chain in CHAINS:
        if name in chain:
            return (2 << chain.index(name) * MOST_LAYERS // len(chain)) - 1
    return 3


def table():
    """(region, gate) -> (region, gate), both ways."""
    out = {}

    def join(a, b):
        for x, y in ((a, b), (b, a)):
            if x in out:
                raise SystemExit("links: gate %s:%d is used twice" % x)
            out[x] = y
    for chain in CHAINS:
        chain = [r for r in chain if EXISTING is None or r in EXISTING]
        for a, b in zip(chain, chain[1:]):
            join((a, IN_OUT.get(a, (1, 2))[1]), (b, IN_OUT.get(b, (1, 2))[0]))
    for line in LINKS.strip().splitlines():
        a, b = (e.split(":") for e in line.split())
        join((a[0], int(a[1])), (b[0], int(b[1])))
    return out
