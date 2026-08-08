// Checks the hand-written engine against std::regex on arbitrary patterns.
//
// The engine exists because std::regex backtracks and recurses, which a viewer
// cannot afford. That is a statement about how it runs, not about what it
// means: for the subset of syntax implemented here -- no backreferences, no
// lookaround -- the two must agree on whether a pattern matches and on where
// the match starts. This asserts exactly that, on patterns nobody would think
// to write by hand.
//
// Deliberately not compared:
//   * the end of the match. This engine is leftmost-longest and std::regex is
//     leftmost-first, so "a|ab" against "ab" legitimately ends in two places.
//   * anything above ASCII. Here '.' consumes a whole UTF-8 sequence and
//     std::regex consumes one byte, on purpose; the unit tests cover it.
//   * "[]" and "[^]". ECMAScript reads those as an empty class and as
//     any-character; grep, vim, Perl and Python all read a leading ']' as an
//     ordinary character, and so does this. Following the habit people
//     actually have is worth more than agreeing with std::regex here.
//
// The text is kept short because std::regex is the side that can go
// exponential: a differential test whose reference implementation hangs is
// worse than no test.

#include "csv_regex.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <regex>
#include <string>

namespace {

// Enough metacharacters to reach every construct, weighted so that ordinary
// letters still appear and patterns sometimes match something.
const char kPatternAlphabet[] = "aabbc019.*+?|()[]^$-,{}\\dwsDWS";
const char kTextAlphabet[] = "aabbc019 .";

constexpr size_t kMaxPattern = 24;
constexpr size_t kMaxText = 20;

// A class opening with ']' -- the one place the two dialects disagree on
// purpose, so comparing there would only ever report the decision itself.
bool OpensAnEmptyClass(const std::string &pattern) {
  for (size_t i = 0; i < pattern.size(); ++i) {
    if (pattern[i] != '[')
      continue;
    if (i > 0 && pattern[i - 1] == '\\')
      continue;
    size_t j = i + 1;
    if (j < pattern.size() && pattern[j] == '^')
      ++j;
    if (j < pattern.size() && pattern[j] == ']')
      return true;
  }
  return false;
}

[[noreturn]] void Disagree(const char *what, const std::string &pattern,
                           const std::string &text) {
  std::fprintf(stderr, "%s\n  pattern: %s\n  text:    %s\n", what,
               pattern.c_str(), text.c_str());
  std::abort();
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 3)
    return 0;

  const size_t pattern_length = data[0] % kMaxPattern + 1;
  size_t at = 1;

  std::string pattern;
  for (size_t i = 0; i < pattern_length && at < size; ++i, ++at)
    pattern.push_back(kPatternAlphabet[data[at] % (sizeof(kPatternAlphabet) - 1)]);

  std::string text;
  for (size_t i = 0; i < kMaxText && at < size; ++i, ++at)
    text.push_back(kTextAlphabet[data[at] % (sizeof(kTextAlphabet) - 1)]);

  if (pattern.empty() || OpensAnEmptyClass(pattern))
    return 0;

  csv::Regex mine;
  std::string error;
  const bool mine_compiled = mine.Compile(pattern, false, error);

  std::regex theirs;
  bool theirs_compiled = true;
  try {
    theirs.assign(pattern, std::regex::ECMAScript);
  } catch (const std::regex_error &) {
    theirs_compiled = false;
  }

  // Only patterns both accept say anything. Where they differ on what is
  // well-formed -- a bare '{', say -- neither is wrong, they are just
  // different dialects.
  if (!mine_compiled || !theirs_compiled)
    return 0;

  csv::Match match;
  const bool mine_hit = mine.Find(text, 0, match);

  std::smatch found;
  bool theirs_hit = false;
  try {
    theirs_hit = std::regex_search(text, found, theirs);
  } catch (const std::regex_error &) {
    return 0; // std::regex gave up on its own complexity limit
  }

  if (mine_hit != theirs_hit)
    Disagree(mine_hit ? "matched but std::regex did not"
                      : "std::regex matched but this did not",
             pattern, text);

  if (mine_hit && static_cast<size_t>(found.position(0)) != match.begin)
    Disagree("match starts in a different place", pattern, text);

  // Whatever the extent, it must be inside the text and not inverted.
  if (mine_hit && (match.end > text.size() || match.begin > match.end))
    Disagree("match extent is nonsense", pattern, text);

  return 0;
}
