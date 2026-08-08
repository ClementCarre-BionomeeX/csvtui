#include "test_util.h"

#include "csv_regex.h"

#include <chrono>
#include <string>

namespace {

// Compiles or fails the test, so the cases below read as one line each.
csv::Regex Compiled(const std::string &pattern, bool ignore_case = false) {
  csv::Regex re;
  std::string error;
  if (!re.Compile(pattern, ignore_case, error))
    std::cerr << "  failed to compile " << pattern << ": " << error << "\n";
  return re;
}

bool Matches(const std::string &pattern, const std::string &text,
             bool ignore_case = false) {
  csv::Match m;
  return Compiled(pattern, ignore_case).Find(text, 0, m);
}

// The matched substring, or "-" when there is no match, which makes the
// leftmost-longest cases legible.
std::string MatchText(const std::string &pattern, const std::string &text,
                      bool ignore_case = false) {
  csv::Match m;
  if (!Compiled(pattern, ignore_case).Find(text, 0, m))
    return "-";
  return text.substr(m.begin, m.size());
}

std::string CompileError(const std::string &pattern) {
  csv::Regex re;
  std::string error;
  if (re.Compile(pattern, false, error))
    return "(compiled)";
  return error;
}

} // namespace

TEST(RegexMatchesLiterals) {
  CHECK(Matches("abc", "xxabcxx"));
  CHECK(!Matches("abc", "xxabxx"));
  CHECK_EQ(MatchText("abc", "xxabcxx"), std::string("abc"));
}

TEST(RegexDotMatchesOneCharacter) {
  CHECK_EQ(MatchText("a.c", "abc"), std::string("abc"));
  CHECK(!Matches("a.c", "ac"));
  // A newline is the one thing '.' does not take, as everywhere else.
  CHECK(!Matches("a.c", "a\nc"));
}

// '.' has to consume a whole UTF-8 sequence: half of an accented letter would
// put a highlight boundary inside a character and render as rubbish.
TEST(RegexDotMatchesWholeUtf8Character) {
  CHECK_EQ(MatchText("^.$", "é"), std::string("é"));
  CHECK_EQ(MatchText("^.$", "中"), std::string("中"));
  CHECK_EQ(MatchText("^.$", "🙂"), std::string("🙂"));
  CHECK_EQ(MatchText("^..$", "éà"), std::string("éà"));
  CHECK(!Matches("^.$", "éà"));
}

TEST(RegexRepetition) {
  CHECK_EQ(MatchText("ab*", "abbb"), std::string("abbb"));
  CHECK_EQ(MatchText("ab*", "a"), std::string("a"));
  CHECK_EQ(MatchText("ab+", "abbb"), std::string("abbb"));
  CHECK(!Matches("ab+", "a"));
  CHECK_EQ(MatchText("ab?", "ab"), std::string("ab"));
  CHECK_EQ(MatchText("ab?", "a"), std::string("a"));
}

TEST(RegexBoundedRepeat) {
  CHECK(Matches("^a{3}$", "aaa"));
  CHECK(!Matches("^a{3}$", "aa"));
  CHECK(!Matches("^a{3}$", "aaaa"));
  CHECK(Matches("^a{2,4}$", "aaa"));
  CHECK(!Matches("^a{2,4}$", "a"));
  CHECK(!Matches("^a{2,4}$", "aaaaa"));
  CHECK(Matches("^a{2,}$", "aaaaa"));
}

// A brace that does not open a bound is an ordinary character; "{" turns up in
// data often enough that refusing it would be a nuisance.
TEST(RegexLoneBraceIsLiteral) {
  CHECK(Matches("a{b", "a{b"));
  CHECK(Matches("^\\{.*\\}$", "{json}"));
  CHECK_EQ(MatchText("x{2", "x{2"), std::string("x{2"));
}

TEST(RegexAlternation) {
  CHECK(Matches("cat|dog", "hotdog"));
  CHECK(Matches("cat|dog", "cataract"));
  CHECK(!Matches("cat|dog", "bird"));
  CHECK_EQ(MatchText("^(a|ab)$", "ab"), std::string("ab"));
}

// Leftmost-longest, so the highlight does not depend on how the alternation
// happened to be ordered.
TEST(RegexPrefersLongestAtEarliestStart) {
  CHECK_EQ(MatchText("a|ab", "xxab"), std::string("ab"));
  CHECK_EQ(MatchText("ab|a", "xxab"), std::string("ab"));
  CHECK_EQ(MatchText("b|ab", "xxab"), std::string("ab"));
}

TEST(RegexCharacterClasses) {
  CHECK(Matches("[abc]", "xbx"));
  CHECK(!Matches("[abc]", "xyz"));
  CHECK(Matches("[a-z]", "9m9"));
  CHECK(!Matches("[^a-z]", "abc"));
  CHECK(Matches("[^a-z]", "ab9"));
  CHECK_EQ(MatchText("[0-9]+", "abc12345def"), std::string("12345"));
  // A ']' first in the class is that character, not the end of it.
  CHECK(Matches("[]]", "]"));
}

TEST(RegexEscapeClasses) {
  CHECK_EQ(MatchText("\\d+", "abc42"), std::string("42"));
  CHECK_EQ(MatchText("\\w+", " hello "), std::string("hello"));
  CHECK_EQ(MatchText("\\s+", "a \t b"), std::string(" \t "));
  CHECK(Matches("\\D", "a"));
  CHECK(!Matches("^\\D$", "5"));
  CHECK(Matches("a\\.b", "a.b"));
  CHECK(!Matches("a\\.b", "axb"));
}

TEST(RegexWordBoundary) {
  CHECK(Matches("\\bcat\\b", "a cat here"));
  CHECK(!Matches("\\bcat\\b", "concatenate"));
  CHECK(Matches("\\bcat", "concat cat"));
  CHECK_EQ(MatchText("\\bcat\\b", "the cat sat"), std::string("cat"));
  CHECK(Matches("\\Bcat", "concat"));
  CHECK(!Matches("\\Bcat", "a cat"));
}

// Found by the differential fuzzer: "a+?" is a lazy one-or-more everywhere
// else, and reading it as "(a+)?" let it match the empty string.
TEST(RegexLazyQuantifierStillRequiresItsMinimum) {
  CHECK(!Matches("^a+?$", ""));
  CHECK(Matches("^a+?$", "aa"));
  CHECK(!Matches("^a{2,}?$", "a"));
  // Being leftmost-longest, laziness changes nothing about the extent.
  CHECK_EQ(MatchText("a+?", "aaa"), std::string("aaa"));
}

TEST(RegexRefusesOneQuantifierTooMany) {
  CHECK_EQ(CompileError("a**"), std::string("nothing to repeat"));
  CHECK_EQ(CompileError("a+*"), std::string("nothing to repeat"));
}

// An escape this engine does not implement is refused, never quietly read as
// the letter itself: \c meaning a literal c would answer a different question
// from the one that was typed.
TEST(RegexRefusesUnsupportedEscapes) {
  CHECK_EQ(CompileError("\\1"), std::string("backreferences are not supported"));
  CHECK_EQ(CompileError("a\\cb"), std::string("\\c is not supported"));
  CHECK_EQ(CompileError("\\x41"), std::string("\\x is not supported"));
  CHECK_EQ(CompileError("\\u0041"), std::string("\\u is not supported"));
  CHECK_EQ(CompileError("[\\x41]"), std::string("\\x is not supported"));
}

TEST(RegexAnchors) {
  CHECK(Matches("^abc", "abcdef"));
  CHECK(!Matches("^abc", "xabcdef"));
  CHECK(Matches("abc$", "xxabc"));
  CHECK(!Matches("abc$", "xxabcx"));
  CHECK(Matches("^$", ""));
  CHECK(!Matches("^$", "x"));
}

TEST(RegexSmartCaseFolding) {
  CHECK(Matches("abc", "ABC", true));
  CHECK(!Matches("abc", "ABC", false));
  CHECK(Matches("[a-c]+", "BBB", true));
  // Folding happens before negation, so a negated class excludes both cases.
  CHECK(!Matches("[^a]", "A", true));
}

TEST(RegexFindFromOffset) {
  csv::Regex re = Compiled("ab");
  csv::Match m;
  CHECK(re.Find("abxxab", 0, m));
  CHECK_EQ(m.begin, size_t{0});
  CHECK(re.Find("abxxab", 1, m));
  CHECK_EQ(m.begin, size_t{4});
  CHECK(!re.Find("abxxab", 5, m));
}

TEST(RegexRejectsBadPatterns) {
  CHECK_EQ(CompileError("("), std::string("unclosed ("));
  CHECK_EQ(CompileError(")"), std::string("unmatched )"));
  CHECK_EQ(CompileError("["), std::string("unclosed ["));
  CHECK_EQ(CompileError("*"), std::string("nothing to repeat"));
  CHECK_EQ(CompileError("a\\"), std::string("pattern ends with a backslash"));
  CHECK_EQ(CompileError("[z-a]"), std::string("range is backwards in [ ]"));
  CHECK_EQ(CompileError("a{3,1}"), std::string("repeat range is backwards"));
  CHECK_EQ(CompileError(""), std::string("empty pattern"));
}

// The reason this engine exists rather than std::regex: a backtracker takes
// exponential time here, and a viewer must not hang because of a typo.
TEST(RegexHandlesPathologicalPatternQuickly) {
  const std::string text(40, 'a');
  const auto started = std::chrono::steady_clock::now();
  CHECK(!Matches("(a+)+b", text));
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - started);
  CHECK(elapsed.count() < 500);
}

// An epsilon loop must terminate rather than spin.
TEST(RegexNestedStarTerminates) {
  CHECK(Matches("^(a*)*$", "aaaa"));
  CHECK(Matches("^(a*)*$", ""));
}

TEST(RegexTooComplicatedIsRefused) {
  // Nesting is the way to a large program now that one atom takes only one
  // quantifier: 100 copies of 100 copies of a character.
  CHECK_EQ(CompileError("(.{100}){100}"),
           std::string("pattern is too complicated"));
  CHECK_EQ(CompileError("a{5000}"), std::string("repeat count too large"));
  // A bound after a quantifier is a second quantifier, not literal text.
  CHECK_EQ(CompileError("a?{2}"), std::string("nothing to repeat"));
}

TEST(RegexDeepNestingIsRefused) {
  CHECK_EQ(CompileError(std::string(200, '(')),
           std::string("groups nested too deeply"));
}

// --- csv::Pattern, the two flavours the user chooses between ---------------

TEST(PatternLiteralTreatsMetacharactersAsText) {
  csv::Pattern p;
  std::string error;
  CHECK(p.Compile("a.c", false, error));
  csv::Match m;
  CHECK(p.Find("a.c", 0, m));
  CHECK(!p.Find("abc", 0, m)); // the dot is a dot
}

TEST(PatternRegexAppliesMetacharacters) {
  csv::Pattern p;
  std::string error;
  CHECK(p.Compile("a.c", true, error));
  csv::Match m;
  CHECK(p.Find("abc", 0, m));
  CHECK_EQ(m.size(), size_t{3});
}

TEST(PatternReportsCompileErrorOnlyForRegex) {
  csv::Pattern literal;
  std::string error;
  CHECK(literal.Compile("a(b", false, error)); // a literal always compiles
  CHECK(error.empty());

  csv::Pattern regex;
  CHECK(!regex.Compile("a(b", true, error));
  CHECK_EQ(error, std::string("unclosed ("));
}

TEST(PatternSmartCase) {
  csv::Pattern p;
  std::string error;
  CHECK(p.Compile("abc", true, error));
  CHECK(p.ignore_case());
  csv::Match m;
  CHECK(p.Find("XABCX", 0, m));

  csv::Pattern exact;
  CHECK(exact.Compile("Abc", true, error));
  CHECK(!exact.ignore_case());
  CHECK(!exact.Find("XABCX", 0, m));
}

TEST(PatternFindLast) {
  csv::Pattern p;
  std::string error;
  CHECK(p.Compile("a.", true, error));
  csv::Match m;
  CHECK(p.FindLast("ax ay az", 8, m));
  CHECK_EQ(m.begin, size_t{6});
  CHECK(p.FindLast("ax ay az", 4, m));
  CHECK_EQ(m.begin, size_t{3});
}

TEST(PatternMatchesRecordAcrossFields) {
  csv::Pattern p;
  std::string error;
  CHECK(p.Compile("^[0-9]+$", true, error));
  std::string scratch;
  CHECK(p.MatchesRecord("abc,42,def", ',', scratch));
  CHECK(!p.MatchesRecord("abc,4x2,def", ',', scratch));
  // Anchors bind to a cell, not to the whole record.
  CHECK(!p.MatchesRecord("a1,b2", ',', scratch));
}

TEST(PatternMatchesQuotedFieldContent) {
  csv::Pattern p;
  std::string error;
  CHECK(p.Compile("Dupont, J", true, error));
  std::string scratch;
  // The comma is inside the quoted field, so the pattern sees it as one cell.
  CHECK(p.MatchesRecord("1,\"Dupont, Jean\",x", ',', scratch));
}

// Two copies must not share working buffers, since one may be handed to a
// worker thread while the other draws the screen.
TEST(PatternCopiesAreIndependent) {
  csv::Pattern original;
  std::string error;
  CHECK(original.Compile("[0-9]+", true, error));
  csv::Pattern copy = original;
  csv::Match a;
  csv::Match b;
  CHECK(copy.Find("abc123", 0, a));
  CHECK(original.Find("456def", 0, b));
  CHECK_EQ(a.begin, size_t{3});
  CHECK_EQ(b.begin, size_t{0});
}
