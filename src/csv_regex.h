#ifndef CSVTUI_CSV_REGEX_H
#define CSVTUI_CSV_REGEX_H

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace csv {

// Where a match starts and ends, as byte offsets into the text. Both land on
// UTF-8 character boundaries, because every construct that can consume a byte
// consumes whole characters.
struct Match {
  size_t begin = 0;
  size_t end = 0;

  size_t size() const { return end - begin; }
  bool empty() const { return end == begin; }
};

// A regular expression, compiled to a program run by a Thompson NFA
// simulation.
//
// std::regex is not used here on purpose. It backtracks, so a pattern like
// (a+)+b takes exponential time against input that nearly matches, and it
// recurses, so a long field can exhaust the stack. Both are unacceptable in a
// viewer built for files nothing else will open: a mistyped pattern must not
// hang or kill it. This runs every alternative in lockstep in a single pass,
// so the cost is bounded by pattern length times text length whatever the
// pattern says, and the matcher itself does not recurse.
//
// Supported syntax:
//   .            any one character (a whole UTF-8 sequence, not a byte)
//   [abc] [^a-z] classes, with ranges and negation
//   * + ?        repetition
//   {n} {n,} {n,m}
//   |  ( )       alternation and grouping
//   \d \D \w \W \s \S \t \n \r \f \v \\ and any escaped metacharacter
//   ^ $          the start and end of the cell
//   \b \B        a word boundary, and anything but one
//
// Not supported: backreferences and lookaround, which a Thompson NFA cannot
// express by construction. A backreference is refused at compile time rather
// than quietly read as something else, since \1 meaning a literal 1 would be a
// wrong answer dressed up as a working search. Groups are parsed for grouping
// only; the viewer needs the extent of the whole match, not its parts.
//
// Matching is leftmost-longest, which is the right rule for highlighting: it
// makes the highlighted run independent of how the alternation was ordered.
class Regex {
public:
  // Compiles `pattern`. On failure returns false and puts a message meant for
  // the status bar in `error`. `ignore_case` is folded in at compile time, so
  // matching itself does no case conversion.
  bool Compile(const std::string &pattern, bool ignore_case,
               std::string &error);

  // Leftmost-longest match beginning at or after `from`. A pattern able to
  // match nothing (`a*`) can report an empty match; callers that loop must
  // advance past it themselves.
  bool Find(const std::string &text, size_t from, Match &out) const;

  bool compiled() const { return !program_.empty(); }

private:
  enum class Op : std::uint8_t {
    Byte,  // consume one specific byte
    Class, // consume one byte belonging to set_[klass]
    Split, // try x, then y, consuming nothing
    Jmp,   // continue at x
    Bol,   // assert start of text
    Eol,   // assert end of text
    Word,  // assert a word boundary
    NoWord, // assert anything but a word boundary
    Match, // the pattern is satisfied
  };

  struct Inst {
    Op op = Op::Match;
    unsigned char byte = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t klass = -1;
  };

  // Working space, reused between calls: matching a column of twenty million
  // rows must not allocate per row. Mutable because it is scratch rather than
  // state -- and because it is held per object, a copy of a Regex shares
  // nothing with the original, which is what lets the worker thread match with
  // its own copy while the view draws with another.
  struct Scratch {
    std::vector<int> list_a;
    std::vector<int> list_b;
    std::vector<size_t> start_a;
    std::vector<size_t> start_b;
    std::vector<std::uint64_t> marks_a;
    std::vector<std::uint64_t> marks_b;
    std::vector<std::pair<int, size_t>> stack;
    // 64 bits so that stamping one per input byte cannot wrap around and make
    // a stale mark look current.
    std::uint64_t generation = 0;
  };

  void AddThread(std::vector<int> &list, std::vector<size_t> &starts,
                 std::vector<std::uint64_t> &marks, std::uint64_t gen, int pc,
                 size_t start, size_t pos, const std::string &text) const;

  // Works out which bytes a match can begin with, so that the scan can skip
  // positions where none can.
  void ComputeStartBytes();

  std::vector<Inst> program_;
  std::vector<std::bitset<256>> sets_;

  // Every non-empty match consumes its first byte at the position it starts
  // from, so a position holding a byte no match can open with cannot be the
  // start of one. Skipping those turns the search over a large file from a
  // simulation step per byte into a scan. Off when the pattern can match the
  // empty string, since then every position is a candidate.
  std::bitset<256> start_bytes_;
  bool can_skip_ = false;

  mutable Scratch scratch_;

  friend struct RegexCompiler;
};

// A pattern the viewer searches with, in either of the two flavours the user
// can choose between.
//
// The literal flavour is not "a regex without metacharacters": it is a plain
// substring search, the same one that has always run, kept because it is the
// path that has to stay quick over a file of many gigabytes and because `.`,
// `$` and `(` are ordinary characters in data. Regex is opted into.
//
// Case follows the smart-case rule in both flavours: a pattern typed entirely
// in lower case matches either case, and one carrying a capital is taken
// literally.
class Pattern {
public:
  Pattern() = default;

  // A bare string is a literal pattern. Implicit on purpose: literal is the
  // flavour the viewer starts in and the one every existing caller means, so
  // regex is the thing that has to be asked for rather than the thing that
  // has to be opted out of.
  Pattern(const char *literal);
  Pattern(const std::string &literal);

  // Returns false with a message in `error` only when `use_regex` is set and
  // the pattern does not compile. A literal pattern always compiles.
  bool Compile(const std::string &text, bool use_regex, std::string &error);

  // First match at or after `from`.
  bool Find(const std::string &text, size_t from, Match &out) const;

  // Last match beginning at or before `before`.
  bool FindLast(const std::string &text, size_t before, Match &out) const;

  // Whether any field of `record` matches. `scratch` is reused across calls so
  // that scanning a large file does not allocate per row.
  bool MatchesRecord(const std::string &record, char delimiter,
                     std::string &scratch) const;

  // Same text in the same flavour. "a.c" typed as a literal and as a regex are
  // two different questions, so both have to agree.
  bool operator==(const Pattern &other) const {
    return use_regex_ == other.use_regex_ && text_ == other.text_;
  }
  bool operator!=(const Pattern &other) const { return !(*this == other); }

  const std::string &text() const { return text_; }
  bool use_regex() const { return use_regex_; }
  bool ignore_case() const { return ignore_case_; }
  bool empty() const { return text_.empty(); }

private:
  std::string text_;
  bool use_regex_ = false;
  bool ignore_case_ = true;
  Regex regex_;
};

} // namespace csv

#endif // CSVTUI_CSV_REGEX_H
