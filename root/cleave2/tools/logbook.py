"""The machine's log, of which the game hands out one line at a time: LINES is all
of it, in the order in which it happened.

Each is (time, text, where it can be found). The time is in jiffies, 3000 to the
second. Where: the name of a region, on one of whose walls it stands (see
story_parts.py); START for what can be read from the beginning, NOW for the line
that is being written all the time, END for the one that ends that, and HERE for
one that takes its place when everybody has come together.
regions.py puts the table into regions.c for logbook.c.
"""
START, NOW, END, HERE = "start", "now", "end", "here"

LINES = [
    (0, "| Core 0 waiting at start barrier...", START),
    (0, "| Core 2 waiting at start barrier...", "wheel_spoke"),
    (0, "| Core 3 waiting at start barrier...", "station_hall"),
    (1, "core 3: hm", "s6_ghost_weight"),
    (1, "core 0: hm, hm", "idle_garden"),
    (1, "core 2: hmhmhmhmhm", "w3_upstairs_neighbours"),
    (2, "| Core 1 waiting at start barrier... sorry", "hotel_corridor"),
    (2, "core 1: hm?", "h4_long_hall"),
    (3, "that was all four of them. go", "b2_letterbox"),
    (4096, "keyboard: there is somebody there", "hotel_lounge"),
    # In the rooms for people who want more, how the three came to wait.
    (4097, "wake core 3 (there is nobody asleep)", "s10_skipping_stone"),
    (4098, "core 3: i will sleep until somebody calls", "s11_bootstrap"),
    (4098, "core 3: one mom", "s12_floorless"),
    (5120, "core 1: after you", "h10_i_insist"),
    (5120, "core 2: no no no, after you", "h11_without_a_stair"),
    (5121, "core 1: oh. sorry. after you", "h12_luggage_first"),
    (5300, "core 2: is it free?", "w11_sunny_side_up"),
    (5300, "the last line was repeated 4294967295 times", "w12_preserves"),
    (5301, "core 2: any moment now", "w13_head_over_heels"),
    (180310, "here", "wheel_porch"),
    (180311, "here 2", "s3_leisure"),
    (180311, "why", "h2_after_you"),
    (540000, "it works", "w6_laundry_day"),
    (540002, "it works??", "s9_return_ticket"),
    (540960, "lamp on", "b4_kept"),
    (541199, "one of us should go and look", "k11_hold_still"),
    (541200, "fork() = 17", "k3_counter"),
    (541200, "fork() = 0", "k5_quarter_turn"),
    (541201, "0: i will go and look who else is waiting", "k8_shoulders"),
    (541201, "we waved. both at once", "k12_reflection"),
    (541201, "0: wait for me", "k10_the_one_who_waits"),
    (541202, "waiting for 17", "b6_round"),
    (541500, "back in 5", "kernel_office"),
    (600100, "core 0: there is somebody here. i will keep them a little", "idle_landing"),
    (600222, "core 0: they asked about the light. i said, it is a lamp", "hub_hall"),
    (901500, "i still put out two cups", "k_relay"),
    (None, "waiting for 17", NOW),
    (None, "17: exit", END),
    (None, "all here", HERE),
]


def at(region):
    """The lines that can be found in a region."""
    return [(time, text) for time, text, where in LINES if where == region]


def rows(time, text, width):
    """The line in rows of at most width letters for a wall, broken at spaces."""
    out = ["[%d]" % time]
    for word in text.split():
        if len(out) > 1 and len(out[-1]) + 1 + len(word) <= width:
            out[-1] += " " + word
        else:
            out.append(word)
    return out
