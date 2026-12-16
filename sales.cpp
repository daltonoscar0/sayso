#include "sales.h"

#include <algorithm>
#include <string>
#include <vector>

#include "measures.h"
#include "numbers.h"
#include "text.h"
#include "weights.h"

namespace sayso {

namespace {

const char* kUnits[10] = {"zero", "one", "two",   "three", "four",
                          "five", "six", "seven", "eight", "nine"};
const char* kTeens[10] = {"ten",     "eleven",  "twelve",    "thirteen", "fourteen",
                          "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"};
const char* kTens[10] = {"", "", "twenty", "thirty", "forty",
                         "fifty", "sixty", "seventy", "eighty", "ninety"};

std::string digit(int d) { return std::string(1, static_cast<char>('0' + d)); }
std::string two_digits(int n) { return digit(n / 10) + digit(n % 10); }

// Left unhyphenated; the hyphenator stage joins "ninety" to "nine".
std::vector<std::string> cardinal_words(int n) {
    if (n < 10) return {kUnits[n]};
    if (n < 20) return {kTeens[n - 10]};
    if (n % 10 == 0) return {kTens[n / 10]};
    return {kTens[n / 10], kUnits[n % 10]};
}

// ---- the figures ------------------------------------------------------------

// "fifteen hundred" -> 1500, "twenty two hundred" -> 2200, "twenty two hundred
// fifty" -> 2250.
//
// English counts in hundreds well past a thousand whenever the leading pair is
// sayable: a page writes 1500 and a voice says "fifteen hundred". The shape is
// exactly the cardinal grammar's three-digit branch with a two-digit lead in
// place of a one-digit one, so it is written the same way, and the remainder
// after "hundred" is the same optional two-digit tail.
//
// This is the one sales figure that needs no cue at all. "twenty two hundred"
// has no reading a salesperson did not mean, which is not true of any other
// branch in this file.
Wfst hundreds_compound() {
    const NumberParts& p = number_parts();
    Wfst remainder = union_of({chars_in("00"),
                               concat_of({chars_in("0"), p.unit_nz}),
                               p.two_digit_nz});
    return concat_of({p.two_digit_nz, words_out({"hundred"}), remainder});
}

// "twelve four" -> 12400: thousands and hundreds with both scale words left
// out.
//
// A lone digit after a pair is hundreds and not units, because 1204 already has
// a spoken form and it is "twelve oh four". That is what makes this shape safe
// without a strong cue: nothing else in English is said this way.
Wfst thousands_hundreds() {
    const NumberParts& p = number_parts();
    return concat_of({p.two_digit_nz, p.unit_nz, chars_in("00")});
}

// "two fifty" -> 250, "fourteen ninety nine" -> 1499: a hundreds figure with
// "hundred" left out.
//
// The riskiest shape here and the one the cues exist for. Read backwards it is
// also a clock ("two fifty" is 2:50), a year ("nineteen ninety nine" is 1999)
// and two separate numbers, and the words say nothing about which.
Wfst elided_pair() {
    const NumberParts& p = number_parts();
    return concat_of({union_of({p.unit_nz, p.two_digit_nz}), p.two_digit_nz});
}

// "fourteen ninety nine" -> 14.99, the other reading of the same two words.
//
// Offered only where the cents are not a round ten, and that exclusion is the
// judgement this file turns on. "$14.99" has one spoken form and a salesperson
// says it constantly. "$2.50" has two, and the other one -- "two dollars
// fifty" -- is the one that says so, which leaves a bare "two fifty" to mean
// $250. The price is a real one: a genuine $2.50 said as "two fifty" is
// written $250, and the README lists it as a limitation rather than hiding it.
//
// Every word sequence this reads is also an elided_pair(), which is what makes
// it safe to offer at all: the pair is always found, so the span is always
// refused rather than decided. Nothing here can produce a confident $14.99.
Wfst cents_pair() {
    const NumberParts& p = number_parts();
    std::vector<Wfst> cents;
    for (int c = 11; c <= 99; ++c) {
        if (c % 10 == 0) continue;
        cents.push_back(rule(two_digits(c), cardinal_words(c)));
    }
    return concat_of({union_of({p.unit_nz, p.two_digit_nz}), chars_in("."),
                      union_of(cents)});
}

// The figures no existing class can read, priced against each other.
Wfst sales_shapes() {
    return union_of({
        hundreds_compound(),
        reweight(thousands_hundreds(), kSalesThousandsHundreds),
        reweight(elided_pair(), kSalesElidedPair),
    });
}

// What a quoted price may be: an ordinary cardinal up to 999,999, plus the
// shapes above.
//
// Bounded deliberately. This machine is concatenated into two branches, one for
// a cue in front of the figure and one for a cue behind it, and the twelve-digit
// cardinal machine is not worth two copies to read a price nobody says out loud.
// Six digits covers every figure a salesperson quotes; past that the ordinary
// classes read it and the cue is only decoration.
Wfst priced_amount() {
    const NumberParts& p = number_parts();
    return union_of({
        p.lead3,
        concat_of({p.lead3, words_out({"thousand"}), p.padded3}),
        sales_shapes(),
    });
}

// The same, from a hundred up. What kDiscountAfter will take.
Wfst large_amount() {
    const NumberParts& p = number_parts();
    return union_of({
        p.three_nz,
        concat_of({p.lead3, words_out({"thousand"}), p.padded3}),
        sales_shapes(),
    });
}

// ---- the cues ---------------------------------------------------------------
//
// Cues, not phrases. Nothing in these tables is a whole utterance; each entry
// is the few words that attach to a figure, and the figure itself is read by
// the machinery above, so "two fifty a month" and "nine hundred eighty a month"
// are the same branch.
//
// Strength is the only structure, and it is a claim about English rather than
// about these particular strings. A *strong* cue settles its figure on its own,
// because nothing but money is quoted per month, taken off, or put down. A
// *weak* one only suggests, because the same sentence reads as a calendar: "we
// can do it for eight thirty" is a price and an appointment in equal measure.
// resolve_sales() refuses a weak cue over a figure that is also a clock time
// instead of guessing.

// Cues that take any figure at all, because a rate or a per-unit price is
// money whatever its size: "nine a month" and "nine hundred a month" are both
// prices.
const char* const kStrongAfter[] = {
    " a month", " per month", " a week", " per week", " a year", " per year",
    " monthly", " a day", " per day", " each", " apiece", " a head",
    " out the door", " installed", " delivered",
};

// Cues that are also ordinary English particles, and so take only a figure
// large enough to be the thing they mark.
//
// "off" marks a discount and "down" a deposit, and both also finish "take two
// off the top" and "put two down for me", where the figure is a count. A
// confident wrong price is the worst thing this feature can produce, so the
// two cues get a figure of three digits or more and nothing smaller, which is
// structure rather than a weight: "$2 off" has to be *absent*, and a path that
// is merely expensive is still a path. The price of the rule is "twenty off",
// which stays twenty; an unformatted figure is the error worth having.
const char* const kDiscountAfter[] = {
    " off", " down",
};

// Strong because each of these takes a figure that can only be money. "that
// is" and "the price is" are not here and were: a figure behind a bare copula
// is anything at all, and a cue that general is a cue that decides nothing.
const char* const kStrongBefore[] = {
    "comes out to ", "comes to ", "works out to ", "goes for ", "sells for ",
    "priced at ", "runs you ", "that will be ", "a total of ",
};

// "for" and nothing else, in two of the ways it is said. Weak because a figure
// behind "for" is as often a time, a count or a duration as a price, which is
// also why the weak branch reads only the sales shapes: "for two hundred
// people" must stay two hundred people, and it does, because an ordinary
// cardinal has no parse on this branch.
const char* const kWeakBefore[] = {
    "do it for ", "give it to you for ", "for ",
};

// A cue reads as itself, give or take the space that joins it to the figure.
// Splitting the written phrase on its spaces is what keeps the tables one
// column wide instead of two, and keeps the two tapes from disagreeing.
Wfst cue(const std::string& phrase) {
    std::vector<std::string> spoken;
    std::string current;
    for (char c : phrase) {
        if (c != ' ') { current += c; continue; }
        if (!current.empty()) spoken.push_back(current);
        current.clear();
    }
    if (!current.empty()) spoken.push_back(current);
    return transducer(chars_of(phrase), words_of(spoken));
}

template <size_t N>
Wfst any_cue(const char* const (&table)[N]) {
    std::vector<Wfst> parts;
    for (const char* phrase : table) parts.push_back(cue(phrase));
    return union_of(parts);
}

// A figure with its currency symbol and a cue on one side of it.
//
// Three branches rather than one with the cue optional on both sides, because
// "at least one cue" is not something a weight can say: a path with no cue at
// all has to be absent, not dear, and absence is structure.
std::vector<Wfst> cued(const Wfst& amount, const Wfst& large, const Wfst& weak) {
    Wfst dollar = chars_in("$");
    return {
        concat_of({dollar, amount, any_cue(kStrongAfter)}),
        concat_of({dollar, large, any_cue(kDiscountAfter)}),
        concat_of({any_cue(kStrongBefore), dollar, amount}),
        concat_of({any_cue(kWeakBefore), dollar, weak}),
    };
}

// ---- a dictated telephone number --------------------------------------------

// Ten digits said one at a time.
//
// PHONE is speaking-only for a reason that holds: the grouping is lost in
// speech, so "five five five one two one two" is as much 5551212 as 555-1212
// and the class cannot choose. Ten digits is the one length where it can. A
// North American number is three, three and four, nothing else is written that
// way, and a salesperson reading a number down the phone says all ten. So this
// is the one shape the sales grammar offers an inverse for, and the reason it
// is here rather than a flag on phones.cpp is that the rest of that grammar
// still cannot be read backwards.
Wfst dictated_phone() {
    std::vector<Wfst> alternatives;
    for (int d = 1; d <= 9; ++d) alternatives.push_back(rule(digit(d), {kUnits[d]}));
    // "oh" is what a voice says and "zero" and "o" are what it sometimes says;
    // all three read, and the written side is a nought regardless.
    alternatives.push_back(rule("0", {"oh"}));
    alternatives.push_back(rule("0", {"zero"}, kSalesSlangPenalty));
    alternatives.push_back(rule("0", {"o"}, kSalesSlangPenalty));
    Wfst spoken = union_of(alternatives);

    std::vector<Wfst> parts;
    for (int i = 0; i < 3; ++i) parts.push_back(spoken);
    parts.push_back(chars_in("-"));
    for (int i = 0; i < 3; ++i) parts.push_back(spoken);
    parts.push_back(chars_in("-"));
    for (int i = 0; i < 4; ++i) parts.push_back(spoken);
    return concat_of(parts);
}

// ---- the grammars -----------------------------------------------------------

Wfst build_sales() {
    const NumberParts& p = number_parts();
    Wfst shapes = sales_shapes();

    std::vector<Wfst> branches{
        // A hundreds compound on its own; see hundreds_compound().
        hundreds_compound(),
        // The same figure with a unit behind it. The tails come from
        // measures.cpp rather than from a second copy of its table.
        concat_of({shapes, measure_plural_tails_fst()}),
        // ... or with the currency word behind it, which is MONEY's own cue and
        // the reason this branch exists: "fifteen hundred dollars" is a price
        // whose figure the currency grammar cannot parse.
        concat_of({chars_in("$"), shapes,
                   union_of({words_out({"dollars"}),
                             words_out({"bucks"}, kSalesSlangPenalty)})}),
        // "two grand". The word is the cue, the figure and the scale all at
        // once, which is why it needs nothing else beside it.
        concat_of({chars_in("$"), p.lead3, rule("000", {"grand"})}),
        dictated_phone(),
    };
    for (const Wfst& branch : cued(priced_amount(), large_amount(), shapes))
        branches.push_back(branch);

    return connect(hyphenated(union_of(branches)));
}

Wfst build_sales_cents() {
    std::vector<Wfst> branches;
    Wfst cents = cents_pair();
    for (const Wfst& branch : cued(cents, cents, cents)) branches.push_back(branch);
    return connect(hyphenated(union_of(branches)));
}

// ---- the refusal ------------------------------------------------------------

// The "$1499" or "$14.99" inside a reading: the part a listener would have had
// to choose between, with the cue it came wrapped in left off.
//
// A candidate is shown to someone deciding what was meant, and "do it for $830"
// and "8:30" are not two readings of the same thing to look at, they are a
// sentence and a figure. Reporting the figures makes the choice legible.
std::string figure_in(const std::string& reading) {
    size_t at = reading.find('$');
    if (at == std::string::npos) return reading;
    size_t end = at + 1;
    while (end < reading.size() &&
           ((reading[end] >= '0' && reading[end] <= '9') || reading[end] == '.'))
        ++end;
    return reading.substr(at, end - at);
}

// Whether a figure continues a number somebody was already saying.
//
// "a hundred and fifty grand" is one number in the British style, and its tail
// is not a price: the grammar reads "fifty grand" and writes $50000 into the
// middle of $150000, which is a confident wrong price and the worst thing this
// feature can produce. The evidence is two tokens back, outside any span a
// sales branch could claim, so the pass is where it has to be read.
//
// Narrow on purpose. A plain "and" in front of a figure is the commonest thing
// in a quote -- "five hundred down and two fifty a month" -- so what is refused
// is "and" with a *scale word* behind it, which is the only shape that makes
// the figure a continuation rather than a second quote.
bool continues_a_number(const std::vector<Token>& tokens, size_t begin) {
    if (begin < 2) return false;
    if (fold_case(tokens[begin - 1].text) != "and") return false;
    std::string before = fold_case(tokens[begin - 2].text);
    return before == "hundred" || before == "thousand" || before == "million" ||
           before == "billion";
}

// How many tokens of a span are a weak cue in front of the figure, or zero if
// the span does not open with one.
//
// The count is what makes the clock test exact, and it has to be exact. A
// bare hour is a clock time all by itself -- TIME reads "twelve" as 12:00,
// writing minutes it was not told about, at kBareHourPenalty -- so "any clock
// reading somewhere inside the span" matches almost every figure there is, and
// "do it for twelve four" was refused on the strength of 12:00 and 4:00, which
// are readings of its halves and of nothing anybody said. A rival has to
// account for the whole figure to be a rival.
size_t weak_cue_tokens(const std::string& source) {
    std::string folded = fold_case(source);
    size_t longest = 0, words = 0;
    for (const char* phrase : kWeakBefore) {
        std::string lead = phrase;  // the table carries the joining space
        if (lead.size() <= longest) continue;
        if (folded.compare(0, lead.size(), lead) != 0) continue;
        longest = lead.size();
        words = 1;
        for (size_t i = 0; i + 1 < lead.size(); ++i)
            if (lead[i] == ' ') ++words;
    }
    return words;
}

}  // namespace

const Cascade& sales_grammar() {
    static const Wfst core = build_sales();
    static const Cascade grammar = Cascade().then(core);
    return grammar;
}

const Cascade& sales_cents_grammar() {
    static const Wfst core = build_sales_cents();
    static const Cascade grammar = Cascade().then(core);
    return grammar;
}

void resolve_sales(const std::vector<Token>& tokens,
                   std::vector<Segment>& segments,
                   const std::vector<Reading>& considered) {
    for (Segment& segment : segments) {
        if (segment.type != SemioticClass::SALES) continue;

        if (continues_a_number(tokens, segment.begin)) {
            segment.type = SemioticClass::AMBIGUOUS;
            segment.candidates = {figure_in(segment.output)};
            segment.output = segment.source;
            continue;
        }

        // Where the figure starts, which is where the weak cue stops.
        size_t cue = weak_cue_tokens(segment.source);
        std::vector<std::string> candidates;
        for (const Reading& reading : considered) {
            // A second sales reading of this very span. The two are the same
            // words read as dollars and as dollars-and-cents, and the cue that
            // got the span this far says money either way, so it cannot choose
            // between them.
            bool rival_price = reading.type == SemioticClass::SALES &&
                               reading.begin == segment.begin &&
                               reading.end == segment.end &&
                               reading.output != segment.output &&
                               reading.cost <= segment.cost + kSalesAmbiguityMargin;
            // A clock reading of the figure, where only a weak cue says it is
            // a price. "we can do it for eight thirty" is an appointment as
            // readily as a quote, and the cue does not break the tie.
            bool rival_clock = reading.type == SemioticClass::TIME && cue > 0 &&
                               reading.begin == segment.begin + cue &&
                               reading.end == segment.end;
            if (!rival_price && !rival_clock) continue;
            candidates.push_back(rival_clock ? reading.output
                                             : figure_in(reading.output));
        }
        if (candidates.empty()) continue;

        candidates.push_back(figure_in(segment.output));
        // Lexicographic, for a stable order rather than a meaningful one. By
        // cost would suggest a ranking, and the whole point of this branch is
        // that the costs did not separate them.
        std::sort(candidates.begin(), candidates.end());
        candidates.erase(std::unique(candidates.begin(), candidates.end()),
                         candidates.end());

        segment.type = SemioticClass::AMBIGUOUS;
        segment.output = segment.source;
        segment.candidates = std::move(candidates);
    }
}

}  // namespace sayso
