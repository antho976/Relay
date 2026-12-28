"""words.py: every message handed to star_fail (STOP and TOLD hand theirs on) uses only what star/room.c `put_how` knows: %s %t %q %v %y %i %g %e %%.
No compiler looks at these, and one it does not know stops the program instead of telling a mistake: `%d` was in seven of clay's."""
import glob, re, sys
bad = 0
for f in sorted(glob.glob("*/*.c")):
    s = open(f, encoding="utf-8").read()
    for m in re.finditer(r"\b(star_fail|star_fail_in|fail_at|STOP|TOLD)\(", s):
        i, depth, text = m.end(), 1, ""
        while depth and i < len(s):
            c = s[i]
            if c == '"':
                j = i + 1
                while s[j] != '"': j += 2 if s[j] == "\\" else 1
                if depth == 1: text += s[i + 1:j]
                i = j
            elif c == "'": i += 3 if s[i + 1] == "\\" else 2
            elif c in "([{": depth += 1
            elif c in ")]}": depth -= 1
            i += 1
        for w in re.findall(r"%(.?)", text):
            if w not in "stqvyige%" or not w: print(f"{f}:{s[:m.start()].count(chr(10)) + 1}: %{w} is no word of star_fail: {text[:90]}"); bad = 1
sys.exit(bad)
