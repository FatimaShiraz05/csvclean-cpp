// csvclean: streaming CSV reader and cleaner (C++17, standard library only)
#pragma once
#include <algorithm>
#include <cstddef>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace csvclean {

using Row = std::vector<std::string>;

// Reads one record at a time (RFC 4180): quoted fields, "" inside quotes,
// line breaks inside quotes, LF or CRLF, and an optional UTF-8 byte order mark.
class Reader {
public:
    explicit Reader(std::istream& in, char sep = ',') : buf_(in.rdbuf()), sep_(sep) {
        if (buf_->sgetc() == 0xEF) {
            buf_->sbumpc();
            if (buf_->sbumpc() != 0xBB || buf_->sbumpc() != 0xBF) throw std::runtime_error("the file is not UTF-8 text");
        }
    }

    // Line number (in the file) where the last record started
    std::size_t line() const { return start_; }

    bool next(Row& row) {
        row.clear();
        start_ = line_;
        int c = buf_->sbumpc();
        if (c == EOF_) return false;
        std::string field;
        bool quoted = false;
        for (;; c = buf_->sbumpc()) {
            if (quoted) {
                if (c == EOF_) throw std::runtime_error("line " + std::to_string(start_) + ": a quote is opened but never closed");
                if (c == '"') {
                    if (buf_->sgetc() == '"') { field += '"'; buf_->sbumpc(); }
                    else quoted = false;
                } else {
                    if (c == '\n') ++line_;
                    field += static_cast<char>(c);
                }
            } else if (c == '"' && field.empty()) {
                quoted = true;
            } else if (c == sep_) {
                row.push_back(std::move(field));
                field.clear();
            } else if (c == '\n' || c == EOF_ || (c == '\r' && (buf_->sgetc() == '\n' || buf_->sgetc() == EOF_))) {
                if (c == '\r') buf_->sbumpc();
                if (c != EOF_) ++line_;
                row.push_back(std::move(field));
                return true;
            } else {
                field += static_cast<char>(c);
            }
        }
    }

private:
    static constexpr int EOF_ = std::char_traits<char>::eof();
    std::streambuf* buf_;
    char sep_;
    std::size_t line_ = 1, start_ = 1;
};

inline void write_row(std::ostream& out, const Row& row, char sep = ',') {
    for (std::size_t i = 0; i < row.size(); ++i) {
        if (i) out << sep;
        const std::string& f = row[i];
        if (f.find_first_of(std::string("\"\r\n") + sep) == std::string::npos && !(row.size() == 1 && f.empty())) {
            out << f;
        } else {
            out << '"';
            for (char c : f) { if (c == '"') out << '"'; out << c; }
            out << '"';
        }
    }
    out << '\n';
}

// "  Ali   Demo " -> "Ali Demo"
inline std::string tidy(const std::string& s) {
    std::string out;
    bool gap = false;
    for (char c : s) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { gap = !out.empty(); continue; }
        if (gap) { out += ' '; gap = false; }
        out += c;
    }
    return out;
}

// ASCII only: other UTF-8 letters are left as they are
inline std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

struct Options {
    std::vector<std::string> key;       // columns that identify a record; empty = the whole row
    std::vector<std::string> required;  // columns that must not be empty
    char sep = ',';
};

struct Stats {
    std::size_t read = 0, kept = 0, blank = 0, duplicate = 0, rejected = 0;
};

// Writes good rows to `out` and every removed row, with the reason, to `removed`.
inline Stats clean(std::istream& in, std::ostream& out, std::ostream& removed, const Options& opt) {
    Reader reader(in, opt.sep);
    Row header, row;
    if (!reader.next(header)) throw std::runtime_error("the file is empty");
    for (auto& h : header) h = tidy(h);

    auto find = [&](const std::vector<std::string>& names) {
        std::vector<std::size_t> idx;
        for (const auto& name : names) {
            auto it = std::find_if(header.begin(), header.end(), [&](const std::string& h) { return lower(h) == lower(tidy(name)); });
            if (it == header.end()) throw std::runtime_error("column not found: " + name);
            idx.push_back(static_cast<std::size_t>(it - header.begin()));
        }
        return idx;
    };
    const auto key = find(opt.key), required = find(opt.required);

    write_row(out, header, opt.sep);
    Row removed_header{"line", "reason"};
    removed_header.insert(removed_header.end(), header.begin(), header.end());
    write_row(removed, removed_header, opt.sep);

    Stats s;
    std::unordered_map<std::string, std::size_t> seen;  // key -> line of the first record
    auto drop = [&](const std::string& reason) {
        Row r{std::to_string(reader.line()), reason};
        r.insert(r.end(), row.begin(), row.end());
        write_row(removed, r, opt.sep);
    };

    while (reader.next(row)) {
        ++s.read;
        for (auto& f : row) f = tidy(f);
        if (std::all_of(row.begin(), row.end(), [](const std::string& f) { return f.empty(); })) { ++s.blank; drop("blank row"); continue; }
        if (row.size() != header.size()) {
            ++s.rejected;
            drop("has " + std::to_string(row.size()) + " columns, expected " + std::to_string(header.size()));
            continue;
        }
        auto missing = std::find_if(required.begin(), required.end(), [&](std::size_t i) { return row[i].empty(); });
        if (missing != required.end()) { ++s.rejected; drop("missing " + header[*missing]); continue; }

        std::string id;
        bool has_key = key.empty();
        auto add = [&](const std::string& f) { id += lower(f); id += '\x1f'; };
        if (key.empty()) for (const auto& f : row) add(f);
        else for (std::size_t i : key) { add(row[i]); has_key = has_key || !row[i].empty(); }
        if (has_key) {  // records without any key value cannot be compared, so they are kept
            auto [it, is_new] = seen.emplace(std::move(id), reader.line());
            if (!is_new) { ++s.duplicate; drop("duplicate of line " + std::to_string(it->second)); continue; }
        }
        write_row(out, row, opt.sep);
        ++s.kept;
    }
    return s;
}

}  // namespace csvclean
