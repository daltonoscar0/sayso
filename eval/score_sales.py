#!/usr/bin/env python3
"""Score the sales domain against a TSV of spoken/expected pairs.

    ./eval/score_sales.py cases.tsv

Each line is `spoken<TAB>expected`. Blank lines and lines starting with `#` are
skipped, as are lines with fewer than two fields, so a file may carry comments
and a trailing class or note column the way tests/data/phone_cases.tsv does.

The whole file goes through one `sayso normalize --direction itn --domain
sales`, because building the grammars is most of what a single call costs and a
case file is the one input where that shows.

What it prints, beyond the count:

Every miss, and then the misses split in two. A **wrong price** is a miss where
Sayso produced a figure that is not the one expected -- it committed, and it
committed to the wrong thing. A **miss left alone** is one where it declined,
leaving the words as they were said or writing the general reading. The
distinction is the whole point of the split: the sales domain is built on the
rule that a wrong price is worse than an unformatted one, so the second number
can be traded for coverage and the first cannot. A run with more wrong prices
than the last one is a regression even if its total is higher.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SAYSO = os.path.join(HERE, os.pardir, "sayso")

# A written money figure: what "committed to a price" means on the output side.
PRICE = re.compile(r"\$[0-9][0-9.,]*")


def read_cases(path):
    cases = []
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            fields = line.split("\t")
            if len(fields) < 2 or not fields[0].strip() or not fields[1].strip():
                print(f"{path}:{number}: not a spoken/expected pair, skipped",
                      file=sys.stderr)
                continue
            cases.append((fields[0].strip(), fields[1].strip()))
    return cases


def normalize_all(spoken):
    if not os.path.exists(SAYSO):
        sys.exit(f"no binary at {SAYSO}; run `make` first")
    # One process for the whole file: one document per line in, one line out.
    result = subprocess.run(
        [SAYSO, "normalize", "--direction", "itn", "--domain", "sales"],
        input="\n".join(spoken) + "\n", capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(f"sayso exited {result.returncode}: {result.stderr.strip()}")
    out = result.stdout.split("\n")
    if out and out[-1] == "":
        out.pop()
    if len(out) != len(spoken):
        sys.exit(f"sayso returned {len(out)} lines for {len(spoken)} inputs")
    return out


def main(argv):
    if len(argv) != 2:
        sys.exit("usage: score_sales.py CASES.tsv\n"
                 "  each line: spoken<TAB>expected")
    cases = read_cases(argv[1])
    if not cases:
        sys.exit(f"no cases in {argv[1]}")
    outputs = normalize_all([spoken for spoken, _ in cases])

    correct, misses = 0, []
    for (spoken, expected), got in zip(cases, outputs):
        if got == expected:
            correct += 1
            continue
        # A wrong price, or a figure left alone. Comparing the *sets* of figures
        # rather than the strings is what separates the two: a row that differs
        # only in its wording is still a miss, but it is not a wrong price.
        wrong_price = bool(set(PRICE.findall(got)) - set(PRICE.findall(expected)))
        misses.append((spoken, expected, got, wrong_price))

    total = len(cases)
    wrong_prices = sum(1 for m in misses if m[3])

    if misses:
        print(f"{len(misses)} miss{'' if len(misses) == 1 else 'es'}:\n")
        width = max(len(spoken) for spoken, _, _, _ in misses)
        for spoken, expected, got, wrong_price in misses:
            print(f"  {'PRICE' if wrong_price else 'LEFT '}  {spoken:<{width}}")
            print(f"         {'':<{width}}  got  {got}")
            print(f"         {'':<{width}}  want {expected}")
        print()

    print(f"{correct}/{total} correct ({100.0 * correct / total:.1f}%)")
    print(f"{wrong_prices} of {len(misses)} misses are a confident wrong price; "
          f"{len(misses) - wrong_prices} left the words alone")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
