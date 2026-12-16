"""python -m sayso "some text"    -> the StageResult, as JSON on stdout
python -m sayso --eval           -> the accuracy table
"""

from __future__ import annotations

import argparse
import json
import sys

from .api import run


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="python -m sayso",
        description="Verbalise text for a speech front end, and say what was decided.",
    )
    parser.add_argument("text", nargs="*", help="the text to verbalise")
    parser.add_argument(
        "--eval", action="store_true",
        help="score the hand-checked telephone cases and print the accuracy table",
    )
    parser.add_argument(
        "--style", default="phone", choices=("phone", "plain"),
        help='"phone" gives the reading a voice does, "plain" the one a page does',
    )
    parser.add_argument(
        "--direction", default="tts", choices=("tts", "itn"),
        help="verbalise, or read spoken text back into written form",
    )
    parser.add_argument(
        "--date-order", default="canonical", choices=("canonical", "preserve"),
        help="whether a date is spoken in the order it was written",
    )
    parser.add_argument(
        "--domain", default="general", choices=("general", "sales"),
        help="also read the figures a salesperson says; ITN only",
    )
    parser.add_argument(
        "--indent", type=int, default=2,
        help="JSON indent; 0 for one document per line",
    )
    args = parser.parse_args(argv)

    if args.eval:
        # Imported here so that the ordinary path does not pay for reading the
        # case file.
        from .evaluate import report
        print(report())
        return 0

    if not args.text:
        parser.error("give some text to verbalise, or --eval")

    result = run(
        " ".join(args.text),
        style=args.style,
        direction=args.direction,
        date_order=args.date_order,
        domain=args.domain,
    )
    print(json.dumps(result, indent=args.indent or None, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main())
