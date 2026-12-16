#pragma once
// Which vocabulary of spoken number shapes a caller is handing Sayso.
//
// `General` is everything this project did before the option existed, and it
// must stay byte-identical: other front ends compile this source and a
// normaliser whose default output moves is a normaliser nobody can depend on.
//
// `Sales` adds the shapes a salesperson says and a page never writes -- "two
// fifty a month", "twelve four", "twenty two hundred", "two grand" -- and it
// adds them in the ITN direction only. There is no sales *verbalisation*: a
// written "$250" is still read "two hundred fifty dollars", because elision is
// a property of how a figure is spoken, not of what it means, and Style
// already covers the reading a voice gives a written amount.
//
// It is an option rather than the default because the shapes are genuinely
// ambiguous outside a sales call. "two fifty" is a price in a quote and ten to
// three on a calendar, and nothing in the words chooses. A caller who knows
// which conversation this is can say so; Sayso will not guess.
namespace sayso {

enum class Domain { General, Sales };

}  // namespace sayso
