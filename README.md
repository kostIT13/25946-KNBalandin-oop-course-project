# Tournament Board

[Documentation site and C++ reference](https://kostit13.github.io/25946-KNBalandin-oop-course-project/) · [English documentation sources](docs/index.md)

Tournament Board is a C++17 application for running tournaments through a local web interface. It supports round robin, single elimination, and group stages followed by playoffs for 2–32 players or teams.

## Architecture

The organizer's browser sends requests to a local C++ server. The application applies tournament rules through the domain model and saves changes in SQLite. An optional spectator process runs the same executable in read-only mode and serves schedules, scores, and standings from the same database.

![Runtime architecture showing the organizer and spectator browsers, their C++ server processes, the tournament model, and the shared SQLite database](docs/figures/architecture.svg)

[Architecture guide](docs/architecture.md)

## Build and run

Use CMake 3.20 or newer and a compiler with C++17 support. Visual Studio builds use SQLite from the Windows SDK (`winsqlite3`). For other compilers, install the SQLite development library and headers, such as `libsqlite3-dev` on Debian or Ubuntu.

Run these commands from the repository root in PowerShell with a Visual Studio generator.

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\tournament_server.exe
```

With a single-configuration CMake generator, the executable is placed directly in `build`. These commands build and run it on Linux.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/tournament_server
```

Open the organizer interface on the computer running the server. Press **Ctrl+C** in the terminal to stop it. [Open Tournament Board](http://127.0.0.1:8080/)

Before opening the same database with a newer server, stop the previous version.

## Run a tournament

The organizer interface is in Russian. The build and operations guide includes the exact button labels. [Build and operate](docs/operations.md)

1. Add players to the directory. For a team tournament, create teams and manage their rosters.
2. Create a tournament, choose its format, and register players or teams from the directory. You can also create entries while registering.
3. Start the tournament using the current list order, a random draw, or seeded placement where supported. Reorder entries before starting to set the seed order. Elimination seeding places the top seeds in different parts of the bracket.
4. Assign dates, times, durations, and venues. The scheduler checks for venue and known-participant conflicts across active tournaments. Enter match times in a shared local time zone.
5. Enter results from the match cards. If a correction changes an elimination winner, the app lists any affected completed matches and asks you to confirm the reset. Those matches keep their scheduled times and venues.

In round robin, every pair plays once. A win is worth three points and a draw is worth one. Ties are broken by score difference, then by total points or goals scored in matches. Entries share a place if they remain tied. In single elimination, winners advance and some entries receive a first-round bye if the bracket is incomplete.

For groups and playoffs, choose 2, 4, or 8 groups with at least two entries in each group. The top two in each group advance automatically. The draw order breaks any remaining ties. If a group result correction changes the playoff pairings, the organizer confirms the reset of affected results.

Elimination matches can use one game, best of three, or best of five. Each game score is saved separately. For a no-show, the organizer can award a technical result. Withdrawn entries remain in the tournament history, and the organizer handles any remaining matches. Entries can be replaced before the tournament starts. Individual players can also be replaced in a team's directory roster.

Statistics show tournaments, matches, wins, and places for directory entries. Team rosters are stored separately from match history. The standings and fixtures exports use UTF-8 CSV with a semicolon delimiter.

Completed tournaments can be archived, viewed, and restored. Copying a tournament carries its rules and entries into a new draft. The audit log shows the 200 most recent changes and records the organizer name entered in the browser alongside each change.

## Spectator view

The organizer can preview the spectator view locally. To share it over the local network, start the organizer server first to create or upgrade the database. Then start a second server on a different port in a separate terminal. [Open the spectator preview](http://127.0.0.1:8080/spectator)

```powershell
.\build\Release\tournament_server.exe 8081 tournaments.sqlite3 --spectators
```

Spectators open the organizer computer's IPv4 address on port 8081 to see active tournaments, schedules, scores, and standings. The spectator server opens SQLite in read-only mode. The organizer interface stays on the host computer on port 8080.

## Database

SQLite stores players, teams, rosters, tournaments, entries, scores, and schedules in `tournaments.sqlite3` in the launch directory. The server upgrades existing database schemas automatically. When creating a database, it imports `tournaments.txt` if that file exists. Imported entries keep their names and positions in their tournament brackets. A fresh database without a legacy file starts with a demonstration cup.

The first optional argument is the port, and the second is the database path. For example, `tournament_server 8090 season.sqlite3` looks for legacy data in `season.txt` next to the database. Passing `season.txt` directly also selects `season.sqlite3` as the database.

## Project layout

- `src/domain/` contains the tournament model, brackets, groups, results, series, standings, and scheduling rules.
- `src/storage/` handles SQLite, schema migrations, and legacy imports.
- `src/app/` maps requests to operations, checks scheduling conflicts, and serializes JSON.
- `src/server/` contains the HTTP server.
- `web/js/tournament/`, `web/js/catalog/`, and `web/js/shared/` contain the interface modules. CMake copies `web/` next to the executable.

## Tests

Run `python tests/run_tests.py` from the repository root to build the application and see the result and duration of each GoogleTest case. Use `--list` to list cases or `--suite domain` to run a single suite. [Test guide](docs/testing.md)
