#include "csv_regex.h"

#include "csv_parser.h"

#include <algorithm>
#include <utility>

namespace csv {
namespace {

// Ceilings, all of them there so that a pattern typed into a prompt cannot
// cost more than the file being searched. A program that would exceed the
// first is refused rather than truncated; a refusal is a message, a truncation
// is a wrong answer.
constexpr size_t kMaxProgram = 20000; // instructions
constexpr int kMaxDepth = 64;         // nested groups
constexpr int kMaxRepeat = 1000;      // the n in {n,m}

unsigned char LowerByte(unsigned char b) {
  return (b >= 'A' && b <= 'Z') ? static_cast<unsigned char>(b - 'A' + 'a') : b;
}

unsigned char UpperByte(unsigned char b) {
  return (b >= 'a' && b <= 'z') ? static_cast<unsigned char>(b - 'a' + 'A') : b;
}

// Both cases of every ASCII letter present, so that matching never folds.
void FoldCase(std::bitset<256> &set) {
  for (int b = 'A'; b <= 'Z'; ++b) {
    if (set.test(static_cast<size_t>(b)))
      set.set(static_cast<size_t>(LowerByte(static_cast<unsigned char>(b))));
  }
  for (int b = 'a'; b <= 'z'; ++b) {
    if (set.test(static_cast<size_t>(b)))
      set.set(static_cast<size_t>(UpperByte(static_cast<unsigned char>(b))));
  }
}

void AddRange(std::bitset<256> &set, unsigned char lo, unsigned char hi) {
  for (int b = lo; b <= hi; ++b)
    set.set(static_cast<size_t>(b));
}

std::bitset<256> DigitSet() {
  std::bitset<256> s;
  AddRange(s, '0', '9');
  return s;
}

std::bitset<256> WordSet() {
  std::bitset<256> s;
  AddRange(s, '0', '9');
  AddRange(s, 'A', 'Z');
  AddRange(s, 'a', 'z');
  s.set('_');
  return s;
}

// Everything the set does not hold, minus the bytes that can only appear in
// the middle of a UTF-8 character: a match must never end inside one.
std::bitset<256> Complement(std::bitset<256> set) {
  set.flip();
  for (int b = 0x80; b <= 0xBF; ++b)
    set.reset(static_cast<size_t>(b));
  return set;
}

bool IsWordByte(unsigned char b) {
  return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') ||
         (b >= 'a' && b <= 'z') || b == '_';
}

std::bitset<256> SpaceSet() {
  std::bitset<256> s;
  for (char c : {' ', '\t', '\n', '\r', '\f', '\v'})
    s.set(static_cast<size_t>(static_cast<unsigned char>(c)));
  return s;
}

// The syntax tree. Kept between parsing and emission because {n,m} is done by
// repeating a subtree, which is far easier to express here than over a
// half-built program.
struct Node {
  enum class Kind {
    Empty,
    Byte,
    Class,
    Any,
    Concat,
    Alternate,
    Repeat,
    Bol,
    Eol,
    Word,
    NoWord,
  };

  Kind kind = Kind::Empty;
  unsigned char byte = 0;
  std::bitset<256> set;
  std::vector<Node> kids;
  int min = 0;
  int max = -1; // -1 means unbounded
};

Node MakeByte(unsigned char b, bool ignore_case) {
  Node n;
  // A letter under smart case becomes a two-element class rather than a byte,
  // which keeps the fold at compile time where it costs nothing.
  if (ignore_case && ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z'))) {
    n.kind = Node::Kind::Class;
    n.set.set(LowerByte(b));
    n.set.set(UpperByte(b));
    return n;
  }
  n.kind = Node::Kind::Byte;
  n.byte = b;
  return n;
}

struct Parser {
  const std::string &pattern;
  bool ignore_case = true;
  size_t at = 0;
  int depth = 0;
  std::string error;

  bool Done() const { return at >= pattern.size(); }
  unsigned char Peek() const { return static_cast<unsigned char>(pattern[at]); }
  unsigned char Take() { return static_cast<unsigned char>(pattern[at++]); }

  bool Fail(const std::string &message) {
    if (error.empty())
      error = message;
    return false;
  }

  // alternate := concat ('|' concat)*
  bool ParseAlternate(Node &out) {
    std::vector<Node> branches;
    Node first;
    if (!ParseConcat(first))
      return false;
    branches.push_back(std::move(first));

    while (!Done() && Peek() == '|') {
      ++at;
      Node next;
      if (!ParseConcat(next))
        return false;
      branches.push_back(std::move(next));
    }

    if (branches.size() == 1) {
      out = std::move(branches.front());
      return true;
    }
    out.kind = Node::Kind::Alternate;
    out.kids = std::move(branches);
    return true;
  }

  // concat := repeat*
  bool ParseConcat(Node &out) {
    std::vector<Node> items;
    while (!Done() && Peek() != '|' && Peek() != ')') {
      Node item;
      if (!ParseRepeat(item))
        return false;
      items.push_back(std::move(item));
    }

    if (items.empty()) {
      out = Node(); // an empty branch, as in "a|" -- matches nothing at all
      return true;
    }
    if (items.size() == 1) {
      out = std::move(items.front());
      return true;
    }
    out.kind = Node::Kind::Concat;
    out.kids = std::move(items);
    return true;
  }

  // repeat := atom ('*' | '+' | '?' | '{n,m}') '?'?
  //
  // One quantifier per atom, as everywhere else. Stacking them the way an
  // earlier version did turns "a+?" into "(a+)?", which matches the empty
  // string -- a search for one-or-more that finds nothing at all.
  bool ParseRepeat(Node &out) {
    Node atom;
    if (!ParseAtom(atom))
      return false;
    if (Done()) {
      out = std::move(atom);
      return true;
    }

    int min = 0;
    int max = -1;
    bool quantified = false;
    const unsigned char c = Peek();
    if (c == '*') {
      ++at;
      quantified = true;
    } else if (c == '+') {
      ++at;
      min = 1;
      quantified = true;
    } else if (c == '?') {
      ++at;
      max = 1;
      quantified = true;
    } else if (c == '{') {
      const Bound bound = ParseBound(min, max);
      if (bound == Bound::Error)
        return false;
      quantified = bound == Bound::Parsed;
      // NotABound leaves the brace to be read as an ordinary character.
    }

    if (!quantified) {
      out = std::move(atom);
      return true;
    }

    if (atom.kind == Node::Kind::Bol || atom.kind == Node::Kind::Eol ||
        atom.kind == Node::Kind::Word || atom.kind == Node::Kind::NoWord)
      return Fail("nothing to repeat");

    // A trailing '?' asks for the shortest match rather than the longest.
    // This engine reports leftmost-longest, so it changes nothing about what
    // matches -- but it has to be eaten, or it reads as a second quantifier.
    if (!Done() && Peek() == '?')
      ++at;

    if (!Done() && (Peek() == '*' || Peek() == '+' || Peek() == '?'))
      return Fail("nothing to repeat");
    if (!Done() && Peek() == '{') {
      // A bound here is a second quantifier too, and has to be refused rather
      // than fall through to being read as the literal text "{2}".
      const size_t save = at;
      int again_min = 0;
      int again_max = -1;
      if (ParseBound(again_min, again_max) != Bound::NotABound)
        return Fail("nothing to repeat");
      at = save;
    }

    out.kind = Node::Kind::Repeat;
    out.min = min;
    out.max = max;
    out.kids.push_back(std::move(atom));
    return true;
  }

  enum class Bound { Parsed, NotABound, Error };

  // A '{' that does not open a well-formed bound is an ordinary character, the
  // way every other engine treats it -- "{" alone is a common thing to search
  // for in data and refusing it would be tiresome. On NotABound the read
  // position is put back so the brace can be taken as a literal.
  Bound ParseBound(int &min, int &max) {
    const size_t save = at;
    ++at; // '{'
    int lo = 0;
    if (!ParseInt(lo)) {
      at = save;
      return Bound::NotABound;
    }

    int hi = lo;
    if (!Done() && Peek() == ',') {
      ++at;
      if (!Done() && Peek() == '}') {
        hi = -1;
      } else if (!ParseInt(hi)) {
        at = save;
        return Bound::NotABound;
      }
    }

    if (Done() || Peek() != '}') {
      at = save;
      return Bound::NotABound;
    }
    ++at; // '}'

    if (lo > kMaxRepeat || hi > kMaxRepeat) {
      Fail("repeat count too large");
      return Bound::Error;
    }
    if (hi >= 0 && hi < lo) {
      Fail("repeat range is backwards");
      return Bound::Error;
    }

    min = lo;
    max = hi;
    return Bound::Parsed;
  }

  bool ParseInt(int &out) {
    if (Done() || Peek() < '0' || Peek() > '9')
      return false;
    long value = 0;
    while (!Done() && Peek() >= '0' && Peek() <= '9') {
      value = value * 10 + (Take() - '0');
      if (value > kMaxRepeat)
        value = kMaxRepeat + 1; // clamp, the caller refuses it
    }
    out = static_cast<int>(value);
    return true;
  }

  bool ParseAtom(Node &out) {
    if (Done())
      return Fail("pattern ends early");

    const unsigned char c = Peek();
    switch (c) {
    case '(': {
      ++at;
      if (++depth > kMaxDepth)
        return Fail("groups nested too deeply");
      // (?:...) is accepted so that habit does not produce a surprise; every
      // group here is non-capturing anyway.
      if (at + 1 < pattern.size() && pattern[at] == '?' && pattern[at + 1] == ':')
        at += 2;
      if (!ParseAlternate(out))
        return false;
      if (Done() || Peek() != ')')
        return Fail("unclosed (");
      ++at;
      --depth;
      return true;
    }
    case ')':
      return Fail("unmatched )");
    case '[':
      return ParseClass(out);
    case '.':
      ++at;
      out.kind = Node::Kind::Any;
      return true;
    case '^':
      ++at;
      out.kind = Node::Kind::Bol;
      return true;
    case '$':
      ++at;
      out.kind = Node::Kind::Eol;
      return true;
    case '*':
    case '+':
    case '?':
      return Fail("nothing to repeat");
    case '\\':
      return ParseEscape(out);
    default:
      ++at;
      out = MakeByte(c, ignore_case);
      return true;
    }
  }

  bool ParseEscape(Node &out) {
    ++at; // backslash
    if (Done())
      return Fail("pattern ends with a backslash");
    const unsigned char c = Take();

    std::bitset<256> set;
    bool negate = false;
    switch (c) {
    case 'd':
      set = DigitSet();
      break;
    case 'D':
      set = DigitSet();
      negate = true;
      break;
    case 'w':
      set = WordSet();
      break;
    case 'W':
      set = WordSet();
      negate = true;
      break;
    case 's':
      set = SpaceSet();
      break;
    case 'S':
      set = SpaceSet();
      negate = true;
      break;
    case 't':
      out = MakeByte('\t', false);
      return true;
    case 'n':
      out = MakeByte('\n', false);
      return true;
    case 'r':
      out = MakeByte('\r', false);
      return true;
    case 'f':
      out = MakeByte('\f', false);
      return true;
    case 'v':
      out = MakeByte('\v', false);
      return true;
    case 'b':
      out.kind = Node::Kind::Word;
      return true;
    case 'B':
      out.kind = Node::Kind::NoWord;
      return true;
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
      // Refused rather than read as the digit itself: a search that quietly
      // means something other than what was typed is worse than one that says
      // it cannot do it.
      return Fail("backreferences are not supported");
    case '0':
    case 'c':
    case 'x':
    case 'u':
    case 'p':
    case 'P':
    case 'k':
      // Escapes other engines give a meaning that this one does not implement.
      // Same reasoning as above: taking \c as a literal c would answer a
      // different question from the one that was asked.
      return Fail(std::string("\\") + static_cast<char>(c) +
                  " is not supported");
    default:
      // Any other escape is the character itself, which covers \. \* \\ and
      // the rest without listing them.
      out = MakeByte(c, ignore_case);
      return true;
    }

    if (negate) {
      set.flip();
      // A negated class must not match the middle of a character, or a match
      // could end between two bytes of one.
      for (int b = 0x80; b <= 0xBF; ++b)
        set.reset(static_cast<size_t>(b));
    }
    out.kind = Node::Kind::Class;
    out.set = set;
    return true;
  }

  bool ParseClass(Node &out) {
    ++at; // '['
    bool negate = false;
    if (!Done() && Peek() == '^') {
      negate = true;
      ++at;
    }

    std::bitset<256> set;
    bool first = true;
    while (true) {
      if (Done())
        return Fail("unclosed [");
      unsigned char c = Peek();
      if (c == ']' && !first) {
        ++at;
        break;
      }
      first = false;
      ++at;

      // A member is a single byte, or an escape standing for a whole set.
      bool member_is_set = false;
      std::bitset<256> member_set;
      if (c == '\\') {
        if (Done())
          return Fail("pattern ends with a backslash");
        const unsigned char e = Take();
        switch (e) {
        case 'd':
          member_set = DigitSet();
          member_is_set = true;
          break;
        case 'w':
          member_set = WordSet();
          member_is_set = true;
          break;
        case 's':
          member_set = SpaceSet();
          member_is_set = true;
          break;
        case 'D':
          member_set = Complement(DigitSet());
          member_is_set = true;
          break;
        case 'W':
          member_set = Complement(WordSet());
          member_is_set = true;
          break;
        case 'S':
          member_set = Complement(SpaceSet());
          member_is_set = true;
          break;
        case 't':
          c = '\t';
          break;
        case 'n':
          c = '\n';
          break;
        case 'r':
          c = '\r';
          break;
        case 'f':
          c = '\f';
          break;
        case 'v':
          c = '\v';
          break;
        case 'b':
          c = '\b'; // inside a class this is a backspace, not a boundary
          break;
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
        case 'c':
        case 'x':
        case 'u':
        case 'p':
        case 'P':
        case 'k':
          return Fail(std::string("\\") + static_cast<char>(e) +
                      " is not supported");
        default:
          c = e;
          break;
        }
      }

      if (member_is_set) {
        set |= member_set;
        continue;
      }

      // A '-' that is not the last character opens a range.
      if (!Done() && Peek() == '-' && at + 1 < pattern.size() &&
          pattern[at + 1] != ']') {
        ++at; // '-'
        unsigned char hi = Take();
        if (hi == '\\') {
          if (Done())
            return Fail("pattern ends with a backslash");
          hi = Take();
        }
        if (hi < c)
          return Fail("range is backwards in [ ]");
        AddRange(set, c, hi);
        continue;
      }

      set.set(c);
    }

    if (ignore_case)
      FoldCase(set);
    if (negate) {
      set.flip();
      for (int b = 0x80; b <= 0xBF; ++b)
        set.reset(static_cast<size_t>(b));
    }

    out.kind = Node::Kind::Class;
    out.set = set;
    return true;
  }
};

} // namespace

// The emitter lives outside the anonymous namespace so it can reach the
// private instruction type it is filling in.
struct RegexCompiler {
  std::vector<Regex::Inst> &program;
  std::vector<std::bitset<256>> &sets;
  bool overflow = false;

  int Emit(Regex::Inst inst) {
    if (program.size() >= kMaxProgram) {
      overflow = true;
      return 0;
    }
    program.push_back(inst);
    return static_cast<int>(program.size()) - 1;
  }

  int Here() const { return static_cast<int>(program.size()); }

  int AddSet(const std::bitset<256> &set) {
    sets.push_back(set);
    return static_cast<int>(sets.size()) - 1;
  }

  void EmitByte(unsigned char b) {
    Regex::Inst inst;
    inst.op = Regex::Op::Byte;
    inst.byte = b;
    Emit(inst);
  }

  void EmitClass(const std::bitset<256> &set) {
    Regex::Inst inst;
    inst.op = Regex::Op::Class;
    inst.klass = AddSet(set);
    Emit(inst);
  }

  // '.' consumes one character, not one byte: matching half of an accented
  // letter would put a highlight boundary inside it and render as rubbish.
  // The four shapes below are exactly the well-formed UTF-8 sequences.
  void EmitAny() {
    std::bitset<256> ascii;
    AddRange(ascii, 0x00, 0x09);
    AddRange(ascii, 0x0B, 0x7F); // '.' skips a newline, as it does everywhere
    std::bitset<256> tail;
    AddRange(tail, 0x80, 0xBF);

    std::bitset<256> lead2, lead3, lead4;
    AddRange(lead2, 0xC2, 0xDF);
    AddRange(lead3, 0xE0, 0xEF);
    AddRange(lead4, 0xF0, 0xF4);

    // Split into the four alternatives, each falling through to a shared end.
    std::vector<int> jumps;
    const std::bitset<256> *leads[3] = {&lead2, &lead3, &lead4};
    const int tails[3] = {1, 2, 3};

    Regex::Inst split;
    split.op = Regex::Op::Split;
    int sp = Emit(split);
    program[static_cast<size_t>(sp)].x = Here();
    EmitClass(ascii);
    Regex::Inst jmp;
    jmp.op = Regex::Op::Jmp;
    jumps.push_back(Emit(jmp));

    for (int i = 0; i < 3; ++i) {
      program[static_cast<size_t>(sp)].y = Here();
      if (i < 2) {
        Regex::Inst next;
        next.op = Regex::Op::Split;
        sp = Emit(next);
        program[static_cast<size_t>(sp)].x = Here();
      }
      EmitClass(*leads[i]);
      for (int t = 0; t < tails[i]; ++t)
        EmitClass(tail);
      if (i < 2) {
        Regex::Inst j;
        j.op = Regex::Op::Jmp;
        jumps.push_back(Emit(j));
      }
    }

    const int end = Here();
    for (int j : jumps)
      program[static_cast<size_t>(j)].x = end;
  }

  void EmitNode(const Node &node) {
    if (overflow)
      return;

    switch (node.kind) {
    case Node::Kind::Empty:
      break;
    case Node::Kind::Byte:
      EmitByte(node.byte);
      break;
    case Node::Kind::Class:
      EmitClass(node.set);
      break;
    case Node::Kind::Any:
      EmitAny();
      break;
    case Node::Kind::Bol: {
      Regex::Inst inst;
      inst.op = Regex::Op::Bol;
      Emit(inst);
      break;
    }
    case Node::Kind::Eol: {
      Regex::Inst inst;
      inst.op = Regex::Op::Eol;
      Emit(inst);
      break;
    }
    case Node::Kind::Word: {
      Regex::Inst inst;
      inst.op = Regex::Op::Word;
      Emit(inst);
      break;
    }
    case Node::Kind::NoWord: {
      Regex::Inst inst;
      inst.op = Regex::Op::NoWord;
      Emit(inst);
      break;
    }
    case Node::Kind::Concat:
      for (const Node &kid : node.kids)
        EmitNode(kid);
      break;
    case Node::Kind::Alternate:
      EmitAlternate(node);
      break;
    case Node::Kind::Repeat:
      EmitRepeat(node);
      break;
    }
  }

  void EmitAlternate(const Node &node) {
    std::vector<int> jumps;
    const size_t count = node.kids.size();
    for (size_t i = 0; i < count; ++i) {
      if (overflow)
        return;
      if (i + 1 < count) {
        Regex::Inst split;
        split.op = Regex::Op::Split;
        const int sp = Emit(split);
        program[static_cast<size_t>(sp)].x = Here();
        EmitNode(node.kids[i]);
        Regex::Inst jmp;
        jmp.op = Regex::Op::Jmp;
        jumps.push_back(Emit(jmp));
        program[static_cast<size_t>(sp)].y = Here();
      } else {
        EmitNode(node.kids[i]);
      }
    }
    const int end = Here();
    for (int j : jumps)
      program[static_cast<size_t>(j)].x = end;
  }

  void EmitStar(const Node &body) {
    //   L1: Split L2, L3
    //   L2: <body>
    //       Jmp L1
    //   L3:
    Regex::Inst split;
    split.op = Regex::Op::Split;
    const int l1 = Emit(split);
    program[static_cast<size_t>(l1)].x = Here();
    EmitNode(body);
    Regex::Inst jmp;
    jmp.op = Regex::Op::Jmp;
    const int back = Emit(jmp);
    program[static_cast<size_t>(back)].x = l1;
    program[static_cast<size_t>(l1)].y = Here();
  }

  void EmitOptional(const Node &body) {
    Regex::Inst split;
    split.op = Regex::Op::Split;
    const int sp = Emit(split);
    program[static_cast<size_t>(sp)].x = Here();
    EmitNode(body);
    program[static_cast<size_t>(sp)].y = Here();
  }

  void EmitRepeat(const Node &node) {
    const Node &body = node.kids.front();

    for (int i = 0; i < node.min; ++i) {
      if (overflow)
        return;
      EmitNode(body);
    }

    // Unbounded: the copies already emitted cover the minimum, and a star
    // covers the rest. a+ arrives here as a{1,}.
    if (node.max < 0) {
      EmitStar(body);
      return;
    }

    // A bounded tail of independent optionals. Nesting them would express the
    // same language for a matcher that never reports groups.
    for (int i = node.min; i < node.max; ++i) {
      if (overflow)
        return;
      EmitOptional(body);
    }
  }
};

bool Regex::Compile(const std::string &pattern, bool ignore_case,
                    std::string &error) {
  program_.clear();
  sets_.clear();
  error.clear();

  if (pattern.empty()) {
    error = "empty pattern";
    return false;
  }

  Parser parser{pattern, ignore_case, 0, 0, std::string()};
  Node root;
  if (!parser.ParseAlternate(root)) {
    error = parser.error.empty() ? "invalid pattern" : parser.error;
    program_.clear();
    return false;
  }
  if (!parser.Done()) {
    error = parser.error.empty() ? "unmatched )" : parser.error;
    program_.clear();
    return false;
  }

  RegexCompiler compiler{program_, sets_, false};
  compiler.EmitNode(root);
  Inst match;
  match.op = Op::Match;
  compiler.Emit(match);

  if (compiler.overflow) {
    error = "pattern is too complicated";
    program_.clear();
    sets_.clear();
    return false;
  }

  ComputeStartBytes();

  scratch_.marks_a.assign(program_.size(), 0);
  scratch_.marks_b.assign(program_.size(), 0);
  scratch_.start_a.assign(program_.size(), 0);
  scratch_.start_b.assign(program_.size(), 0);
  scratch_.generation = 0;
  return true;
}

void Regex::ComputeStartBytes() {
  start_bytes_.reset();
  can_skip_ = false;
  if (program_.empty())
    return;

  // Walk the instructions reachable from the start without consuming
  // anything. Assertions are stepped over rather than evaluated: they hold at
  // some positions and not others, and assuming they hold can only widen the
  // set, which stays correct.
  std::vector<char> seen(program_.size(), 0);
  std::vector<int> stack{0};
  bool matches_empty = false;

  while (!stack.empty()) {
    const int pc = stack.back();
    stack.pop_back();
    if (pc < 0 || static_cast<size_t>(pc) >= program_.size())
      continue;
    if (seen[static_cast<size_t>(pc)])
      continue;
    seen[static_cast<size_t>(pc)] = 1;

    const Inst &inst = program_[static_cast<size_t>(pc)];
    switch (inst.op) {
    case Op::Jmp:
      stack.push_back(inst.x);
      break;
    case Op::Split:
      stack.push_back(inst.x);
      stack.push_back(inst.y);
      break;
    case Op::Bol:
    case Op::Eol:
    case Op::Word:
    case Op::NoWord:
      stack.push_back(pc + 1);
      break;
    case Op::Byte:
      start_bytes_.set(inst.byte);
      break;
    case Op::Class:
      start_bytes_ |= sets_[static_cast<size_t>(inst.klass)];
      break;
    case Op::Match:
      // Reachable without consuming anything, so the pattern matches the
      // empty string and every position is a possible start.
      matches_empty = true;
      break;
    }
  }

  can_skip_ = !matches_empty && start_bytes_.any();
}

void Regex::AddThread(std::vector<int> &list, std::vector<size_t> &starts,
                      std::vector<std::uint64_t> &marks, std::uint64_t gen,
                      int pc, size_t start, size_t pos,
                      const std::string &text) const {
  // An explicit stack, not recursion: a program is allowed to be large and the
  // matcher must not be the thing that runs out of stack.
  scratch_.stack.clear();
  scratch_.stack.push_back({pc, start});

  while (!scratch_.stack.empty()) {
    const auto item = scratch_.stack.back();
    scratch_.stack.pop_back();
    const int p = item.first;
    if (p < 0 || static_cast<size_t>(p) >= program_.size())
      continue;
    // Also what stops an epsilon loop such as (a*)* from spinning.
    if (marks[static_cast<size_t>(p)] == gen)
      continue;
    marks[static_cast<size_t>(p)] = gen;

    const Inst &inst = program_[static_cast<size_t>(p)];
    switch (inst.op) {
    case Op::Jmp:
      scratch_.stack.push_back({inst.x, item.second});
      break;
    case Op::Split:
      // y first so that x comes off the stack first and keeps program order.
      scratch_.stack.push_back({inst.y, item.second});
      scratch_.stack.push_back({inst.x, item.second});
      break;
    case Op::Bol:
      if (pos == 0)
        scratch_.stack.push_back({p + 1, item.second});
      break;
    case Op::Eol:
      if (pos == text.size())
        scratch_.stack.push_back({p + 1, item.second});
      break;
    case Op::Word:
    case Op::NoWord: {
      const bool before =
          pos > 0 && IsWordByte(static_cast<unsigned char>(text[pos - 1]));
      const bool after = pos < text.size() &&
                         IsWordByte(static_cast<unsigned char>(text[pos]));
      const bool boundary = before != after;
      if (boundary == (inst.op == Op::Word))
        scratch_.stack.push_back({p + 1, item.second});
      break;
    }
    default:
      list.push_back(p);
      starts[static_cast<size_t>(p)] = item.second;
      break;
    }
  }
}

bool Regex::Find(const std::string &text, size_t from, Match &out) const {
  if (program_.empty() || from > text.size())
    return false;

  std::vector<int> &clist = scratch_.list_a;
  std::vector<int> &nlist = scratch_.list_b;
  std::vector<size_t> &cstart = scratch_.start_a;
  std::vector<size_t> &nstart = scratch_.start_b;
  std::vector<std::uint64_t> &cmark = scratch_.marks_a;
  std::vector<std::uint64_t> &nmark = scratch_.marks_b;

  clist.clear();
  nlist.clear();

  bool found = false;
  Match best;
  size_t pos = from;
  std::uint64_t gen = ++scratch_.generation;

  for (;;) {
    // With nothing in flight and nothing found, positions that cannot begin a
    // match are not worth simulating: run over them instead.
    if (!found && can_skip_ && clist.empty()) {
      while (pos < text.size() &&
             !start_bytes_.test(static_cast<unsigned char>(text[pos])))
        ++pos;
    }

    // A new thread starting here, appended after the threads already running
    // so that the first writer of a program counter is always the one with the
    // earliest start -- which is what makes the result leftmost.
    if (!found)
      AddThread(clist, cstart, cmark, gen, 0, pos, pos, text);

    for (int pc : clist) {
      if (program_[static_cast<size_t>(pc)].op != Op::Match)
        continue;
      const size_t start = cstart[static_cast<size_t>(pc)];
      if (!found || start < best.begin ||
          (start == best.begin && pos > best.end)) {
        best.begin = start;
        best.end = pos;
        found = true;
      }
    }

    if (pos >= text.size())
      break;
    if (clist.empty() && found)
      break;

    const unsigned char b = static_cast<unsigned char>(text[pos]);
    gen = ++scratch_.generation;
    nlist.clear();
    for (int pc : clist) {
      const Inst &inst = program_[static_cast<size_t>(pc)];
      bool consumes = false;
      if (inst.op == Op::Byte)
        consumes = inst.byte == b;
      else if (inst.op == Op::Class)
        consumes = sets_[static_cast<size_t>(inst.klass)].test(b);
      if (consumes)
        AddThread(nlist, nstart, nmark, gen, pc + 1,
                  cstart[static_cast<size_t>(pc)], pos + 1, text);
    }

    clist.swap(nlist);
    cstart.swap(nstart);
    cmark.swap(nmark);
    ++pos;
  }

  if (found)
    out = best;
  return found;
}

Pattern::Pattern(const char *literal) {
  std::string ignored;
  Compile(literal == nullptr ? std::string() : std::string(literal), false,
          ignored);
}

Pattern::Pattern(const std::string &literal) {
  std::string ignored;
  Compile(literal, false, ignored);
}

bool Pattern::Compile(const std::string &text, bool use_regex,
                      std::string &error) {
  error.clear();
  text_ = text;
  use_regex_ = use_regex;
  ignore_case_ = SmartCaseInsensitive(text);
  regex_ = Regex();

  if (!use_regex_ || text.empty())
    return true;
  return regex_.Compile(text, ignore_case_, error);
}

bool Pattern::Find(const std::string &text, size_t from, Match &out) const {
  if (text_.empty())
    return false;
  if (!use_regex_) {
    const size_t at = FindFrom(text, text_, from, ignore_case_);
    if (at == std::string::npos)
      return false;
    out.begin = at;
    out.end = at + text_.size();
    return true;
  }
  return regex_.Find(text, from, out);
}

bool Pattern::FindLast(const std::string &text, size_t before,
                       Match &out) const {
  if (text_.empty())
    return false;
  if (!use_regex_) {
    const size_t at = FindLastBefore(text, text_, before, ignore_case_);
    if (at == std::string::npos)
      return false;
    out.begin = at;
    out.end = at + text_.size();
    return true;
  }

  bool found = false;
  Match current;
  size_t from = 0;
  while (from <= text.size() && regex_.Find(text, from, current)) {
    if (current.begin > before)
      break;
    out = current;
    found = true;
    from = current.empty() ? NextCharBoundary(text, current.begin) : current.end;
  }
  return found;
}

bool Pattern::MatchesRecord(const std::string &record, char delimiter,
                            std::string &scratch) const {
  if (text_.empty())
    return false;
  if (!use_regex_)
    return RecordContains(record, delimiter, text_, ignore_case_, scratch);

  bool hit = false;
  Match ignored;
  detail::ForEachField(record, delimiter, scratch,
                       [&](size_t, const std::string &value) {
                         if (!regex_.Find(value, 0, ignored))
                           return true;
                         hit = true;
                         return false;
                       });
  return hit;
}

} // namespace csv
