#include "csvclean.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

static const char* HELP =
    "csvclean - removes duplicates, blank rows and broken rows from a CSV file\n\n"
    "  csvclean input.csv [options]\n\n"
    "  --key a,b        columns that identify a record (default: the whole row)\n"
    "  --required a,b   columns that must not be empty\n"
    "  --sep ;          column separator (default: ,)\n"
    "  --out file       clean file (default: input.clean.csv)\n"
    "  --removed file   removed rows with reasons (default: input.removed.csv)\n"
    "  --force          overwrite existing output files\n";

static std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream in(s);
    for (std::string part; std::getline(in, part, ',');) if (!csvclean::tidy(part).empty()) out.push_back(csvclean::tidy(part));
    return out;
}

int main(int argc, char** argv) {
    try {
        std::vector<std::string> args(argv + 1, argv + argc);
        if (args.empty() || args[0] == "--help" || args[0] == "-h") { std::cout << HELP; return args.empty() ? 2 : 0; }

        fs::path input = args[0], out, removed;
        csvclean::Options opt;
        bool force = false;
        for (std::size_t i = 1; i < args.size(); ++i) {
            const std::string& a = args[i];
            if (a == "--force") { force = true; continue; }
            if (i + 1 >= args.size()) throw std::runtime_error("missing value or unknown option: " + a);
            const std::string& v = args[++i];
            if (a == "--key") opt.key = split(v);
            else if (a == "--required") opt.required = split(v);
            else if (a == "--out") out = v;
            else if (a == "--removed") removed = v;
            else if (a == "--sep" && v.size() == 1 && v != "\"") opt.sep = v[0];
            else throw std::runtime_error("unknown option or wrong value: " + a + " " + v);
        }
        if (out.empty()) out = fs::path(input).replace_extension(".clean.csv");
        if (removed.empty()) removed = fs::path(input).replace_extension(".removed.csv");

        std::ifstream in(input, std::ios::binary);
        if (!in) throw std::runtime_error("cannot open " + input.string());
        if (fs::weakly_canonical(out) == fs::weakly_canonical(removed)) throw std::runtime_error("--out and --removed must be different files");
        for (const auto& p : {out, removed}) {
            if (fs::exists(p) && fs::equivalent(p, input)) throw std::runtime_error("the input file may not be overwritten");
            if (fs::exists(p) && !force) throw std::runtime_error(p.string() + " already exists (use --force to overwrite)");
        }
        std::ofstream o(out, std::ios::binary), r(removed, std::ios::binary);
        if (!o || !r) throw std::runtime_error("cannot write the output files");

        const auto t0 = std::chrono::steady_clock::now();
        const auto s = csvclean::clean(in, o, r, opt);
        o.close(); r.close();
        if (!o || !r) throw std::runtime_error("writing failed (is the disk full?)");
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        std::cout << "Rows read:   " << s.read << "\nKept:        " << s.kept << "\nDuplicates:  " << s.duplicate
                  << "\nBlank:       " << s.blank << "\nRejected:    " << s.rejected << "\nTime:        " << sec << " s\n"
                  << "Clean file:  " << out.string() << "\nRemoved:     " << removed.string() << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
