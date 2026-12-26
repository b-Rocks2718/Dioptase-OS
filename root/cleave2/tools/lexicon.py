"""Write tools/lexicon.txt: how the words of tools/script.py and the song are
pronounced.

    python3 tools/lexicon.py cmudict.dict LICENSE

takes them from the CMU Pronouncing Dictionary (github.com/cmusphinx/cmudict),
whose license goes along. Words it does not have, or that this voice says
better in another way, are listed in OWN.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import script
import speech

OWN = {
    "dioptase": "D AY0 AA1 P T EY0 S",
    "cleaver": "K L IY1 V ER0",
    "whee": "W IY1",
    "wheee": "W IY1",
}
HEADER = """# Pronunciations of the words the four say and sing, written by tools/lexicon.py,
# from the CMU Pronouncing Dictionary; its notice follows.
"""


def possessive(phones):
    """The sounds of a word with 's behind it."""
    last = phones.split()[-1]
    if last in ("S", "Z", "SH", "ZH", "CH", "JH"):
        return phones + " IH0 Z"
    return phones + (" S" if last in ("P", "T", "K", "F", "TH") else " Z")


def main():
    """Read the dictionary, find every word of the script and the song, and write tools/lexicon.txt."""
    known = {}
    with open(sys.argv[1]) as f:
        for line in f:
            line = line.split("#")[0]
            word, _, phones = line.partition(" ")
            if word and "(" not in word:
                known[word] = phones.strip()
    # Words that are already in the lexicon stay, with what it says of them,
    # which may have been mended by hand.
    old = speech.load_lexicon()
    known.update((w, " ".join(p)) for w, p in old.items())
    known.update(OWN)
    words = set(old)
    for line in script.everything_spoken():
        for part, _ in speech.phrases(line):
            for word in part:
                words.update(word.split("-"))
    for w in words:
        if w not in known and w.endswith("'s") and w[:-2] in known:
            known[w] = possessive(known[w[:-2]])
    missing = sorted(w for w in words if w not in known)
    if missing:
        sys.exit("lexicon: the CMU dictionary has no pronunciation for: %s; add them to OWN in tools/lexicon.py" % " ".join(missing))
    with open(sys.argv[2]) as f:
        notice = f.read()
    with open(os.path.join(HERE, "lexicon.txt"), "w") as f:
        f.write(HEADER)
        for line in notice.splitlines():
            f.write(("#   " + line).rstrip() + "\n")
        for w in sorted(words):
            f.write("%s %s\n" % (w, known[w]))
    print(len(words), "words")


if __name__ == "__main__":
    main()
