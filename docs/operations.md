# Build and operate

## Build the application

Use CMake 3.20 or newer and a compiler with C++17 support. Visual Studio builds use the SQLite library from the Windows SDK. Other compilers require the SQLite development library and headers.

Run the following from the repository root in PowerShell with a Visual Studio generator.

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\tournament_server.exe
```

For a single-configuration generator on Linux, select Release at configure time.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/tournament_server
```

Open [the organizer interface](http://127.0.0.1:8080/). The server binds to loopback in organizer mode. Use **Ctrl+C** in the terminal to stop it. CMake copies the `web/` directory next to the executable, so keep that directory alongside the server when moving the build.

The optional arguments are the port and database path. Ports range from 1024 through 65535. With defaults, the server uses port 8080 and `tournaments.sqlite3` in the launch directory. A new database starts with a demonstration cup, or imports a matching legacy text file when one is present. See [SQLite data model](data-model.md).

## Run a tournament

1. Add players under **Игроки**. For a team tournament, create teams under **Команды** and manage membership through **Состав**.
2. Select **Новый турнир** and choose the entry type, format, group count if applicable, and playoff series length. Open **Участники** to register entries or create them while registering.
3. Before starting, arrange any required seeds in the participants list. Select the draw method in the start dialog.
4. Open **Расписание** to assign a date, time, duration, and optional venue. The app checks interval overlaps for known participants and matching venues in active tournaments. All fixture times are entered in a shared local time and display as entered.
5. Enter results from match cards. Use the correction dialog to review downstream resets. For a no-show, choose the winner explicitly under **Технический результат**. Withdrawing an entry keeps its existing results and lets the organizer resolve remaining fixtures.
6. Use **Итоги CSV** or **Матчи CSV** to export UTF-8 data with a BOM and semicolon separators. After a tournament finishes, it can be archived. A copy starts as a draft with the same format, series length, and entries.

## Share the spectator view

For a local preview, open [the spectator page](http://127.0.0.1:8080/spectator). For other devices on the trusted local network, start the organizer first to initialize or upgrade the database. Start a second process against that same database on a different port.

```powershell
.\build\Release\tournament_server.exe 8081 tournaments.sqlite3 --spectators
```

Spectators open the host computer's IPv4 address on port 8081. The spectator process binds to all IPv4 interfaces and opens SQLite in read-only mode. There is no account login or TLS. Organizer access stays on loopback. Keep the spectator port within the intended local network.

## Generate the Doxygen HTML

Install Doxygen 1.9.4 or newer and make it available to CMake. Graphviz is optional. When CMake finds its `dot` executable, Doxygen adds C++ collaboration and include graphs. The guide diagrams and charts are available in either case. [Doxygen documentation](https://www.doxygen.nl/manual/) · [Graphviz downloads](https://graphviz.org/download/)

```text
cmake -S . -B build/docs -DBUILD_DOCS=ON
cmake --build build/docs --target docs
```

Open `build/docs/docs/html/index.html`. This target generates HTML independently of the server build. For portable tools outside `PATH`, pass `-DDOXYGEN_EXECUTABLE=<path>` and optionally `-DDOXYGEN_DOT_EXECUTABLE=<path>` when configuring. The CMake template is `docs/Doxyfile.in`.

The editable guide diagrams live in `docs/figures/*.dot`. Render a diagram with `dot -Tsvg docs/figures/architecture.dot -o docs/figures/architecture.svg`. The [test guide](testing.md) includes the command to refresh the charts.
