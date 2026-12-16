#include "measures.h"

#include <string>
#include <vector>

#include "decimals.h"
#include "numbers.h"
#include "weights.h"

namespace sayso {

namespace {

// `written` is stored in the case the unit is conventionally spelled with, so
// that is the case ITN writes. `spaced` says which side of
// kMeasureSpacingPenalty a unit sits on: letter units take a space ("5 km"),
// symbol units do not ("50%", "25°C"). The other spelling of each is still
// read, just not written.
struct Unit {
    const char* written;
    std::vector<std::string> singular;
    std::vector<std::string> plural;
    bool spaced;
    // Spellings read but never written, so ITN settles on `written`.
    std::vector<std::string> alternates = {};
    // Extra cost for a unit whose spoken form another class also claims.
    float extra = 0.0f;
};

// ASCII-only, which is all that is needed and all that is safe to do byte at a
// time: every byte of a multi-byte UTF-8 sequence has its high bit set, so the
// degree sign passes through untouched.
std::string fold_ascii(const std::string& s) {
    std::string out;
    for (char c : s)
        out += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    return out;
}

const std::vector<Unit>& units() {
    static const std::vector<Unit> table = {
        // length
        {"km", {"kilometer"}, {"kilometers"}, true},
        {"m", {"meter"}, {"meters"}, true},
        {"cm", {"centimeter"}, {"centimeters"}, true},
        {"mm", {"millimeter"}, {"millimeters"}, true},
        {"nm", {"nanometer"}, {"nanometers"}, true},
        {"mi", {"mile"}, {"miles"}, true},
        {"ft", {"foot"}, {"feet"}, true},
        {"yd", {"yard"}, {"yards"}, true},
        // mass
        {"kg", {"kilogram"}, {"kilograms"}, true},
        {"g", {"gram"}, {"grams"}, true},
        {"mg", {"milligram"}, {"milligrams"}, true},
        // "pounds" is also sterling; see kCurrencyHomographPenalty.
        {"lb", {"pound"}, {"pounds"}, true, {"lbs"}, kCurrencyHomographPenalty},
        {"oz", {"ounce"}, {"ounces"}, true},
        // speed
        {"mph", {"mile", "per", "hour"}, {"miles", "per", "hour"}, true},
        {"kph", {"kilometer", "per", "hour"}, {"kilometers", "per", "hour"}, true},
        {"km/h", {"kilometer", "per", "hour"}, {"kilometers", "per", "hour"}, true},
        // volume
        {"ml", {"milliliter"}, {"milliliters"}, true},
        {"cl", {"centiliter"}, {"centiliters"}, true},
        {"L", {"liter"}, {"liters"}, true},
        // time spans, where the abbreviation is not also a word
        {"min", {"minute"}, {"minutes"}, true},
        {"hr", {"hour"}, {"hours"}, true},
        {"ms", {"millisecond"}, {"milliseconds"}, true},
        // area, and the density forms that follow an amount with no space
        {"ha", {"hectare"}, {"hectares"}, true},
        {"km²", {"square", "kilometer"}, {"square", "kilometers"}, true, {"km2"}},
        {"m²", {"square", "meter"}, {"square", "meters"}, true, {"m2"}},
        {"sq mi", {"square", "mile"}, {"square", "miles"}, true, {"mi²"}},
        {"sq ft", {"square", "foot"}, {"square", "feet"}, true, {"ft²"}},
        {"/km²", {"per", "square", "kilometer"}, {"per", "square", "kilometers"},
         false, {"/km2"}},
        {"/m²", {"per", "square", "meter"}, {"per", "square", "meters"}, false, {"/m2"}},
        {"/km", {"per", "kilometer"}, {"per", "kilometer"}, false},
        // power
        {"W", {"watt"}, {"watts"}, true},
        {"kW", {"kilowatt"}, {"kilowatts"}, true},
        {"MW", {"megawatt"}, {"megawatts"}, true},
        {"GW", {"gigawatt"}, {"gigawatts"}, true},
        {"hp", {"horsepower"}, {"horsepower"}, true},
        // frequency
        {"Hz", {"hertz"}, {"hertz"}, true},
        {"kHz", {"kilohertz"}, {"kilohertz"}, true},
        {"MHz", {"megahertz"}, {"megahertz"}, true},
        {"GHz", {"gigahertz"}, {"gigahertz"}, true},
        // data
        {"KB", {"kilobyte"}, {"kilobytes"}, true},
        {"MB", {"megabyte"}, {"megabytes"}, true},
        {"GB", {"gigabyte"}, {"gigabytes"}, true},
        {"TB", {"terabyte"}, {"terabytes"}, true},
        // symbols, written flush against the amount. "50 percent" is spelled
        // out often enough to read; "%" is what ITN writes, so the spelled
        // form is a separate entry carrying a cost rather than an alternate
        // spelling, which would have to share "%"'s spacing.
        {"%", {"percent"}, {"percent"}, false},
        {"percent", {"percent"}, {"percent"}, true, {}, kAltUnitSpellingPenalty},
        {"°", {"degree"}, {"degrees"}, false},
        {"°C", {"degree", "celsius"}, {"degrees", "celsius"}, false},
        {"°F", {"degree", "fahrenheit"}, {"degrees", "fahrenheit"}, false},
    };
    return table;
}

// Everything that may follow an amount: a separator, the unit, and the unit
// word in one grammatical number.
//
// Concatenation distributes over union, so the amount is concatenated onto the
// *union* of the unit tails rather than onto each of them. Written the obvious
// way round, thirty-odd units mean thirty-odd copies of the cardinal and
// decimal machines, and that one difference is most of what this grammar costs
// to compose against a span.
struct Tails {
    Wfst singular, plural;
};

Tails build_tails() {
    std::vector<Wfst> singular_tails, plural_tails;
    for (const Unit& u : units()) {
        Wfst separator =
            u.spaced ? union_of({chars_in(" "), empty_string_fst(kMeasureSpacingPenalty)})
                     : union_of({empty_string_fst(), chars_in(" ", kMeasureSpacingPenalty)});
        // Where the two spellings differ, only one of them is reachable in a
        // given direction: TTS is handed a folded span and can only match the
        // folded branch, ITN writes whichever is cheaper and so writes the
        // canonical one.
        std::vector<Wfst> spellings{chars_in(u.written)};
        std::string folded = fold_ascii(u.written);
        if (folded != u.written)
            spellings.push_back(chars_in(folded, kFoldedCasePenalty));
        for (const std::string& alternate : u.alternates) {
            spellings.push_back(chars_in(alternate, kAltUnitSpellingPenalty));
            std::string alternate_folded = fold_ascii(alternate);
            if (alternate_folded != alternate)
                spellings.push_back(chars_in(alternate_folded,
                                             kAltUnitSpellingPenalty + kFoldedCasePenalty));
        }
        Wfst symbol = reweight(union_of(spellings), u.extra);

        singular_tails.push_back(concat_of({separator, symbol, words_out(u.singular)}));
        plural_tails.push_back(concat_of({separator, symbol,
                                          words_out(u.plural, kPluralPreferenceMargin)}));
    }
    return {union_of(singular_tails), union_of(plural_tails)};
}

const Tails& tails() {
    static const Tails built = build_tails();
    return built;
}

Wfst build_measure() {
    // Cardinals and decimals both count as amounts; a decimal is never
    // singular, so it only ever reaches the plural branch.
    const Wfst& amount = number_or_decimal_fst();

    // A measurement may be negative. Every sibling numeric grammar carries the
    // sign and this one did not, so "-56 kg" left its hyphen to PLAIN, which
    // copied it through welded to the first spoken word: "-fifty-six
    // kilograms". A signed amount is never "one", so the sign goes on the
    // plural branch only.
    return connect(union_of({
        concat_of({rule("1", {"one"}), tails().singular}),
        concat_of({optional_sign_fst(), amount, tails().plural}),
    }));
}

}  // namespace

const Wfst& measure_plural_tails_fst() { return tails().plural; }

const Wfst& measure_core_fst() {
    static const Wfst core = build_measure();
    return core;
}

const Cascade& measure_grammar() {
    // The core is left unhyphenated so a caller can embed it and hyphenate
    // its own span once; the class itself hyphenates here.
    static const Wfst joined = hyphenated(measure_core_fst());
    static const Cascade grammar = Cascade().then(joined);
    return grammar;
}

}  // namespace sayso
