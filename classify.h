#pragma once
// CLASSIFY: tag token spans with a semiotic class.
//
// The stage is a weighted FST over token positions. States are the n+1 token
// boundaries of a sentence; an arc from i to j either leaves token i alone
// (PLAIN, priced per character) or claims tokens [i, j) for a class, priced
// at that class's entry cost plus the cost the class grammar assigns to the
// span. Every path covers the whole sentence, so the costs are directly
// comparable and best-path decoding gives longest-match/lowest-cost tagging
// without a separate longest-match rule: a long span is expensive to skip and
// cheap to claim.
//
// Both directions use the same lattice. Only the orientation of the class
// grammars changes, written->spoken for TTS, invert() of the very same
// machines for ITN.
#include <string>
#include <vector>

#include "../Scalpel/token.h"
#include "dates.h"
#include "domain.h"
#include "style.h"
#include "wfst.h"

namespace sayso {

// SALES and AMBIGUOUS are reachable only under Domain::Sales and only in ITN;
// see domain.h and sales.h. AMBIGUOUS is not a grammar at all -- no registry
// entry carries it -- it is what a span becomes when the evidence does not
// settle it, and its output is always the words that were said.
enum class SemioticClass {
    PLAIN, CARDINAL, ORDINAL, DECIMAL, FRACTION, MONEY, MEASURE, DATE, TIME, DECADE, ABBREV, LETTERS, RANGE, TELEPHONE,
    ADDRESS, STATE, PHONE, NAME, SALES, AMBIGUOUS
};
const char* class_name(SemioticClass c);

enum class Direction { TTS, ITN };

struct Segment {
    SemioticClass type = SemioticClass::PLAIN;
    size_t begin = 0, end = 0;  // token indices, half-open
    size_t start_byte = 0, end_byte = 0;
    std::string source;
    std::string output;
    float cost = 0.0f;
    // The readings an AMBIGUOUS span was left alone rather than choose between.
    // Empty on every other segment, and only ever filled in the sales domain.
    std::vector<std::string> candidates;
};

// One reading a grammar offered for one span, whether or not it won.
//
// CLASSIFY weighs every (span, class) pair it can parse and keeps the cheapest
// cover of the sentence; the rest are discarded on the way out. They are what
// the pipeline contract calls `alternatives`, and they exist nowhere but inside
// the lattice, so classify() hands them back when asked. The costs are the same
// ones that did the deciding, which is the only reason a caller can rank them.
struct Reading {
    SemioticClass type = SemioticClass::PLAIN;
    size_t begin = 0, end = 0;  // token indices, half-open
    size_t start_byte = 0, end_byte = 0;
    std::string output;
    float cost = 0.0f;
};

// A class grammar, always oriented written->spoken; classify() applies the
// cascade in reverse when asked for ITN.
//
// `speaking_only` marks the classes that must not be read backwards. This is
// not a second grammar and not a weakening of the one-grammar rule, the
// machine is still written once and still inverted for everything else. It
// records that a *class* is one-directional: expanding "St" to "saint" is
// normalisation, contracting "saint" to "St" is not, and no weight can express
// that difference here. PLAIN is priced per character, so a five-letter word
// costs 5.0 against a class entry cost of 0.05; a lexical class can always
// outbid leaving the word alone, whichever way it is pointing.
//
// Only classes whose written side is drawn from ordinary English need it.
// Every numeric class stays bidirectional, because there a plain numeral is
// already the cheaper written form and the weights settle it.
struct Grammar {
    SemioticClass type;
    const Cascade* grammar;
    float entry_cost;
    bool speaking_only = false;
    // Whether this grammar wants the span with its case intact.
    //
    // CLASSIFY folds case before a grammar sees a span, because the spoken
    // side is lowercase by construction and almost every written form Sayso
    // produces has no letters in it. LETTERS is the exception: "US" is an
    // acronym and "us" is a pronoun, and nothing but the capital tells them
    // apart. It is one flag rather than a second pipeline, the same span,
    // interned twice.
    bool wants_case = false;
    // The mirror of `speaking_only`, and the same argument run the other way.
    // A class here must not be read *forwards*: the sales grammar reads elided
    // speech back into figures, and there is no corresponding verbalisation,
    // since nothing about "$250" says a voice elided anything. Style already
    // covers the reading a voice gives a written amount.
    bool writing_only = false;
};
// The registry depends on the date option, the style option and the domain,
// each of which selects between two cascades that share their machinery.
// Everything else in it is shared across all eight.
const std::vector<Grammar>& grammars(
    DateSpeech speech = DateSpeech::Canonical, Style style = Style::Plain,
    Domain domain = Domain::General);

// `considered`, when given, receives every reading the lattice weighed, in the
// order they were offered. Collecting them costs a copy per candidate arc and
// is off by default, since the pipeline never wants them -- except in the sales
// domain, where resolve_sales() reads the alternatives to decide what to refuse.
std::vector<Segment> classify(const std::string& input,
                              const std::vector<Token>& tokens, Direction dir,
                              DateSpeech speech = DateSpeech::Canonical,
                              Style style = Style::Plain,
                              Domain domain = Domain::General,
                              std::vector<Reading>* considered = nullptr);

// Longest span, in tokens, a class may claim. The two directions differ by a
// lot. The longest written span is "$1,234,567.89" at eight tokens. The
// longest spoken one is a spelled-out amount, and its length depends on
// whether its compounds are hyphenated, speech recognisers do not hyphenate,
// so ITN sees the long form: "nine hundred ninety nine billion ... nine
// hundred ninety nine dollars and ninety nine cents" is twenty-four tokens.
//
// Both caps are affordable because CLASSIFY runs each grammar once per span
// *start* rather than once per span (see Cascade::apply_prefixes), so cost
// grows with the longest span a grammar can actually match, not with the cap.
constexpr size_t kMaxWrittenSpanTokens = 10;
constexpr size_t kMaxSpokenSpanTokens = 24;
inline size_t max_span_tokens(Direction dir) {
    return dir == Direction::TTS ? kMaxWrittenSpanTokens : kMaxSpokenSpanTokens;
}

}  // namespace sayso
