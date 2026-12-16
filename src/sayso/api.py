"""The pipeline contract's stage API.

    run(text, style="phone") -> StageResult

One function, a plain JSON-serialisable dict out, no custom classes, per the
contract every stage in the front end is written against.

The whole of the returned document is built by the C++ side, which is
deliberate. `decisions` and their `alternatives` are readings off the
classifier's lattice, and their scores are the tropical-semiring costs that
chose between them; rebuilding any of that here would mean a second copy of the
weighting scheme, drifting against weights.h. The binary prints the document and
this module parses it.
"""

from __future__ import annotations

import json
import subprocess
from typing import Any, Dict

from . import binary

StageResult = Dict[str, Any]

STAGE = "sayso"

STYLES = ("phone", "plain")

#: Sayso reads text forwards for TTS and the same machines backwards for
#: inverse normalisation. The contract only describes the forward stage; `itn`
#: is available through `direction` for callers who want the other one.
DIRECTIONS = ("tts", "itn")

#: Which vocabulary of spoken number shapes the caller is handing Sayso.
#: "sales" additionally reads the figures a salesperson says and a page never
#: writes -- "two fifty a month" as "$250 a month" -- in the ITN direction
#: only. It is opt-in because the shapes are genuinely ambiguous outside a
#: sales call; see domain.h and the README's Sales speech section.
DOMAINS = ("general", "sales")


def run(text: str, **opts: Any) -> StageResult:
    """Verbalise `text` and report what was decided along the way.

    Options:
        style       "phone" (default) or "plain". Phone style asks for the
                    reading a voice gives a form rather than the one a page
                    does: "four ninety-nine", not "four dollars and ninety-nine
                    cents", and a long digit string said one digit at a time.
        direction   "tts" (default) or "itn".
        date_order  "canonical" (default) or "preserve".
        domain      "general" (default) or "sales". Sales reads elided spoken
                    figures back into prices, and does nothing in the forward
                    direction.
    """
    style = opts.pop("style", "phone")
    direction = opts.pop("direction", "tts")
    date_order = opts.pop("date_order", "canonical")
    domain = opts.pop("domain", "general")
    if opts:
        raise TypeError(f"unexpected options: {', '.join(sorted(opts))}")
    if style not in STYLES:
        raise ValueError(f"style must be one of {STYLES}, not {style!r}")
    if direction not in DIRECTIONS:
        raise ValueError(f"direction must be one of {DIRECTIONS}, not {direction!r}")
    if domain not in DOMAINS:
        raise ValueError(f"domain must be one of {DOMAINS}, not {domain!r}")

    # A newline would be read as a second sentence, and a carriage return would
    # reach the tokeniser as a character of one. The contract passes a single
    # utterance, so anything vertical is folded to a space rather than refused.
    line = " ".join(text.splitlines()) if text else ""

    command = [
        str(binary.find()),
        "normalize",
        "--direction", direction,
        "--style", style,
        "--date-order", date_order,
        "--domain", domain,
        "--json",
    ]
    completed = subprocess.run(
        command, input=line + "\n", capture_output=True, text=True, timeout=120
    )
    if completed.returncode != 0:
        raise RuntimeError(
            f"sayso exited {completed.returncode}: {completed.stderr.strip()}"
        )
    payload = completed.stdout.strip()
    if not payload:
        raise RuntimeError("sayso produced no output")
    result: StageResult = json.loads(payload)
    return result
