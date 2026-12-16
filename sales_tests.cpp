// Sales speech, and the default output it must not disturb.
//
// Three kinds of case, and the third is the point of the other two.
//
//   price      a figure the sales domain is supposed to write as money
//   refusal    a figure it is supposed to leave alone, because the words are a
//              time, a year, a model number or a count
//   ambiguity  a figure whose cues do not settle it, which comes back as the
//              words that were said with both readings named
//
// Every expected column was written by reading the sentence aloud and deciding
// what a salesperson meant, before the row was run. Where a row disagreed with
// the grammar, one of the two was wrong and the grammar was changed or the
// disagreement was recorded as a limitation; no expected value here was edited
// to agree with an output.
#include <iostream>
#include <string>
#include <vector>

#include "normalizer.h"

using namespace sayso;

static int run = 0, failed = 0;

static void check(bool ok, const std::string& name) {
    ++run;
    if (!ok) { ++failed; std::cout << "[FAIL]" << name << "\n"; }
    else     {           std::cout << "[PASS]" << name << "\n"; }
}

static std::string sales(const std::string& text) {
    return normalize(text, Direction::ITN, DateSpeech::Canonical, Style::Plain,
                     Domain::Sales);
}

static std::string general(const std::string& text) {
    return normalize(text, Direction::ITN);
}

struct Case { const char* spoken; const char* written; };

// Each row read in the sales domain, against what it should come out as.
static bool table(const std::vector<Case>& cases) {
    bool ok = true;
    for (const Case& c : cases) {
        std::string got = sales(c.spoken);
        if (got == c.written) continue;
        ok = false;
        std::cout << "  [" << c.spoken << "] -> [" << got << "] (want ["
                  << c.written << "])\n";
    }
    return ok;
}

// Each row read both ways, asserting the domain changed nothing. Stronger than
// naming an expected string, because it pins the *absence* of an effect rather
// than one particular output, and it keeps passing when the general grammars
// change.
static bool unchanged(const std::vector<const char*>& spoken) {
    bool ok = true;
    for (const char* text : spoken) {
        std::string was = general(text), now = sales(text);
        if (was == now) continue;
        ok = false;
        std::cout << "  [" << text << "] general [" << was << "] sales [" << now
                  << "]\n";
    }
    return ok;
}

// The candidates an ambiguous span reports, as --explain would print them.
static std::string refusal(const std::string& text) {
    std::string out;
    for (const Segment& s : analyse(text, Direction::ITN, DateSpeech::Canonical,
                                   Style::Plain, Domain::Sales)) {
        if (s.type != SemioticClass::AMBIGUOUS) continue;
        if (!out.empty()) out += "; ";
        out += s.source + " =";
        for (const std::string& candidate : s.candidates) out += " " + candidate;
    }
    return out;
}

// ---- the eight the feature was asked for ------------------------------------

static void required_prices() {
    check(table({
              {"two fifty a month", "$250 a month"},
              {"five hundred down and two fifty a month",
               "$500 down and $250 a month"},
              {"we can do it for twelve four", "we can do it for $12400"},
              {"twenty two hundred square feet", "2200 sq ft"},
              {"twenty-two hundred square feet", "2200 sq ft"},
              {"about two grand off", "about $2000 off"},
              {"the rebate is fifteen hundred dollars", "the rebate is $1500"},
              {"call me at five one six five five five oh one two eight",
               "call me at 516-555-0128"},
          }),
          "the shapes a salesperson says, written as money");

    check(table({
              {"meet me at two fifty", "meet me at 2:50"},
              {"see you at eight thirty", "see you at 8:30"},
              {"we can be there between eight and ten",
               "we can be there between 8 and 10"},
              {"it was built in nineteen ninety nine", "it was built in 1999"},
              {"it's a sixteen seer two unit", "it's a 16 seer 2 unit"},
              {"you get ten percent off", "you get 10% off"},
          }),
          "and the ones that are a time, a year, a model or a measure");

    check(refusal("it's fourteen ninety nine a month") ==
                  "fourteen ninety nine a month = $14.99 $1499" &&
              refusal("we can do it for eight thirty") ==
                  "do it for eight thirty = $830 8:30",
          "a figure its cues do not settle is refused, with both readings");

    check(sales("it's fourteen ninety nine a month") ==
                  "it's fourteen ninety nine a month" &&
              sales("we can do it for eight thirty") ==
                  "we can do it for eight thirty",
          "and a refused span comes back as the words that were said");
}

// ---- prices ------------------------------------------------------------------

static void price_tests() {
    // A hundreds compound, which needs no cue at all: no other reading of
    // "twenty two hundred" is one a salesperson meant.
    check(table({
              {"twelve hundred square feet", "1200 sq ft"},
              {"eighty nine hundred square feet", "8900 sq ft"},
              {"forty five hundred miles", "4500 mi"},
              {"sixty five hundred", "6500"},
              {"the price is twenty two hundred", "the price is 2200"},
              {"we shipped twenty five hundred units", "we shipped 2500 units"},
          }),
          "a hundreds compound is read wherever it appears");

    // The currency word is MONEY's own cue; this branch exists because the
    // figure in front of it is one the currency grammar cannot parse.
    check(table({
              {"thirty two hundred dollars", "$3200"},
              {"forty two hundred dollars", "$4200"},
              {"he quoted twelve hundred dollars", "he quoted $1200"},
              {"twenty two hundred bucks", "$2200"},
          }),
          "a sales figure in front of the currency word is a price");

    check(table({
              {"five grand", "$5000"},
              {"twenty five grand", "$25000"},
              {"nine hundred grand", "$900000"},
          }),
          "'grand' is its own cue, its own figure and its own scale");

    // Trailing cues: a rate takes any figure, a discount takes a large one.
    check(table({
              {"three fifty down", "$350 down"},
              {"two hundred down", "$200 down"},
              {"two thousand down", "$2000 down"},
              {"seven fifty off", "$750 off"},
              {"eighteen hundred a month", "$1800 a month"},
              {"ninety nine dollars a month", "$99 a month"},
              {"twenty eight hundred installed", "$2800 installed"},
          }),
          "a cue behind the figure");

    // Leading cues. A strong one takes an ordinary cardinal too; a weak one
    // takes only a figure no other class can read.
    check(table({
              {"it comes out to four hundred", "it comes out to $400"},
              {"give it to you for fifteen four", "give it to you for $15400"},
              {"that will be nine ninety", "that will be $990"},
          }),
          "a cue in front of the figure");

    check(table({
              {"call me at five one six five five five oh one two eight",
               "call me at 516-555-0128"},
              {"my number is two one two five five five zero one zero zero",
               "my number is 212-555-0100"},
          }),
          "ten dictated digits are a telephone number");
}

// ---- refusals ------------------------------------------------------------------

static void refusal_tests() {
    check(unchanged({
              "the meeting is at nine thirty",
              "our office closes at five thirty",
              "i need it by eight thirty",
          }),
          "a clock time with no price cue stays a clock time");

    check(unchanged({
              "he was born in nineteen eighty four",
              "the house was built in two thousand five",
              "twenty twenty four was a good year",
              "he scored nineteen ninety on the test",
          }),
          "a year stays a year");

    check(unchanged({
              "it holds twenty five gallons",
              "we have fifteen units in stock",
              "the warranty is ten years",
              "call between nine and five",
              "the second quarter was flat",
          }),
          "a count stays a count");

    check(unchanged({
              "it's a sixteen seer unit",
              "the invoice number is four four one seven",
              "room two fourteen",
              "model number two fifty",
          }),
          "a model, a serial and a room number are left where they were");

    // "off" and "down" are English particles as well as sales cues, which is
    // why they take a figure of three digits and no smaller. See
    // kDiscountAfter.
    check(unchanged({
              "take two off the top",
              "put two down for me",
              "write three down",
          }),
          "a discount cue over a counting figure is not a discount");

    // The weak cue reads only the sales shapes, so an ordinary cardinal behind
    // "for" is still a count.
    check(unchanged({"for two hundred people", "for twelve people",
                     "enough for fifty guests"}),
          "a figure behind 'for' is not a price just for being there");
}

// ---- ambiguity ------------------------------------------------------------------

static void ambiguity_tests() {
    check(refusal("nineteen ninety nine a month") ==
                  "nineteen ninety nine a month = $19.99 $1999" &&
              refusal("three ninety five a month") ==
                  "three ninety five a month = $3.95 $395" &&
              refusal("nine ninety five out the door") ==
                  "nine ninety five out the door = $9.95 $995",
          "dollars and cents against whole dollars, where both read");

    check(refusal("wait for two fifty") == "for two fifty = $250 2:50",
          "a weak cue does not override a clock reading of the same figure");

    check(refusal("two fifty a month").empty() &&
              refusal("we can do it for twelve four").empty() &&
              refusal("five hundred down").empty(),
          "and a figure whose cues do settle it is not refused");

    check(sales("nineteen ninety nine a month") == "nineteen ninety nine a month",
          "a refused figure is never half-written");
}

// ---- the default, which must not move ------------------------------------------

static void default_unchanged_tests() {
    // The written forms the rest of the suite is about. Sales speech is an ITN
    // feature, so the speaking direction must be untouched by it in every mode.
    const std::vector<const char*> written = {
        "$25.10", "two fifty a month", "1500", "2200 sq ft", "$250 a month",
        "It costs $25.10 on 3/14/2015.", "fifteen hundred", "516-555-0128",
        "twenty two hundred", "3:30 pm", "1999", "10% off", "$12400",
    };
    bool ok = true;
    for (const char* text : written) {
        for (Style style : {Style::Plain, Style::Phone}) {
            for (DateSpeech speech : {DateSpeech::Canonical,
                                      DateSpeech::PreserveWrittenOrder}) {
                std::string was = normalize(text, Direction::TTS, speech, style);
                std::string now = normalize(text, Direction::TTS, speech, style,
                                            Domain::Sales);
                if (was == now) continue;
                ok = false;
                std::cout << "  tts [" << text << "] general [" << was
                          << "] sales [" << now << "]\n";
            }
        }
    }
    check(ok, "the speaking direction is the same in both domains");

    // The other half of the contract, stated as the registry property it comes
    // from: under Domain::General no span can be tagged with a class that only
    // the sales grammars carry, in either direction. This is the in-tree half
    // of the byte-identical check; the whole-corpus half is
    // eval/check_default_unchanged.sh.
    bool clean = true;
    for (const char* text : written)
        for (Direction dir : {Direction::TTS, Direction::ITN})
            for (const Segment& s : analyse(text, dir))
                if (s.type == SemioticClass::SALES ||
                    s.type == SemioticClass::AMBIGUOUS) {
                    clean = false;
                    std::cout << "  [" << text << "] tagged "
                              << class_name(s.type) << " under Domain::General\n";
                }
    check(clean, "the general domain never reaches a sales grammar");
}

// The rows above that are known to be wrong, pinned so that a change to them
// is a decision rather than a surprise. Each is a limitation the README lists.
static void known_limitation_tests() {
    // A round-ten cents amount loses to the whole-dollar reading, because
    // "$2.50" has a second spoken form that says "dollars" and "$14.99" does
    // not. See cents_pair().
    check(sales("that will be nine ninety") == "that will be $990" &&
              sales("two fifty a month") == "$250 a month",
          "known limitation: a round-ten cents price is written as dollars");

    // A two-digit discount is left alone, because "take twenty off" is as often
    // a count as a price. See kDiscountAfter.
    check(sales("twenty off") == "20 off",
          "known limitation: a two-digit discount is not read as money");

    // The classifier has no context, and the sales domain adds cues rather than
    // context: a bare pair with no cue anywhere is whatever the general
    // grammars make of it, which for "two fifty" is a clock.
    check(sales("model number two fifty") == "model number 2:50",
          "known limitation: an uncued bare pair keeps the general reading");

    // "a hundred and fifty" is one number said the British way, and the
    // cardinal grammar reads no part of "a hundred" at all. The sales pass
    // declines the tail rather than writing $50000 into the middle of $150000;
    // what it cannot do is write the figure that was meant.
    check(sales("a hundred and fifty grand") == "a hundred and fifty grand" &&
              refusal("a hundred and fifty grand") == "fifty grand = $50000",
          "known limitation: the tail of a British-style number is refused, "
          "not read");
}

int main() {
    required_prices();
    price_tests();
    refusal_tests();
    ambiguity_tests();
    default_unchanged_tests();
    known_limitation_tests();
    std::cout << "\nTests run:" << run << "\nTests failed: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
