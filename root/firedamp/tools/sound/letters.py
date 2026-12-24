"""Letters to sounds, for a word that lexicon.txt does not have: the rules of
the Naval Research Laboratory (Elovitz, Johnson, McHugh and Shore, 1976), as
far as they matter for a voice like Marl's. voice.py lists every word that
was guessed this way, so that it can be checked and added to the lexicon.

A rule is "left[letters]right=phonemes": the letters are read as the
phonemes if what is before them matches left and what follows matches right.
In left and right:

    ' '  the edge of the word          #  one or more vowels
    :    zero or more consonants       ^  one consonant
    .    a voiced consonant            +  E, I or Y
    %    a suffix: ER E ES ED ING ELY  &  S C G Z X J, CH or SH
    @    T S R D L Z N J, TH CH SH (after which U is said OO)

In RULES_TEXT the edge of a word is written _. The first rule of the
letter that matches wins. Stress goes on the first
full vowel, the way most English words of two syllables have it.
"""
import re

VOWELS = set("AEIOUY")
VOICED = set("BDVGJLMNRWZ")
SUFFIXES = ("ER", "E", "ES", "ED", "ING", "ELY")

RULES_TEXT = """
A: _[A]_=AX | _[ARE]_=AA R | _[AR]O=AX R | [AR]#=EH R | _^[AS]#=EY S | [A]WA=AX | [AW]=AO | _:[ANY]=EH N IY
   [A]^+#=EY | #:[ALLY]=AX L IY | _[AL]#=AX L | [AGAIN]=AX G EH N | #:[AG]E=IH JH | [A]^+:#=AE
   _:[A]^+_=EY | [A]^%=EY | _[ARR]=AX R | [ARR]=AE R | _:[AR]_=AA R | [AR]_=ER | [AR]=AA R | [AIR]=EH R
   [AI]=EY | [AY]=EY | [AU]=AO | #:[AL]_=AX L | #:[ALS]_=AX L Z | [ALK]=AO K | [AL]^=AO L
   _:[ABLE]=EY B AX L | [ABLE]=AX B AX L | [ANG]+=EY N JH | [A]=AE
B: B[B]= | _[BE]^#=B IH | [BEING]=B IY IH NG | _[BOTH]_=B OW TH | _[BUS]#=B IH Z | [BUIL]=B IH L | [B]=B
C: _[CH]^=K | ^E[CH]=K | [CH]=CH | _S[CI]#=S AY | [CI]A=SH | [CI]O=SH | [CI]EN=SH | [C]+=S | [CK]=K
   [COM]%=K AH M | [C]=K
D: D[D]= | #:[DED]_=D IH D | .E[D]_=D | #^:E[D]_=T | _[DE]^#=D IH | _[DO]_=D UW | _[DOES]=D AH Z | _[DOING]=D UW IH NG
   _[DOW]=D AW | [DU]A=JH UW | [D]=D
E: #:[E]_= | _:[E]_=IY | #[ED]_=D | #:[E]D_= | [EV]ER=EH V | [E]^%=IY | [ERI]#=IY R IY | [ERI]=EH R IH
   #:[ER]#=ER | [ER]#=EH R | [ER]=ER | _[EVEN]=IY V EH N | #:[E]W= | @[EW]=UW | [EW]=Y UW | [E]O=IY
   #:&[ES]_=IH Z | #:[E]S_= | #:[ELY]_=L IY | #:[EMENT]=M EH N T | [EFUL]=F UH L | [EE]=IY | [EARN]=ER N
   _[EAR]^=ER | [EAD]=EH D | #:[EA]_=IY AX | [EA]SU=EH | [EA]=IY | [EIGH]=EY | [EI]=IY | _[EYE]=AY
   [EY]=IY | [EU]=Y UW | [E]=EH
F: F[F]= | [FUL]=F UH L | [F]=F
G: [GIV]=G IH V | _[G]I^=G | [GE]T=G EH | SU[GGES]=G JH EH S | [GG]=G | _B#[G]=G | [G]+=JH
   [GREAT]=G R EY T | #[GH]= | [G]=G
H: _[HAV]=HH AE V | _[HERE]=HH IY R | _[HOUR]=AW ER | [HOW]=HH AW | [H]#=HH | [H]=
I: _[IN]=IH N | _[I]_=AY | [IN]D=AY N | [IER]=IY ER | #:R[IED]_=IY D | [IED]_=AY D | [IEN]=IY EH N
   [IE]T=AY EH | _:[I]%=AY | [I]%=IY | [IE]=IY | [I]^+:#=IH | [IR]#=AY R | [IZ]%=AY Z | [IS]%=AY Z
   [I]D%=AY | +^[I]^+=IH | [I]T%=AY | #^:[I]^+=IH | [I]^+=AY | [IR]=ER | [IGH]=AY | [ILD]=AY L D
   [IGN]_=AY N | [IGN]^=AY N | [IGN]%=AY N | [IQUE]=IY K | [I]=IH
J: [J]=JH
K: _[K]N= | [K]=K
L: [LO]C#=L OW | L[L]= | #^:[L]%=AX L | [LEAD]=L IY D | [L]=L
M: M[M]= | [MOV]=M UW V | [M]=M
N: N[N]= | E[NG]+=N JH | [NG]R=NG G | [NG]#=NG G | [NGL]%=NG G AX L | [NG]=NG | [NK]=NG K | _[NOW]_=N AW | [N]=N
O: [OF]_=AX V | [OROUGH]=ER OW | #:[OR]_=ER | #:[ORS]_=ER Z | [OR]=AO R | _[ONE]=W AH N | [OW]=OW
   _[OVER]=OW V ER | [OV]=AH V | [O]^%=OW | [O]^EN=OW | [O]^I#=OW | [OL]D=OW L | [OUGHT]=AO T
   [OUGH]=AH F | _[OU]=AW | H[OU]S#=AW | [OUS]=AX S | [OUR]=AO R | [OULD]=UH D | ^[OU]^L=AH
   [OUP]=UW P | [OU]=AW | [OY]=OY | [OING]=OW IH NG | [OI]=OY | [OOR]=AO R | [OOK]=UH K | [OOD]=UH D
   [OO]=UW | [O]E=OW | [O]_=OW | [OA]=OW | _[ONLY]=OW N L IY | _[ONCE]=W AH N S | [ON'T]=OW N T
   C[O]N=AA | [O]NG=AO | _^:[O]N=AH | I[ON]=AX N | #:[ON]_=AX N | #^[ON]=AX N | [O]ST_=OW
   [OF]^=AO F | [OTHER]=AH DH ER | [OSS]_=AO S | #^:[OM]=AH M | [O]=AA
P: P[P]= | [PH]=F | [PEOP]=P IY P | [POW]=P AW | [PUT]_=P UH T | [P]=P
Q: [QUAR]=K W AO R | [QU]=K W | [Q]=K
R: R[R]= | _[RE]^#=R IY | [R]=R
S: [SH]=SH | #[SION]=ZH AX N | [SOME]=S AH M | #[SUR]#=ZH ER | [SUR]#=SH ER | #[SU]#=ZH UW
   #[SSU]#=SH UW | #[SED]_=Z D | #[S]#=Z | [SAID]=S EH D | ^[SION]=SH AX N | [S]S= | .[S]_=Z
   #:.E[S]_=Z | #^:##[S]_=Z | #^:#[S]_=S | U[S]_=S | _:#[S]_=Z | _[SCH]=S K | [S]C+= | #[SM]=Z M
   [S]=S
T: T[T]= | _[THE]_=DH AX | [TO]_=T UW | [THAT]_=DH AE T | _[THIS]_=DH IH S | _[THEY]=DH EY | _[THERE]=DH EH R
   [THER]=DH ER | [THEIR]=DH EH R | _[THAN]_=DH AE N | _[THEM]_=DH EH M | [THESE]_=DH IY Z
   _[THEN]=DH EH N | [THROUGH]=TH R UW | [THOSE]=DH OW Z | [THOUGH]_=DH OW | _[THUS]=DH AH S | [TH]=TH
   #:[TED]_=T IH D | S[TI]#N=CH | [TI]O=SH | [TI]A=SH | [TIEN]=SH AX N | [TUR]#=CH ER | [TU]A=CH UW
   _[TWO]=T UW | [T]=T
U: _[UN]I=Y UW N | _[UN]=AH N | _[UPON]=AX P AO N | @[UR]#=UH R | [UR]#=Y UH R | [UR]=ER | [U]^_=AH
   [U]^^=AH | [UY]=AY | _G[U]#= | G[U]%= | G[U]#=W | #N[U]=Y UW | @[U]=UW | [U]=Y UW
V: [VIEW]=V Y UW | [V]=V
W: _[WERE]=W ER | [WA]S=W AA | [WA]T=W AA | [WHERE]=W EH R | [WHAT]=W AH T | [WHOL]=HH OW L
   [WHO]=HH UW | [WH]=W | [WAR]=W AO R | [WOR]^=W ER | [WR]=R | [W]=W
X: [X]=K S
Y: [YOUNG]=Y AH NG | _[YOU]=Y UW | _[YES]=Y EH S | _[Y]=Y | #^:[Y]_=IY | #^:[Y]I=IY | _:[Y]_=AY
   _:[Y]#=AY | _:[Y]^+:#=IH | _:[Y]^#=AY | [Y]=IH
Z: Z[Z]= | [Z]=Z
"""


def parse_rules():
    """The letter rules of RULES_TEXT, by the letter they begin with."""
    rules = {}
    letter = None
    for raw in RULES_TEXT.strip().splitlines():
        line = raw.strip()
        m = re.match(r"([A-Z]): (.*)", line)
        if m:
            letter, line = m.group(1), m.group(2)
        for rule in line.split(" | "):
            rule = rule.strip()
            if not rule:
                continue
            m = re.fullmatch(r"([^\[]*)\[([^\]]+)\]([^=]*)=(.*)", rule)
            if not m:
                raise ValueError("letters: cannot read the rule %r" % rule)
            left, match, right, phones = m.groups()
            left, right = left.replace("_", " "), right.replace("_", " ")
            rules.setdefault(letter, []).append((left, match, right, phones.split()))
    return rules


RULES = parse_rules()


def is_vowel(c):
    """Whether letter c is a vowel to the rules."""
    return c in VOWELS


def one(c, word, i, forward):
    """Positions after letter class c matched at word[i] (reading forward or
    backward): a list, empty if it does not match there."""
    n = len(word)
    step = 1 if forward else -1
    if c == " ":
        # The edge of a word does not use up a letter.
        return [i] if i < 0 or i >= n or word[i] == " " else []
    if i < 0 or i >= n:
        return []
    ch = word[i]
    if c == "#":
        out = []
        j = i
        while 0 <= j < n and is_vowel(word[j]):
            j += step
            out.append(j)
        return out
    if c == ":":
        out = [i]
        j = i
        while 0 <= j < n and word[j].isalpha() and not is_vowel(word[j]):
            j += step
            out.append(j)
        return out
    if c == "%":
        if not forward:
            return []
        out = []
        for suffix in SUFFIXES:
            k = i + len(suffix)
            if word[i:k] == suffix and (k >= n or not word[k].isalpha()):
                out.append(k)
        return out
    if c in "&@":
        # Two letters count as one: CH and SH, or TH CH SH.
        pairs = ("CH", "SH") if c == "&" else ("TH", "CH", "SH")
        out = []
        two = word[i:i + 2] if forward else word[i - 1:i + 1]
        if two in pairs:
            out.append(i + 2 * step)
        if ch in ("SCGZXJ" if c == "&" else "TSRDLZNJ"):
            out.append(i + step)
        return out
    if c == "^":
        ok = ch.isalpha() and not is_vowel(ch)
    elif c == ".":
        ok = ch in VOICED
    elif c == "+":
        ok = ch in "EIY"
    else:
        ok = ch == c
    return [i + step] if ok else []


def matches(pattern, word, i, forward):
    """Whether the whole pattern matches word from position i on (forward) or
    from i back (backward), trying every length of the classes that take
    more than one letter."""
    if not pattern:
        return True
    c, rest = (pattern[0], pattern[1:]) if forward else (pattern[-1], pattern[:-1])
    return any(matches(rest, word, j, forward) for j in one(c, word, i, forward))


def match_left(pattern, word, end):
    """Whether `pattern` matches the letters just before word[end]."""
    return matches(pattern, word, end - 1, False)


def match_right(pattern, word, start):
    """Whether `pattern` matches the letters from word[start] on."""
    return matches(pattern, word, start, True)


def guess(word):
    """CMU phonemes for a word (lower or upper case), with stress on the first
    full vowel."""
    letters = re.sub(r"[^A-Z']", "", word.upper())
    padded = " " + letters + " "
    out = []
    i = 1
    while i < len(padded) - 1:
        ch = padded[i]
        if ch == "'":
            i += 1
            continue
        for left, match, right, phones in RULES.get(ch, [("", ch, "", [])]):
            if padded[i:i + len(match)] != match:
                continue
            if left and not match_left(left, padded, i):
                continue
            if right and not match_right(right, padded, i + len(match)):
                continue
            out.extend(phones)
            i += len(match)
            break
        else:
            i += 1
    stressed = False
    result = []
    for p in out:
        if p in ("AA", "AE", "AH", "AO", "AW", "AY", "EH", "ER", "EY", "IH", "IY", "OW", "OY", "UH", "UW"):
            result.append(p + ("1" if not stressed else "0"))
            stressed = True
        elif p == "AX":
            result.append("AH0")
        else:
            result.append(p)
    if not stressed:
        result = [p + "1" if p in ("AH0",) else p for p in result]
    return result or ["AH0"]
