# Tournament Board

Tournament Board is a C++17 application for running local tournaments. Organizers manage entries, fixtures, and results in a web interface backed by SQLite. A separate spectator view publishes schedules and results on the local network.

The application supports single elimination, round robin, and a group stage followed by playoffs. Tournaments accept up to 32 individual players or teams. These guides are in English. The application interface and its validation messages are in Russian.

## Documentation map

| Guide | What it covers |
|---|---|
| [Build and operate](operations.md) | Build commands, first launch, organizer workflow, spectator mode, and HTML generation |
| [Architecture](architecture.md) | Components, HTTP request handling, transaction boundaries, and source layout |
| [SQLite data model](data-model.md) | Tables, foreign keys, match replay, and schema upgrades |
| [Tournament formats and rules](tournament-formats.md) | Draws, qualification, rankings, series, and result corrections |
| [HTTP API](http-api.md) | Routes, form actions, JSON fields, and example requests |
| [Test guide](testing.md) | Suite inventory, focused runs, test isolation, and reports |

## C++ reference

The generated HTML includes searchable symbols, class documentation, and browsable source. Start with `brackets::Tournament` for competition rules and `brackets::TournamentStore` for persistence. The [build guide](operations.md) explains how to generate the reference.
