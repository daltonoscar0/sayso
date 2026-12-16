#pragma once
// Sales speech: the number shapes a salesperson says and a page never writes.
//
//   "two fifty a month"              -> "$250 a month"
//   "we can do it for twelve four"   -> "we can do it for $12400"
//   "twenty two hundred square feet" -> "2200 sq ft"
//   "about two grand off"            -> "about $2000 off"
//
// Opt-in and one-directional: reachable only under Domain::Sales and only in
// the ITN direction. See domain.h for why it is not the default.
//
// ---- Two halves, and why there are two --------------------------------------
//
// The grammar below reads the *figure*. That part needs nothing new: a
// hundreds compound, a pair with the scale word left out, a dictated telephone
// number, all written in the same algebra as every other grammar here and all
// inverted from one machine exactly as the rest are.
//
// What a figure *means* is not in the figure. "two fifty" is $250 in a quote
// and ten to three on a calendar, and the evidence is in the words beside it:
// "a month", "down", "off" say money. There is no table of clock cues to go
// with them, and there does not need to be one -- a figure with no price cue
// anywhere is left to the general grammars, which read "meet me at two fifty"
// as a clock already. A Sayso grammar sees only its own span, so the cue that
// *is* read goes *inside* the span -- the answer
// ADDRESS and NAME already give, for the same reason, by claiming the street
// name in front of the suffix and the surname behind the title. A cued branch
// reads the cue, and the classifier's lattice prices it against TIME and
// CARDINAL exactly as it prices MONEY against CARDINAL. Nothing new is needed
// anywhere for that either.
//
// One thing is left over, and it is what resolve_sales() below is for. Where
// the cues conflict or run out, the right answer is not a cheaper reading but
// *no* reading: a wrong price is worse than an unformatted one, so the span
// has to come back as the words that were said, with both candidates named.
// A best-path decoder cannot decline. It returns the cheapest path and has no
// way to say "these two are too close to call", and the costs that would say
// so are gone by the time a Segment exists. So the refusal is a pass over the
// finished segments, reading the alternatives the lattice already recorded.
// It is small, it adds no state, and it is the only piece of this feature that
// is not a transducer.
#include <string>
#include <vector>

#include "classify.h"
#include "wfst.h"

namespace sayso {

// The figure, its cue, and the unit or currency word behind it.
const Cascade& sales_grammar();

// The dollars-and-cents reading of an elided pair: "fourteen ninety nine" as
// $14.99 rather than $1499.
//
// Its own grammar, and therefore its own registry entry, because a grammar
// answers once per span -- apply_prefixes returns the best path for a prefix,
// not every path -- so two readings of one span need two entries. Registered
// at kSalesCentsEntry, a hair above the integer reading, so the integer wins
// the lattice; which of them wins does not matter, since every span this
// grammar reads is a span the other reads too, and resolve_sales() refuses the
// pair whichever way round they arrive.
const Cascade& sales_cents_grammar();

// Refuse the spans whose cues do not settle them, in place.
//
// Three things get refused. A figure with two sales readings of the same span
// ("fourteen ninety nine a month" is $14.99 and $1499 and nothing chooses); a
// figure under a *weak* cue that is also a well-formed clock time ("we can do
// it for eight thirty"); and a figure that continues a number already being
// said ("a hundred and fifty grand"), whose evidence sits two tokens outside
// any span a sales branch can claim. A strong cue settles its figure on its
// own: nothing but money is quoted per month.
//
// A refused segment keeps its own words as its output and carries the readings
// it declined in Segment::candidates, which is what --explain prints.
void resolve_sales(const std::vector<Token>& tokens,
                   std::vector<Segment>& segments,
                   const std::vector<Reading>& considered);

}  // namespace sayso
