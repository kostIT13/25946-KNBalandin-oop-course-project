# Test guide

All cases use GoogleTest. The test runner requires Python 3.8 or newer and the same CMake and C++ toolchain as the application. Node.js 18 or newer enables the CSV cases. CMake looks for installed GoogleTest and nlohmann/json packages and fetches pinned source archives for missing dependencies. [GoogleTest CMake quickstart](https://google.github.io/googletest/quickstart-cmake.html)

```text
python tests/run_tests.py
python tests/run_tests.py --list
python tests/run_tests.py --suite http --verbose
python tests/run_tests.py --filter "Groups|Series"
```

By default the runner configures and builds Release in `build/tests`. Use `--config Debug` to change the configuration and `--build-dir` to select another build directory. The report lists each selected case, its run time, and any failures. The full log is `build/tests/Testing/Temporary/LastTest.log`.

![Bar chart showing the number of registered CTest cases in each suite](figures/test-inventory.svg)

| Suite | Coverage |
|---|---|
| `domain` | Admission and replacement, fixture generation, scores and corrections, grouping, standings, series, and schedule validation |
| `storage` | Transaction rollback, reopening SQLite, read-only access, and one-time legacy import |
| `http` | Organizer flow, schedule conflicts, spectator routes, and migration from SQLite schema version 2 |
| `frontend` | CSV encoding, escaping, formula-like text, and match exports executed in Node.js and checked by GoogleTest |

The chart counts individual GoogleTest cases registered in CTest. Coverage percentages and end-to-end browser scenarios are outside this suite. The HTTP driver uses temporary databases and local test server processes to exercise the API and asset routes. The CSV driver runs the production JavaScript and returns the generated download to the C++ test.

To refresh the inventory and the analytical fixture-count chart after configuring the test build, run:

```text
python tests/run_tests.py --list
python docs/figures/generate_charts.py
```
