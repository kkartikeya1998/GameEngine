// Tests for TextWrap (pokemon_rpg/ui/TextWrap.h): splitting dialogue text into lines
// that fit the box, with a fake measure of 10 px per character.
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "pokemon_rpg/ui/TextWrap.h"

namespace pokemon_rpg
{
namespace
{
    using Lines = std::vector<std::string>;

    float tenPerChar(const std::string &text) { return 10.f * static_cast<float>(text.size()); }

    Lines wrap(const char *text, float width) { return TextWrap::lines(text, width, tenPerChar); }
}

TEST_SUITE("TextWrap")
{
    TEST_CASE("text that fits stays on one line")
    {
        CHECK(wrap("What? Squirtle is evolving!", 1000.f) == Lines{"What? Squirtle is evolving!"});
        CHECK(wrap("", 100.f) == Lines{""});
    }

    TEST_CASE("each line takes as many whole words as fit")
    {
        // 100 px: 10 characters a line.
        CHECK(wrap("aaa bbb ccc dddd e", 100.f) == Lines{"aaa bbb", "ccc dddd e"});
        CHECK(wrap("aaa bbb ccc", 110.f) == Lines{"aaa bbb ccc"}); // exactly the width fits
        CHECK(wrap("Congratulations! Your Squirtle evolved into Wartortle!", 250.f) ==
              Lines{"Congratulations! Your", "Squirtle evolved into", "Wartortle!"});
    }

    TEST_CASE("a word wider than the line gets a line of its own, unsplit")
    {
        CHECK(wrap("a verylongwordindeed b", 50.f) == Lines{"a", "verylongwordindeed", "b"});
    }

    TEST_CASE("a newline starts a line, and runs of spaces count as one")
    {
        CHECK(wrap("one\ntwo  three", 1000.f) == Lines{"one", "two three"});
        CHECK(wrap("one\n\ntwo", 1000.f) == Lines{"one", "", "two"});
        CHECK(wrap("  lead and trail  ", 1000.f) == Lines{"lead and trail"});
    }
}

} // namespace pokemon_rpg
