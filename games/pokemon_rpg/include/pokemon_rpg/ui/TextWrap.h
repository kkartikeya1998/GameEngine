#pragma once
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// TextWrap — splits text into lines no wider than a width (the dialogue box,
// UISystem::Render). Pure: the width of a piece of text comes from `measure`
// (RenderSystem::textWidth in the game, a fake in tests).
//
// Greedy by words: each line takes as many space-separated words as fit. A
// '\n' always starts a new line. A word wider than `maxWidth` alone gets a line
// of its own (it isn't split). Runs of spaces between words count as one.
// ---------------------------------------------------------------------------
namespace TextWrap
{
    using Measure = std::function<float(const std::string &)>;

    inline std::vector<std::string> lines(std::string_view text, float maxWidth, const Measure &measure)
    {
        std::vector<std::string> out;
        std::size_t start = 0;
        while (true)
        {
            const std::size_t end = text.find('\n', start);
            const std::string_view paragraph =
                text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);

            std::string line;
            std::size_t at = 0;
            bool any = false;
            while (at < paragraph.size())
            {
                const std::size_t wordStart = paragraph.find_first_not_of(' ', at);
                if (wordStart == std::string_view::npos)
                    break;
                std::size_t wordEnd = paragraph.find(' ', wordStart);
                if (wordEnd == std::string_view::npos)
                    wordEnd = paragraph.size();
                const std::string word(paragraph.substr(wordStart, wordEnd - wordStart));
                at = wordEnd;

                if (!any)
                {
                    line = word;
                    any = true;
                    continue;
                }
                std::string longer = line + ' ' + word;
                if (measure(longer) <= maxWidth)
                    line = std::move(longer);
                else
                {
                    out.push_back(std::move(line));
                    line = word;
                }
            }
            out.push_back(std::move(line)); // an empty paragraph is an empty line

            if (end == std::string_view::npos)
                break;
            start = end + 1;
        }
        return out;
    }
}

} // namespace pokemon_rpg
