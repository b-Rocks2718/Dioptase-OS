"""A guess at how an English word is said, for words that tools/lexicon.txt
does not have: letter-to-sound rules in the manner of the Naval Research
Laboratory's (Elovitz and others, 1976), much shortened.

    python3 tools/guess.py WORD ...      prints the guesses

The guesses are often right for plain words and wrong for odd ones. They let
gen_voice.py say any line, and it lists every word it had to guess; the cure is
to add those to the lexicon (tools/lexicon.py, or by hand).
"""
import re
import sys

VOWEL = "aeiouy"

# Rules: (before, letters, after, phonemes). before and after are regular
# expressions that must match just before and just after the letters; "^" and
# "$" are the ends of the word. For each place in the word the first rule that
# fits is taken, so longer and more particular ones come first.
C = "[bcdfghjklmnpqrstvwxz]"
V = "[aeiouy]"
RULES = [
    # Endings.
    ("", "tion", "", "SH AH0 N"), ("", "sion", "", "ZH AH0 N"), ("", "cious", "", "SH AH0 S"),
    ("", "tious", "", "SH AH0 S"), ("", "ture", "", "CH ER0"), ("", "sure", "$", "ZH ER0"),
    ("", "ous", "$", "AH0 S"), ("", "able", "$", "AH0 B AH0 L"), ("", "ible", "$", "AH0 B AH0 L"),
    ("", "ful", "$", "F AH0 L"), ("", "ness", "$", "N AH0 S"), ("", "less", "$", "L AH0 S"),
    ("", "ment", "$", "M AH0 N T"), ("", "ing", "$", "IH0 NG"), ("", "ings", "$", "IH0 NG Z"),
    ("[td]", "ed", "$", "IH0 D"), ("[pkfsx]|ch|sh", "ed", "$", "T"), (V + "|" + C, "ed", "$", "D"),
    ("[sxz]|ch|sh", "es", "$", "IH0 Z"), (C, "le", "$", "AH0 L"), (C, "y", "$", "IY0"),
    (C, "ly", "$", "L IY0"),
    # Consonants that go together.
    ("", "tch", "", "CH"), ("", "sch", "", "S K"), ("", "chr", "", "K R"), ("", "ch", "", "CH"),
    ("", "sh", "", "SH"), ("", "th", "", "TH"), ("", "ph", "", "F"), ("^", "gh", "", "G"),
    ("", "gh", "", ""), ("", "wh", "", "W"), ("", "ck", "", "K"), ("", "qu", "", "K W"),
    ("", "ng", "", "NG"), ("", "nk", "", "NG K"), ("", "dg", "", "JH"), ("^", "kn", "", "N"),
    ("^", "wr", "", "R"), ("", "mb", "$", "M"), ("^", "x", "", "Z"), ("", "x", "", "K S"),
    ("", "c", "[eiy]", "S"), ("", "c", "", "K"), ("", "g", "[eiy]" + C, "JH"), ("", "g", "e$", "JH"),
    ("", "g", "", "G"), (V, "s", V, "Z"), ("[bdglmnrvw]", "s", "$", "Z"), ("", "ss", "", "S"),
    ("", "j", "", "JH"), ("", "y", V, "Y"),
    # Vowels with what follows them.
    ("", "igh", "", "AY1"), ("", "eigh", "", "EY1"), ("", "augh", "", "AO1"), ("", "ough", "", "AO1"),
    ("", "air", "", "EH1 R"), ("", "are", "$", "EH1 R"), ("", "ear", "", "IH1 R"), ("", "eer", "", "IH1 R"),
    ("", "our", "", "AW1 ER0"), ("", "oor", "", "AO1 R"), ("", "ai", "", "EY1"), ("", "ay", "", "EY1"),
    ("", "au", "", "AO1"), ("", "aw", "", "AO1"), ("", "all", "", "AO1 L"), ("", "ar", "", "AA1 R"),
    ("", "ee", "", "IY1"), ("", "ea", "", "IY1"), ("", "ei", "", "EY1"), ("", "ey", "", "EY1"),
    ("", "ew", "", "UW1"), ("", "er", "", "ER0"), ("", "ie", "$", "AY1"), ("", "ie", "", "IY1"),
    ("", "ir", "", "ER1"), ("", "oo", "", "UW1"), ("", "ou", "", "AW1"), ("", "ow", "$", "OW1"),
    ("", "ow", "", "AW1"), ("", "oi", "", "OY1"), ("", "oy", "", "OY1"), ("", "oa", "", "OW1"),
    ("", "or", "", "AO1 R"), ("", "ur", "", "ER1"), ("", "ue", "$", "UW1"), ("", "ui", "", "UW1"),
    # A vowel before one consonant and a silent e is long.
    ("", "a", C + "e$", "EY1"), ("", "e", C + "e$", "IY1"), ("", "i", C + "e$", "AY1"),
    ("", "o", C + "e$", "OW1"), ("", "u", C + "e$", "UW1"), ("" + C, "e", "$", ""),
    ("^" + C + "*", "o", "$", "OW1"), ("^" + C + "*", "y", "$", "AY1"), ("^" + C + "*", "e", "$", "IY1"),
    ("", "a", "", "AE1"), ("", "e", "", "EH1"), ("", "i", "", "IH1"), ("", "o", "", "AA1"),
    ("", "u", "", "AH1"), ("", "y", "", "IH1"),
    # Single consonants.
    ("", "b", "", "B"), ("", "d", "", "D"), ("", "f", "", "F"), ("", "h", "", "HH"), ("", "k", "", "K"),
    ("", "l", "", "L"), ("", "m", "", "M"), ("", "n", "", "N"), ("", "p", "", "P"), ("", "r", "", "R"),
    ("", "s", "", "S"), ("", "t", "", "T"), ("", "v", "", "V"), ("", "w", "", "W"), ("", "z", "", "Z"),
    ("", "'", "", ""), ("", "-", "", ""),
]
COMPILED = [(re.compile("(?:" + b + ")$") if b else None, letters, re.compile("^(?:" + a + ")") if a else None, phones)
            for b, letters, a, phones in RULES]

DIGITS = ["zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine"]


def guess(word):
    """Phonemes for a word, ARPAbet with stress marks as in the lexicon. Only
    the first stressed vowel keeps its stress; the others become unstressed."""
    word = word.lower()
    if word.isdigit():
        out = []
        for d in word:
            out += guess(DIGITS[int(d)])
        return out
    out = []
    i = 0
    while i < len(word):
        # A doubled consonant is said once.
        if i and word[i] == word[i - 1] and word[i] not in VOWEL + "'-":
            i += 1
            continue
        for before, letters, after, phones in COMPILED:
            if not word.startswith(letters, i):
                continue
            if before and not before.search(word[:i]):
                continue
            if after and not after.search(word[i + len(letters):]):
                continue
            out += phones.split()
            i += len(letters)
            break
        else:
            i += 1
    stressed = False
    for k, p in enumerate(out):
        if p[-1] in "12":
            out[k] = p[:-1] + ("0" if stressed else "1")
            stressed = True
    return out or ["AH0"]


if __name__ == "__main__":
    for w in sys.argv[1:]:
        print(w, " ".join(guess(w)))
