// Small self-contained tests: no test framework needed.
#include "../src/csvclean.hpp"

#include <iostream>
#include <random>
#include <sstream>

using namespace csvclean;

static int failed = 0;
static void check(bool ok, const std::string& name) {
    if (!ok) ++failed;
    std::cout << (ok ? "PASS  " : "FAIL  ") << name << "\n";
}

static std::vector<Row> parse(const std::string& text, char sep = ',') {
    std::istringstream in(text);
    Reader r(in, sep);
    std::vector<Row> rows;
    for (Row row; r.next(row);) rows.push_back(row);
    return rows;
}

struct Result { Stats s; std::string out, removed; };
static Result run(const std::string& text, const Options& opt = {}) {
    std::istringstream in(text);
    std::ostringstream out, removed;
    Stats s = clean(in, out, removed, opt);
    return {s, out.str(), removed.str()};
}

template <class F> static std::string error_of(F f) {
    try { f(); } catch (const std::exception& e) { return e.what(); }
    return "";
}

int main() {
    // Reading
    check(parse("a,b\n1,2\n") == std::vector<Row>{{"a", "b"}, {"1", "2"}}, "simple file");
    check(parse("a,b\r\n1,2") == std::vector<Row>{{"a", "b"}, {"1", "2"}}, "CRLF and no line break at the end");
    check(parse("\xEF\xBB\xBF" "a,b\n") == std::vector<Row>{{"a", "b"}}, "byte order mark is removed");
    check(parse("\"x, y\",\"say \"\"hi\"\"\",\"two\nlines\"\n") == std::vector<Row>{{"x, y", "say \"hi\"", "two\nlines"}}, "quotes, commas and line breaks");
    check(parse("a,,\n") == std::vector<Row>{{"a", "", ""}}, "empty fields");
    check(parse("a;b\n", ';') == std::vector<Row>{{"a", "b"}}, "other separator");
    check(parse("").empty(), "empty input gives no rows");
    check(error_of([] { parse("a\n\"open\n"); }).find("line 2") != std::string::npos, "unclosed quote is reported with its line");

    // Cleaning
    const std::string file = "Name , Email\nAli Demo,ali@x.example\n  ali   demo ,ALI@X.example\n\nSiti Demo,\nBala Demo,bala@x.example,extra\nMei Demo,mei@x.example\n";
    Options opt;
    opt.key = {"email"};
    opt.required = {"EMAIL"};
    auto r = run(file, opt);
    check(r.out == "Name,Email\nAli Demo,ali@x.example\nMei Demo,mei@x.example\n", "clean file is right");
    check(r.s.read == 6 && r.s.kept == 2 && r.s.duplicate == 1 && r.s.blank == 1 && r.s.rejected == 2, "every row is counted once");
    check(r.removed.find("3,duplicate of line 2,ali demo,ALI@X.example") != std::string::npos, "duplicate shows both line numbers");
    check(r.removed.find("5,missing Email") != std::string::npos, "missing value has a reason");
    check(r.removed.find("6,\"has 3 columns, expected 2\"") != std::string::npos, "broken row has a reason");
    check(run("a,b\n1,2\n1,2\n1,3\n").s.kept == 2, "without a key the whole row is compared");
    Options ab;
    ab.key = {"a", "b"};
    check(run("a,b\nx y,z\nx,y z\n", ab).s.kept == 2, "key columns are not mixed up");
    Options e;
    e.key = {"email"};
    check(run("name,email\nA,\nB,\n", e).s.kept == 2, "rows with an empty key are not called duplicates");
    check(run("t\n\"a\nb\"\nc\nc\n").removed.find("5,duplicate of line 4") != std::string::npos, "line numbers stay right after a quoted line break");
    check(error_of([] { Options o; o.key = {"phone"}; run("a\n1\n", o); }) == "column not found: phone", "unknown column is an error");
    check(error_of([] { run(""); }) == "the file is empty", "empty file is an error");

    // Random round trip: what is written must be read back exactly
    std::mt19937 rng(7);
    const std::string letters = "ab ,\"\n\r;\xC3\xA9";
    bool same = true;
    for (int t = 0; t < 2000 && same; ++t) {
        std::vector<Row> rows(1 + rng() % 4, Row(1 + rng() % 4));
        for (auto& row : rows) for (auto& f : row) for (auto n = rng() % 6; n; --n) f += letters[rng() % letters.size()];
        std::ostringstream out;
        for (const auto& row : rows) write_row(out, row);
        same = parse(out.str()) == rows;
    }
    check(same, "2,000 random tables survive writing and reading");

    // Random cleaning: no row may disappear without being counted
    bool adds_up = true;
    for (int t = 0; t < 500 && adds_up; ++t) {
        std::string text = "a,b\n";
        for (auto n = rng() % 30; n; --n) {
            const char* lines[] = {"1,2", "1,3", "", ",", "1", "1,2,3", " 1 ,2"};
            text += std::string(lines[rng() % 7]) + "\n";
        }
        auto x = run(text);
        adds_up = x.s.read == x.s.kept + x.s.duplicate + x.s.blank + x.s.rejected && parse(x.out).size() == x.s.kept + 1
            && parse(x.removed).size() == x.s.read - x.s.kept + 1 && run(x.out).s.kept == x.s.kept;
    }
    check(adds_up, "500 random files: read = kept + removed, and cleaning twice changes nothing");

    std::cout << (failed ? std::to_string(failed) + " TEST(S) FAILED" : "ALL TESTS PASSED") << "\n";
    return failed ? 1 : 0;
}
