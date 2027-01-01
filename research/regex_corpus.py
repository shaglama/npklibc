"""Compare overall POSIX match spans using independent substring enumeration."""
import argparse
from collections import Counter
from pathlib import Path
from random import Random
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c


# Build the language alongside the expression. No regex engine is needed
# for the expected result. No word longer than five can contribute to a
# shorter concatenation, so every intermediate set has at most 63 words.
def concat(left, right):
    return {a+b for a in left for b in right if len(a)+len(b)<=5}


def repeat(unit, suffix):
    if not suffix:
        return unit
    # For '*' and '+' there are at most five nonempty factors. If a
    # factor can be empty, two copies already suffice for the lower bound.
    low, high = {"*":(0,5), "+":(1,5), "?":(0,1), "{0,2}":(0,2), "{1,2}":(1,2),
                 "{2}":(2,2), "{2,}":(2,5)}[suffix]
    power = {""}
    out = {""} if not low else set()
    for n in range(1,high+1):
        power = concat(power,unit)
        if n>=low:
            out.update(power)
    return out


def patterns():
    rng = Random(705)
    pick = rng.choice

    def sequence(depth):
        s, accepted = "", {""}
        for _ in range(pick([1,1,2,2,3,4])):
            if depth and rng.random()<0.35:
                body, unit = sequence(depth-1)
                if rng.random()<0.6:
                    other, alternate = sequence(depth-1)
                    body += "|"+other
                    unit |= alternate
                atom = "("+body+")"
            else:
                atom = pick(["a","a","b","[ab]","[^b]","[[:alpha:]]","."])
                unit = {"a"} if atom in ("a","[^b]") else {"b"} if atom=="b" else {"a","b"}
            suffix = pick(["","","","","*","+","?","{0,2}","{1,2}","{2}","{2,}"])
            s += atom+suffix
            accepted = concat(accepted,repeat(unit,suffix))
        return s, accepted

    result = {}
    while len(result)<4096:
        head = pick(["","","","^"])
        body, accepted = sequence(2)
        p = head+body+pick(["","","","$"])
        if len(p)<126:
            result[p] = accepted
    return result


def spans(pattern, accepted, words):
    start = pattern.startswith("^")
    end = pattern.endswith("$")
    for word in words:
        starts = [0] if start else range(len(word)+1)
        for i in starts:
            ends = [len(word)] if end else range(len(word),i-1,-1)
            j = next((j for j in ends if word[i:j] in accepted), None)
            if j is not None:
                yield f"{i}{j}".encode()
                break
        else:
            yield b"--"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--suite", action="store_true", help="include the O2 npkcee caller from a sister build")
    args = parser.parse_args()
    root = Path("build/regex-corpus")
    root.mkdir(parents=True, exist_ok=True)
    exprs = patterns()
    data = ("\n".join(exprs)+"\n").encode()
    (root/"patterns").write_bytes(data)
    words = ["".join("ab"[int(bit)] for bit in bin(k)[3:][::-1]) for k in range(1,64)]
    targets = [("glibc","gcc"),("musl","gcc"),("npklibc","gcc")]
    if args.suite:
        targets.append(("npklibc","npkcee"))
    rows = {}
    for lib,cc in targets:
        name = f"{lib}-{cc}"
        exe = root/name
        compile_c("research/regex_corpus.c",exe,lib,cc=cc)
        raw = subprocess.check_output([exe],input=data,timeout=90,env={"LC_ALL":"C"})
        exe.with_suffix(".spans").write_bytes(raw)
        rows[name] = raw.splitlines()
        if len(rows[name])!=len(exprs) or any(len(row)!=2*len(words) for row in rows[name]):
            raise SystemExit(f"{name} incomplete span transcript")

    errors = Counter()
    examples = {}
    for i,pattern in enumerate(exprs):
        expected = b"".join(spans(pattern,exprs[pattern],words))
        for name,results in rows.items():
            if results[i]==expected:
                continue
            for j,word in enumerate(words):
                got, want = results[i][2*j:2*j+2], expected[2*j:2*j+2]
                if got!=want:
                    errors[name] += 1
                    if name not in examples or len(pattern)<len(examples[name][0]):
                        examples[name] = (pattern,word,got,want)
    print(f"{len(exprs)} expressions x {len(words)} words")
    for name in rows:
        print(f"{name} {errors[name]} differing spans", examples.get(name,""))
    if any(errors[name] for name in rows if name.startswith("npklibc-")):
        raise SystemExit("npklibc span mismatch")


if __name__=="__main__":
    main()
