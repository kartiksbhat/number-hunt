// check.cpp: checks your code the way a reviewer would.
//
// Build it and run it in this folder (on Windows, type .\check instead of ./check):
//
//     g++ -std=c++17 -Wall -o check check.cpp game.cpp
//     ./check
//
// Each line says PASS or FAIL, and a FAIL line says what came back instead. Build check again after every
// change: it holds a copy of your code from the moment it was built. The checks type into your functions
// and read what they print, and checks that save files use temporary files, so your own files stay as they
// are. You do not need to change this file.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <io.h>
#include <atomic>
#include <chrono>
#include <thread>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "game.hpp"
#include <cstdlib>
#include <set>
#include <tuple>

namespace kitcheck {

constexpr int kSeconds = 10;                      // the most time one check may take
constexpr std::size_t kMaxOutput = 200000;        // the most a check lets your code print

// ---------------------------------------------------------------- what a check can report
struct Failed : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct TooMuchOutput : std::runtime_error {
    TooMuchOutput() : std::runtime_error("") {}
};
struct TypingUsedUp : std::runtime_error {
    TypingUsedUp() : std::runtime_error("") {}
};
struct ReadKeyboard : std::runtime_error {
    ReadKeyboard() : std::runtime_error("") {}
};

void expect(bool ok, const std::string& message) {
    if (!ok) throw Failed(message);
}

// ---------------------------------------------------------------- how values look in a FAIL line
std::string show(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
}
std::string show(const char* text) { return show(std::string(text)); }
std::string show(char c) { return std::string("'") + c + "'"; }
std::string show(bool b) { return b ? "true" : "false"; }
std::string show(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    std::ostringstream s;
    s << std::setprecision(12) << x;
    return s.str();
}
template <class T>
std::enable_if_t<std::is_integral_v<T>, std::string> show(T value) { return std::to_string(value); }
template <class T>
std::string show(const std::optional<T>& value) { return value ? show(*value) : "nothing (std::nullopt)"; }
template <class T>
std::string show(const std::vector<T>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? ", " : "") + show(values[i]);
    return out + "}";
}

// ---------------------------------------------------------------- text helpers
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// The last few lines of a screen, to show in a FAIL line.
std::string tail(const std::string& screen, std::size_t n = 6) {
    std::vector<std::string> lines = lines_of(screen);
    while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) lines.pop_back();
    if (lines.empty()) return "\n| (nothing was printed)";
    std::string out;
    for (std::size_t i = lines.size() > n ? lines.size() - n : 0; i < lines.size(); ++i) {
        std::string line = lines[i].size() > 88 ? lines[i].substr(0, 85) + "..." : lines[i];
        out += "\n| " + line;
    }
    return out;
}

bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

// ---------------------------------------------------------------- files
std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Failed("could not open " + path + ": run check in the starter folder (the one with check.cpp)");
    std::ostringstream text;
    text << file.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void write_file(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

// A file in this folder for one check, deleted when the check ends. .gitignore keeps check-temp-* out of git.
struct TempFile {
    std::string path;
    explicit TempFile(const std::string& name, const std::string& text = "") : path("check-temp-" + name) {
        std::remove(path.c_str());
        if (!text.empty()) write_file(path, text);
    }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

// ---------------------------------------------------------------- a pretend keyboard and screen
// Screen collects what your code prints. It stops a check that prints far too much (a loop that never ends).
class Screen : public std::streambuf {
public:
    std::string text;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (text.size() >= kMaxOutput) throw TooMuchOutput();
        text.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        if (text.size() + static_cast<std::size_t>(n) > kMaxOutput) throw TooMuchOutput();
        text.append(s, static_cast<std::size_t>(n));
        return n;
    }
};

// Keys hands your code one typed line at a time, like a person pressing Enter, and shows each line on the
// screen when your code reads it. After the last line it says "end of input", the way Ctrl+Z or Ctrl+D does.
class Keys : public std::streambuf {
public:
    Keys(std::vector<std::string> lines, Screen* echo) : lines_(std::move(lines)), echo_(echo) {}

protected:
    int_type underflow() override {
        if (gptr() < egptr()) return traits_type::to_int_type(*gptr());
        if (next_ >= lines_.size()) {
            if (++reads_after_end_ > 200) throw TypingUsedUp();
            return traits_type::eof();
        }
        line_ = lines_[next_++] + "\n";
        if (echo_) echo_->text += line_;
        setg(&line_[0], &line_[0], &line_[0] + line_.size());
        return traits_type::to_int_type(*gptr());
    }

private:
    std::vector<std::string> lines_;
    Screen* echo_;
    std::size_t next_ = 0;
    int reads_after_end_ = 0;
    std::string line_;
};

// A session: in is the keyboard (the lines you give), out is the screen. screen() is everything shown,
// typed lines included, as a terminal would show it.
struct Session {
    Screen shown;
    Keys keys;
    std::istream in;
    std::ostream out;
    explicit Session(std::vector<std::string> typed = {})
        : keys(std::move(typed), &shown), in(&keys), out(&shown) {
        in.exceptions(std::ios::badbit);
        out.exceptions(std::ios::badbit);
    }
    const std::string& screen() const { return shown.text; }
};

// Stands in for std::cin during a check: the checks type through the in stream your functions receive.
class NoKeyboard : public std::streambuf {
protected:
    int_type underflow() override { throw ReadKeyboard(); }
};

// ---------------------------------------------------------------- the list of checks
struct Check {
    std::string name;
    void (*fn)();
};

std::vector<Check>& all_checks() {
    static std::vector<Check> list;
    return list;
}

bool add(const char* name, void (*fn)()) {
    all_checks().push_back({name, fn});
    return true;
}

#define KIT_JOIN2(a, b) a##b
#define KIT_JOIN(a, b) KIT_JOIN2(a, b)
#define CHECK(name)                                                                                    \
    static void KIT_JOIN(kit_check_, __LINE__)();                                                     \
    [[maybe_unused]] static const bool KIT_JOIN(kit_added_, __LINE__) =                               \
        add(name, KIT_JOIN(kit_check_, __LINE__));                                                     \
    static void KIT_JOIN(kit_check_, __LINE__)()

// ---------------------------------------------------------------- the checks for this task
std::string hint_name(Hint h) {
    switch (h) {
    case Hint::TooLow: return "Hint::TooLow";
    case Hint::TooHigh: return "Hint::TooHigh";
    case Hint::Correct: return "Hint::Correct";
    }
    return "an unknown Hint";
}

std::string round_text(const Round& r) {
    return "guesses " + show(r.guesses) + ", found " + show(r.found) + ", ended " + show(r.ended);
}

// The secret numbers run(seed) will use: the first numbers pick_number gives after std::srand(seed).
std::vector<int> numbers_for(unsigned seed, int how_many) {
    std::srand(seed);
    std::vector<int> numbers;
    for (int i = 0; i < how_many; ++i) numbers.push_back(pick_number(kLowest, kHighest));
    return numbers;
}

const std::string kSeedHelp =
    " run() should call std::srand(seed) once, at the start, then pick_number(1, 100) once per round, and "
    "std::rand() nowhere else.";

CHECK("the welcome names the range and the number of guesses") {
    expect(contains(WELCOME, "1 to 100"), "the welcome should say the number is from 1 to 100");
    expect(contains(WELCOME, "10 guesses"), "the welcome should say there are 10 guesses");
}

CHECK("pick_number(1, 100) stays from 1 to 100, and gives every one of them in time") {
    std::srand(2024);
    std::set<int> seen;
    for (int i = 0; i < 20000; ++i) {
        int n = pick_number(1, 100);
        expect(n >= 1 && n <= 100, "pick_number(1, 100) gave " + show(n) + ", which is outside 1 to 100");
        seen.insert(n);
    }
    expect(seen.size() == 100, "20000 calls to pick_number(1, 100) gave only " + show(int(seen.size())) +
                                   " different numbers; every number from 1 to 100 should come up");
}

CHECK("pick_number works for other ranges: 5 to 5, -3 to 3 and 1 to 6") {
    std::srand(7);
    std::set<int> small, dice;
    for (int i = 0; i < 3000; ++i) {
        int same = pick_number(5, 5), n = pick_number(-3, 3), d = pick_number(1, 6);
        expect(same == 5, "pick_number(5, 5) gave " + show(same) + "; the only number from 5 to 5 is 5");
        expect(n >= -3 && n <= 3, "pick_number(-3, 3) gave " + show(n) + ", which is outside -3 to 3");
        expect(d >= 1 && d <= 6, "pick_number(1, 6) gave " + show(d) + ", which is outside 1 to 6");
        small.insert(n);
        dice.insert(d);
    }
    expect(small.size() == 7 && dice.size() == 6,
           "pick_number(-3, 3) and pick_number(1, 6) should each give every number in their range, both "
           "ends included");
}

CHECK("pick_number uses std::rand(): the same seed gives the same numbers") {
    std::vector<int> first = numbers_for(99, 12), again = numbers_for(99, 12), other = numbers_for(100, 12);
    expect(first == again, "after std::srand(99) twice, pick_number gave " + show(first) + " and then " +
                               show(again) + ". Make the number with std::rand() only.");
    expect(first != other, "std::srand(99) and std::srand(100) gave the same numbers, " + show(first) +
                               ". Make the number with std::rand().");
}

CHECK("judge says too low, too high and correct") {
    const std::tuple<int, int, Hint> cases[] = {
        {30, 50, Hint::TooLow},  {70, 50, Hint::TooHigh}, {50, 50, Hint::Correct}, {1, 100, Hint::TooLow},
        {100, 1, Hint::TooHigh}, {1, 1, Hint::Correct},   {99, 100, Hint::TooLow}, {100, 100, Hint::Correct}};
    for (const auto& [guess, target, want] : cases) {
        Hint got = judge(guess, target);
        expect(got == want, "judge(" + show(guess) + ", " + show(target) + ") gave " + hint_name(got) +
                                ", expected " + hint_name(want));
    }
}

CHECK("read_guess reads 42, 1, 100 and +7, with spaces around them") {
    const std::pair<const char*, int> cases[] = {{"42", 42}, {"1", 1}, {"100", 100}, {"+7", 7}, {"  63  ", 63}};
    for (const auto& [text, want] : cases) {
        Session s({text});
        std::optional<int> got = read_guess(s.in, s.out, "Guess: ", 1, 100);
        expect(got == want, "typing " + show(text) + " gave " + show(got) + ", expected " + show(want));
        expect(contains(s.screen(), "Guess: "), "read_guess should show the prompt it was given");
    }
}

CHECK("read_guess asks again after abc, 4.5, 12abc and a blank line, and says why") {
    Session s({"abc", "4.5", "12abc", "", "37"});
    std::optional<int> got = read_guess(s.in, s.out, "Guess: ", 1, 100);
    expect(got == 37, "after four mistakes, 37 should come back; it gave " + show(got));
    for (const char* text : {"abc is not a whole number", "4.5 is not a whole number",
                             "12abc is not a whole number", "Type a whole number from 1 to 100"})
        expect(contains(s.screen(), text), "the screen should say " + show(text) + ". It shows:" +
                                               tail(s.screen(), 10));
    expect(count(s.screen(), "Guess: ") == 5, "the prompt should show five times, once for every line read");
}

CHECK("read_guess asks again after 0, 101, -5 and 99999999999, and uses the range it is given") {
    Session s({"0", "101", "-5", "99999999999", "100"});
    std::optional<int> got = read_guess(s.in, s.out, "Guess: ", 1, 100);
    expect(got == 100, "after four numbers outside 1 to 100, 100 should come back; it gave " + show(got));
    for (const char* text : {"0 is outside 1 to 100", "101 is outside 1 to 100", "-5 is outside 1 to 100",
                             "99999999999 is outside 1 to 100"})
        expect(contains(s.screen(), text), "the screen should say " + show(text) + ". It shows:" +
                                               tail(s.screen(), 10));
    Session dice({"7", "6"});
    got = read_guess(dice.in, dice.out, "Roll: ", 1, 6);
    expect(got == 6 && contains(dice.screen(), "7 is outside 1 to 6"),
           "read_guess(in, out, \"Roll: \", 1, 6) should turn down 7 with \"7 is outside 1 to 6\", then give "
           "6; it gave " + show(got) + ". The screen:" + tail(dice.screen(), 4));
}

CHECK("read_guess gives std::nullopt when the typing ends") {
    Session none;
    std::optional<int> got = read_guess(none.in, none.out, "Guess: ", 1, 100);
    expect(!got, "with nothing typed, read_guess gave " + show(got) + ", expected std::nullopt");
    Session mistakes({"abc", "500"});
    got = read_guess(mistakes.in, mistakes.out, "Guess: ", 1, 100);
    expect(!got, "after abc and 500 the typing ends; read_guess gave " + show(got) + ", expected std::nullopt");
}

CHECK("play_round: 50, 75, 62 and 63 find 63 in 4 guesses, with the right hints") {
    Session s({"50", "75", "62", "63"});
    Round r = play_round(s.in, s.out, 63);
    expect(r.guesses == 4 && r.found && !r.ended,
           "the round should end with guesses 4, found true, ended false; it gave " + round_text(r));
    for (const char* text : {"Guess 1 of 10: ", "Too low: it is between 51 and 100.", "Guess 2 of 10: ",
                             "Too high: it is between 51 and 74.", "Guess 3 of 10: ",
                             "Too low: it is between 63 and 74.", "Guess 4 of 10: ", "Got it in 4 guesses."})
        expect(contains(s.screen(), text), "the screen should show " + show(text) + ". It shows:" +
                                               tail(s.screen(), 10));
}

CHECK("play_round: typing mistakes do not count as guesses") {
    Session s({"abc", "", "50", "500", "63"});
    Round r = play_round(s.in, s.out, 63);
    expect(r.guesses == 2 && r.found, "abc, a blank line, 50, 500 and 63 are two guesses and a win; the round "
                                      "gave " + round_text(r));
    expect(contains(s.screen(), "Guess 2 of 10: ") && !contains(s.screen(), "Guess 3 of 10"),
           "after the mistakes the prompt should still say Guess 1, then Guess 2. The screen:" +
               tail(s.screen(), 10));
}

CHECK("play_round: a careless guess never makes the range wider") {
    Session s({"50", "40", "90", "95", "63"});
    play_round(s.in, s.out, 63);
    expect(count(s.screen(), "Too low: it is between 51 and 100.") == 2,
           "after 50 the range is 51 to 100; 40 tells the player nothing new, so it should say 51 to 100 "
           "again. The screen:" + tail(s.screen(), 10));
    expect(count(s.screen(), "Too high: it is between 51 and 89.") == 2,
           "after 90 the range is 51 to 89, and 95 should not change it. The screen:" + tail(s.screen(), 10));
}

CHECK("play_round: a first-guess win says 1 guess, not 1 guesses") {
    Session s({"63"});
    Round r = play_round(s.in, s.out, 63);
    expect(r.guesses == 1 && r.found, "63 at once should give guesses 1 and found true; it gave " +
                                          round_text(r));
    expect(contains(s.screen(), "Got it in 1 guess.") && !contains(s.screen(), "1 guesses"),
           "the screen should say \"Got it in 1 guess.\" It shows:" + tail(s.screen(), 4));
}

CHECK("play_round: after 10 wrong guesses it stops and shows the number") {
    std::vector<std::string> typed;
    for (int g = 1; g <= 10; ++g) typed.push_back(std::to_string(g));
    typed.push_back("63");
    Session s(typed);
    Round r = play_round(s.in, s.out, 63);
    expect(r.guesses == 10 && !r.found && !r.ended,
           "ten wrong guesses should give guesses 10, found false, ended false; it gave " + round_text(r));
    expect(contains(s.screen(), "Out of guesses. The number was 63."),
           "the screen should say \"Out of guesses. The number was 63.\" It shows:" + tail(s.screen(), 4));
    expect(!contains(s.screen(), "Guess 11"), "there should be no eleventh guess");
}

CHECK("play_round: when the typing ends mid-round, it sets ended and stops") {
    Session s({"50", "abc"});
    Round r = play_round(s.in, s.out, 63);
    expect(r.ended && !r.found && r.guesses == 1,
           "after 50 and abc the typing ends: expected guesses 1, found false, ended true; it gave " +
               round_text(r));
}

CHECK("run: one round and n show the score, the summary and Goodbye") {
    int target = numbers_for(7, 1)[0];
    Session s({std::to_string(target), "n"});
    int code = run(s.in, s.out, 7);
    const std::string& screen = s.screen();
    expect(contains(screen, WELCOME), "run() should print WELCOME first");
    expect(contains(screen, "Round 1") && contains(screen, "Got it in 1 guess."),
           "with seed 7 the number is " + show(target) + ", so typing it should win at once." + kSeedHelp +
               " The screen:" + tail(screen, 8));
    for (const char* text : {"Score: 100 of 100.", "Play again? (y/n): ",
                             "Rounds played: 1. Best score: 100 of 100.", "Goodbye."})
        expect(contains(screen, text), "the screen should show " + show(text) + ". It shows:" + tail(screen, 8));
    expect(code == 0, "run() returned " + show(code) + "; it should return 0");
}

CHECK("run: y plays round 2 with a new number, and the best score is kept") {
    unsigned seed = 11;
    std::vector<int> t = numbers_for(seed, 2);
    while (t[0] == t[1] || t[0] == 50) t = numbers_for(++seed, 2);
    Session s({"50", std::to_string(t[0]), "y", std::to_string(t[1]), "n"});
    run(s.in, s.out, seed);
    const std::string& screen = s.screen();
    expect(contains(screen, "Round 2"), "after y, the screen should show Round 2." + kSeedHelp +
                                            " The screen:" + tail(screen, 8));
    expect(contains(screen, "Score: 90 of 100.") && contains(screen, "Score: 100 of 100."),
           "round 1 (two guesses) should score 90 and round 2 (one guess) 100. With seed " + show(int(seed)) +
               " the numbers are " + show(t) + "." + kSeedHelp + " The screen:" + tail(screen, 8));
    expect(contains(screen, "Rounds played: 2. Best score: 100 of 100."),
           "the summary should say \"Rounds played: 2. Best score: 100 of 100.\" The screen:" + tail(screen, 4));
}

CHECK("run: Play again? asks until it gets y, yes, n or no, in any capitals") {
    std::vector<int> t = numbers_for(21, 3);
    Session s({std::to_string(t[0]), "maybe", "", "YES", std::to_string(t[1]), "Y", std::to_string(t[2]), "No"});
    run(s.in, s.out, 21);
    const std::string& screen = s.screen();
    expect(count(screen, "Type y or n.") == 2, "maybe and a blank line should each get \"Type y or n.\" The "
                                               "screen:" + tail(screen, 8));
    expect(contains(screen, "Round 3") && contains(screen, "Rounds played: 3."),
           "YES and Y should each start a round and No should stop after round 3." + kSeedHelp +
               " The screen:" + tail(screen, 8));
}

CHECK("run: when the typing ends, it says Goodbye and returns 0") {
    int target = numbers_for(5, 1)[0];
    Session mid({target == 50 ? "51" : "50"});
    int code = run(mid.in, mid.out, 5);
    expect(code == 0 && contains(mid.screen(), "Goodbye.") && !contains(mid.screen(), "Rounds played"),
           "when the typing ends in round 1, run() should say Goodbye (no rounds were finished) and return "
           "0; it returned " + show(code) + ". The screen:" + tail(mid.screen(), 4));
    Session after({std::to_string(target)});
    code = run(after.in, after.out, 5);
    expect(code == 0 && contains(after.screen(), "Rounds played: 1.") && contains(after.screen(), "Goodbye."),
           "when the typing ends at Play again?, run() should show the summary, say Goodbye and return 0; "
           "it returned " + show(code) + ". The screen:" + tail(after.screen(), 4));
}

// ---------------------------------------------------------------- running them
const char* running = nullptr;        // the check that is running now
std::size_t running_no = 0;
bool on_terminal = false;

const char* const kCrashMemory =
    "your code crashed the program: it used memory it does not own. Usual causes: an index past\n"
    "        the end of an array or vector, a pointer to nothing (nullptr), an object already deleted,\n"
    "        or a function that keeps calling itself.";
const char* const kCrashDivide =
    "your code crashed the program: a whole number was divided by zero. Check the number before\n"
    "        you divide with / or %.";
const char* const kCrashStack =
    "your code crashed the program: the stack ran out, which usually means a function keeps calling\n"
    "        itself and never reaches the case that stops it.";
const char* const kCrashAbort =
    "your code stopped the program (abort). Read any message printed just above. Usual causes: * or\n"
    "        .value() on an empty std::optional, an index past the end of a vector, an exception thrown\n"
    "        out of a destructor, or memory deleted twice.";
const char* const kCrashOther = "your code crashed the program.";
const char* const kTooSlow =
    "still running after 10 seconds: look for a loop that never ends. A stream that failed (for\n"
    "        example after letters where a number was expected) and was never cleared is the usual cause.";

void raw_write(const char* text) {    // safe to use while the program is crashing
#if defined(_WIN32)
    int ignored = _write(1, text, static_cast<unsigned>(std::strlen(text)));
#else
    ssize_t ignored = ::write(1, text, std::strlen(text));
#endif
    (void)ignored;
}

[[noreturn]] void stop(const char* why) {
    raw_write(on_terminal ? "\r  FAIL  " : "  FAIL  ");
    raw_write(running ? running : "(between two checks)");
    raw_write("\n        ");
    raw_write(why);
    char line[160];
    std::snprintf(line, sizeof line, "\n\nThe checks stopped at check %u of %u. Fix this one, then build check "
                  "and run it again.\n", static_cast<unsigned>(running_no),
                  static_cast<unsigned>(all_checks().size()));
    raw_write(line);
    std::_Exit(1);
}

extern "C" void kit_on_signal(int sig) {
    if (sig == SIGABRT) stop(kCrashAbort);
    if (sig == SIGFPE) stop(kCrashDivide);
    if (sig == SIGSEGV) stop(kCrashMemory);
#if !defined(_WIN32)
    if (sig == SIGBUS) stop(kCrashMemory);
    if (sig == SIGALRM) stop(kTooSlow);
#endif
    stop(kCrashOther);
}

#if defined(_WIN32)
// Windows reports a crash as an exception code, not a signal. The first field of EXCEPTION_POINTERS
// points to an EXCEPTION_RECORD, whose first field is that code.
}  // namespace kitcheck
struct _EXCEPTION_POINTERS;
typedef long(__stdcall* KitCrashFilter)(struct _EXCEPTION_POINTERS*);
extern "C" __declspec(dllimport) KitCrashFilter __stdcall SetUnhandledExceptionFilter(KitCrashFilter);
namespace kitcheck {

long __stdcall on_crash(struct _EXCEPTION_POINTERS* info) {
    unsigned long code = **reinterpret_cast<unsigned long**>(info);
    if (code == 0xC0000005UL) stop(kCrashMemory);   // access violation
    if (code == 0xC0000094UL) stop(kCrashDivide);   // integer divide by zero
    if (code == 0xC00000FDUL) stop(kCrashStack);    // stack overflow
    stop(kCrashOther);
}

std::atomic<long long> deadline{0};   // milliseconds on the steady clock; 0 while no check runs

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void watch_for_crashes() {
    SetUnhandledExceptionFilter(on_crash);
    std::signal(SIGABRT, kit_on_signal);
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            long long at = deadline.load();
            if (at && now_ms() > at) stop(kTooSlow);
        }
    }).detach();
}
void arm() { deadline = now_ms() + kSeconds * 1000LL; }
void disarm() { deadline = 0; }
#else
void watch_for_crashes() {
    static char spare_stack[1 << 16];     // the crash report needs a stack even when the stack ran out
    stack_t spare;
    std::memset(&spare, 0, sizeof spare);
    spare.ss_sp = spare_stack;
    spare.ss_size = sizeof spare_stack;
    sigaltstack(&spare, nullptr);
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_handler = kit_on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGABRT, SIGALRM}) sigaction(sig, &action, nullptr);
}
void arm() { alarm(kSeconds); }
void disarm() { alarm(0); }
#endif

std::string kind_of(const std::exception& e) {
    if (dynamic_cast<const std::invalid_argument*>(&e)) return "std::invalid_argument";
    if (dynamic_cast<const std::out_of_range*>(&e)) return "std::out_of_range";
    if (dynamic_cast<const std::length_error*>(&e)) return "std::length_error";
    if (dynamic_cast<const std::domain_error*>(&e)) return "std::domain_error";
    if (dynamic_cast<const std::logic_error*>(&e)) return "std::logic_error";
    if (dynamic_cast<const std::overflow_error*>(&e)) return "std::overflow_error";
    if (dynamic_cast<const std::range_error*>(&e)) return "std::range_error";
    if (dynamic_cast<const std::ios_base::failure*>(&e)) return "std::ios_base::failure";
    if (dynamic_cast<const std::runtime_error*>(&e)) return "std::runtime_error";
    if (dynamic_cast<const std::bad_alloc*>(&e)) return "std::bad_alloc";
    if (dynamic_cast<const std::bad_cast*>(&e)) return "std::bad_cast";
    return "an exception";
}

std::string explain_current() {
    try {
        throw;
    } catch (const Failed& e) {
        return e.what();
    } catch (const TooMuchOutput&) {
        return "your code printed more than 200,000 characters, so a loop probably never ends. A stream that "
               "failed (for example after letters where a number was expected) and was never cleared is the "
               "usual cause.";
    } catch (const TypingUsedUp&) {
        return "your code kept reading after the typing ran out. When reading fails at the end of input, leave "
               "the loop.";
    } catch (const ReadKeyboard&) {
        return "your code read from std::cin. Read from the in stream your function receives, so the checks "
               "(and anything else) can type into it.";
    } catch (const std::logic_error& e) {
        std::string what = e.what();
        if (what.rfind("TODO ", 0) == 0) return "not written yet: " + what;
        return "your code threw " + kind_of(e) + ": " + what;
    } catch (const std::bad_optional_access&) {
        return "your code threw std::bad_optional_access: it used .value() on an empty std::optional.";
    } catch (const std::exception& e) {
        return "your code threw " + kind_of(e) + ": " + e.what();
    } catch (...) {
        return "your code threw something that is not a std::exception.";
    }
}

// Lines of at most 92 characters, so the report fits a terminal 100 characters wide. Lines that start
// with "| " show your program's screen and stay as they are.
std::string wrap(const std::string& text, std::size_t width = 92) {
    std::string out;
    for (const std::string& line : lines_of(text)) {
        if (!out.empty()) out += "\n";
        if (line.rfind("| ", 0) == 0 || line.size() <= width) {
            out += line;
            continue;
        }
        std::string rest = line;
        while (rest.size() > width) {
            std::size_t cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
            out += rest.substr(0, cut) + "\n";
            rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
        }
        out += rest;
    }
    return out;
}

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

int run_all() {
#if defined(_WIN32)
    on_terminal = _isatty(_fileno(stdout)) != 0;
#else
    on_terminal = isatty(fileno(stdout)) != 0;
#endif
    watch_for_crashes();
    std::streambuf* real_cout = std::cout.rdbuf();
    std::streambuf* real_cerr = std::cerr.rdbuf();
    std::streambuf* real_clog = std::clog.rdbuf();
    std::streambuf* real_cin = std::cin.rdbuf();

    say("Checking your code\n\n");
    std::size_t passed = 0;
    for (const Check& c : all_checks()) {
        running = c.name.c_str();
        ++running_no;
        if (on_terminal) say("  ....  " + c.name);
        Screen stray;
        NoKeyboard no_keys;
        std::cout.rdbuf(&stray);
        std::cerr.rdbuf(&stray);
        std::clog.rdbuf(&stray);
        std::cin.rdbuf(&no_keys);
        std::cin.exceptions(std::ios::badbit);
        std::string problem;
        arm();
        try {
            c.fn();
        } catch (...) {
            problem = explain_current();
            if (problem.empty()) problem = "failed";
        }
        disarm();
        std::cout.rdbuf(real_cout);
        std::cerr.rdbuf(real_cerr);
        std::clog.rdbuf(real_clog);
        std::cin.rdbuf(real_cin);
        std::cin.exceptions(std::ios::goodbit);
        std::cin.clear();
        if (!problem.empty() && !stray.text.empty() && problem.rfind("not written yet", 0) != 0)
            problem += "\n(Your code also printed to std::cout. Print to the out stream your function receives.)";
        std::string line = (on_terminal ? "\r" : "") + std::string(problem.empty() ? "  PASS  " : "  FAIL  ") + c.name;
        if (!problem.empty()) {
            for (const std::string& part : lines_of(wrap(problem))) line += "\n        " + part;
        } else {
            ++passed;
        }
        say(line + "\n");
    }
    running = nullptr;
    say("\n" + std::to_string(passed) + " of " + std::to_string(all_checks().size()) + " checks passed.\n");
    if (passed == all_checks().size())
        say("Your code does everything the checker tests. Now work through the test plan in the guide.\n");
    std::fflush(nullptr);
    std::_Exit(passed == all_checks().size() ? 0 : 1);
}

}  // namespace kitcheck

int main() { return kitcheck::run_all(); }
