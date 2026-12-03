# csvclean

A small, fast **C++17** command-line tool that cleans CSV files: it removes duplicates, blank rows and broken rows, and **writes every removed row to a second file with the reason**. Nothing disappears silently.

It reads the file row by row and uses only the C++ standard library.

## Example

`examples/customers.csv` has 10 rows with typical problems. One command cleans it:

```
> csvclean examples/customers.csv --key email --required email

Rows read:   10
Kept:        5
Duplicates:  2
Blank:       1
Rejected:    2
```

![Output of the example run](screenshots/example-run.png)

The removed rows (`customers.removed.csv`), with the line number in the original file:

| line | reason | Name | Email |
|---|---|---|---|
| 4 | duplicate of line 2 | aina demo | AINA@example.com |
| 6 | blank row | | |
| 7 | missing Email | Ravi Demo | |
| 8 | has 5 columns, expected 4 | Siti Demo | siti@example.com |
| 9 | duplicate of line 3 | Farid Demo | farid@example.com |

## What it does for a business

Customer lists, product exports and mailing lists collect duplicates over the years. This tool cleans files that are slow to open in Excel or too big for it (Excel stops at 1,048,576 rows).

**Speed:** a 49 MB file with 1,000,000 rows and 429,308 duplicates took **1.6 seconds** on a laptop with an Intel i5-1235U. A separate Python script counted the same number of unique emails.

## Options

```
--key a,b        columns that identify a record (default: the whole row)
--required a,b   columns that must not be empty
--sep ;          column separator (default: ,)
--out file       clean file (default: input.clean.csv)
--removed file   removed rows with reasons (default: input.removed.csv)
--force          overwrite existing output files
```

- The first record with a key is kept. Upper and lower case and extra spaces are ignored when comparing.
- Extra spaces and line breaks inside a field become one space.
- The input file is never overwritten, and existing output files only with `--force`.

## Build and test

With CMake and any C++17 compiler:

```bash
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Or directly: `g++ -std=c++17 -O2 src/main.cpp -o csvclean`

The 21 tests cover quotes, commas and line breaks inside fields, Windows line endings, the UTF-8 byte order mark, wrong column counts, 2,000 random tables that must survive writing and reading, and 500 random files where *rows read = rows kept + rows removed* must always hold.

## How it is organised

| File | Purpose |
|---|---|
| `src/csvclean.hpp` | CSV reader, writer and cleaning rules |
| `src/main.cpp` | command line, file checks, error messages |
| `tests/tests.cpp` | the tests, without a test framework |

## Limits

- Files must be UTF-8 text. Upper and lower case are compared for A to Z only.
- The keys of all kept records stay in memory to find duplicates.

**Tech:** C++17 · CMake
