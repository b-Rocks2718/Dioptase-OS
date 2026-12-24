#!/usr/bin/env python3
"""Write tools/sound/lexicon.txt: how the words that Marl says and sings are
pronounced.

    python3 tools/sound/lexicon.py cmudict.dict LICENSE

takes them from the CMU Pronouncing Dictionary (github.com/cmusphinx/cmudict),
whose license goes along into the file. Words it does not have, or that Marl
says in another way, are in OWN. The words are those of the script, the song,
the advice of the maps (the lines "say goal-N ...") and coming.txt, the words
that advice is likely to use before any advice has them. Run it again when
there are new words; until then voice.py guesses them from their letters and
lists them.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import song
import speech

OWN = {
    "rumour": "R UW1 M ER0",
    "colour": "K AH1 L ER0",
    "sulphur": "S AH1 L F ER0",
    "tam": "T AE1 M",
    "wick": "W IH1 K",
    "marl": "M AA1 R L",
    "rootwell": "R UW1 T W EH2 L",
    "stokers": "S T OW1 K ER0 Z",
    "stoker": "S T OW1 K ER0",
    # Keys that advice names ("2 is copper"), and names and forms of words in
    # the strata's texts that the dictionary does not have.
    "0": "Z IH1 R OW0",
    "1": "W AH1 N",
    "2": "T UW1",
    "3": "TH R IY1",
    "4": "F AO1 R",
    "5": "F AY1 V",
    "6": "S IH1 K S",
    "7": "S EH1 V AH0 N",
    "8": "EY1 T",
    "9": "N AY1 N",
    "marl's": "M AA1 R L Z",
    "stokers'": "S T OW1 K ER0 Z",
    "apothecary's": "AH0 P AA1 TH AH0 K EH2 R IY0 Z",
    "backspace": "B AE1 K S P EY2 S",
    "blackdamp": "B L AE1 K D AE2 M P",
    "brazier's": "B R EY1 Z IY0 ER0 Z",
    "codex": "K OW1 D EH0 K S",
    "crouches": "K R AW1 CH IH0 Z",
    "cryolite's": "K R AY1 AH0 L AY2 T S",
    "dazzles": "D AE1 Z AH0 L Z",
    "firer": "F AY1 R ER0",
    "glasshouse": "G L AE1 S HH AW2 S",
    "hoistman": "HH OY1 S T M AH0 N",
    "hummed": "HH AH1 M D",
    "kindles": "K IH1 N D AH0 L Z",
    "leaper": "L IY1 P ER0",
    "mends": "M EH1 N D Z",
    "novice's": "N AA1 V AH0 S IH0 Z",
    "paymistress": "P EY1 M IH2 S T R AH0 S",
    "pickman's": "P IH1 K M AH0 N Z",
    "puffcaps": "P AH1 F K AE2 P S",
    "reacher": "R IY1 CH ER0",
    "rigger": "R IH1 G ER0",
    "sandfall": "S AE1 N D F AO2 L",
    "unmakes": "AH0 N M EY1 K S",
    "viol": "V AY1 AH0 L",
    "votive": "V OW1 T IH0 V",
    "wriggles": "R IH1 G AH0 L Z",
    "belfry's": "B EH1 L F R IY0 Z",
    "ringers'": "R IH1 NG ER0 Z",
    "tam's": "T AE1 M Z",
    # Possessives of Rootwell's advice, from the dictionary's word and its plural.
    "aqueduct's": "AE1 K W AH0 D AH2 K T S",
    "grubs'": "G R AH1 B Z",
    "lamp's": "L AE1 M P S",
    "shrine's": "SH R AY1 N Z",
    "trunk's": "T R AH1 NG K S",
    # And of the Salt Cathedral's, on its branch: plurals and possessives of the dictionary's words.
    "censers": "S EH1 N S ER0 Z",
    "choir's": "K W AY1 ER0 Z",
    "singers'": "S IH1 NG ER0 Z",
    "wisps": "W IH1 S P S",
    "wasd": "D AH1 B AH0 L Y UW0 EY1 EH1 S D IY1",
    "wind": "W IH1 N D",                # the dictionary has the verb first; down here it is the draught
    "content": "K AH0 N T EH1 N T",     # and the noun first: the Cathedral's harp is content
}
HEADER = """# Pronunciations of the words Marl says and sings, written by
# tools/sound/lexicon.py from the CMU Pronouncing Dictionary; its notice follows.
"""


def everything_said():
    """The text of every line, spoken and sung, every piece of advice in the
    maps, and the words of coming.txt."""
    import script
    import voice
    advice = [t.decode("utf-8", "replace") for n in range(voice.MAPS) for t in voice.advice(n)]
    with open(os.path.join(HERE, "coming.txt")) as f:
        coming = [line.strip() for line in f if line.strip() and not line.startswith("#")]
    return [text for _, _, text in script.LINES] + list(song.VERSES) + advice + [" ".join(coming)]


def main():
    """Write lexicon.txt from the dictionary and license named on the command
    line: every word Marl says or sings, OWN's pronunciation where it has one.
    Stops and names the words that neither has."""
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    known = {}
    with open(sys.argv[1]) as f:
        for line in f:
            line = line.split("#")[0]
            word, _, phones = line.partition(" ")
            if word and "(" not in word:
                known[word] = phones.strip()
    known.update(OWN)
    words = set()
    for text in everything_said():
        for part, _ in speech.phrases(text):
            for word in part:
                words.update(word.split("-"))
    missing = sorted(w for w in words if w not in known)
    if missing:
        sys.exit("lexicon: the dictionary has no pronunciation for %s; add them to OWN in tools/sound/lexicon.py"
                 % " ".join(missing))
    with open(sys.argv[2]) as f:
        notice = f.read()
    with open(os.path.join(HERE, "lexicon.txt"), "w") as f:
        f.write(HEADER)
        for line in notice.splitlines():
            f.write(("#   " + line).rstrip() + "\n")
        for w in sorted(words):
            f.write("%s %s\n" % (w, known[w]))
    print("lexicon: %d words" % len(words))


if __name__ == "__main__":
    main()
